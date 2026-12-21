/* Compiler-owned C ABI for os/exec. No shell is inserted on either platform. */
#define _DARWIN_C_SOURCE
#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <wchar.h>
#else
#ifdef __linux__
#include <sys/socket.h>
#include <sys/syscall.h>
#endif
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#ifdef __APPLE__
#include <crt_externs.h>
#include <Availability.h>
#else
extern char **environ;
#endif
#endif

static volatile sig_atomic_t interrupted;
#ifdef _WIN32
static BOOL WINAPI interrupted_console(DWORD event) { if (event == CTRL_C_EVENT || event == CTRL_BREAK_EVENT || event == CTRL_CLOSE_EVENT) { interrupted = 1; return TRUE; } return FALSE; }
#else
static void interrupted_signal(int number) { interrupted = number; }
#endif
void ocean_process_clear_interrupt(void) { interrupted = 0; }
int32_t ocean_process_interrupted(void) { return interrupted; }
void ocean_process_watch(void) {
#ifdef _WIN32
    SetConsoleCtrlHandler(interrupted_console, TRUE);
#else
    struct sigaction action = {0}; action.sa_handler = interrupted_signal;
    sigemptyset(&action.sa_mask); sigaction(SIGINT, &action, NULL); sigaction(SIGTERM, &action, NULL);
#endif
}
typedef struct {
    const char *path;
    const char *const *argv;
    const char *directory;
    const char *const *environment;
    int64_t capture, combined, exit_code;
    char *output;
    int64_t output_size;
    const char *error;
} OceanProcess;
typedef struct {
    int64_t stdin_mode;         /* 0=inherit, 1=null, 2=handle, 3=input_bytes */
    int64_t stdout_mode;        /* 0=inherit, 1=null, 2=handle */
    int64_t stderr_mode;        /* 0=inherit, 1=null, 2=handle, 3=merge_stdout */
    int64_t stdin_handle;
    int64_t stdout_handle;
    int64_t stderr_handle;
    const char *input;
    int64_t input_size;
    int64_t clear_env;
    int64_t new_process_group;
    int64_t kill_on_parent_exit;
} OceanStartOptions;
static int fail(OceanProcess *p, const char *text) { p->error = text; return 1; }
static int append(OceanProcess *p, size_t *cap, const char *bytes, size_t count) {
    if (!count) return 1;
    if (p->output_size < 0 || count > SIZE_MAX - (size_t)p->output_size - 1) return 0;
    size_t need = (size_t)p->output_size + count + 1;
    if (need > *cap) {
        size_t ncap = *cap ? *cap : 256;
        while (ncap < need) {
            if (ncap > SIZE_MAX / 2) { ncap = need; break; }
            ncap *= 2;
        }
        char *out = realloc(p->output, ncap);
        if (!out) return 0;
        p->output = out;
        *cap = ncap;
    }
    memcpy(p->output + p->output_size, bytes, count);
    p->output_size += (int64_t)count;
    p->output[p->output_size] = 0;
    return 1;
}
#ifdef _WIN32
static wchar_t *wide(const char *s) {
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, NULL, 0);
    wchar_t *out = n ? malloc((size_t)n * sizeof(*out)) : NULL;
    if (out) MultiByteToWideChar(CP_UTF8, 0, s, -1, out, n);
    return out;
}
static char *utf8(const wchar_t *s) {
    int n = WideCharToMultiByte(CP_UTF8, 0, s, -1, NULL, 0, NULL, NULL);
    char *out = n ? malloc((size_t)n) : NULL;
    if (out) WideCharToMultiByte(CP_UTF8, 0, s, -1, out, n, NULL, NULL);
    return out;
}
char *ocean_process_argument(int64_t index) {
    int count = 0; wchar_t **args = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!args) return NULL;
    char *out = index >= 0 && index < count ? utf8(args[index]) : NULL;
    LocalFree(args); return out;
}
/* Quoting follows CommandLineToArgvW / the Microsoft CRT, including trailing \. */
static wchar_t *command_line(const char *const *argv) {
    size_t length = 1;
    for (size_t i = 0; argv[i]; i++) {
        size_t alen = strlen(argv[i]);
        if (alen > (SIZE_MAX - length) / 3) return NULL;
        size_t add = alen * 2 + 4;
        if (add > SIZE_MAX - length) return NULL;
        length += add;
    }
    wchar_t *line = calloc(length, sizeof(*line)), *out = line;
    if (!line) return NULL;
    for (size_t i = 0; argv[i]; i++) {
        wchar_t *arg = wide(argv[i]); if (!arg) { free(line); return NULL; }
        if (i) *out++ = L' '; *out++ = L'"'; size_t slash = 0;
        for (const wchar_t *c = arg; ; c++) {
            if (*c == L'\\') { slash++; continue; }
            size_t n = (*c == L'"' || !*c) ? slash * 2 : slash;
            while (n--) *out++ = L'\\'; slash = 0;
            if (!*c) break;
            if (*c == L'"') *out++ = L'\\';
            *out++ = *c;
        }
        *out++ = L'"'; free(arg);
    }
    *out = 0; return line;
}
static int is_win_drive(const char *s) {
    return s && ((s[0] >= 'A' && s[0] <= 'Z') || (s[0] >= 'a' && s[0] <= 'z')) && s[1] == ':';
}
static int is_win_abs(const char *s) {
    if (!s) return 0;
    if (is_win_drive(s) && (s[2] == '\\' || s[2] == '/')) return 1;
    return (s[0] == '\\' || s[0] == '/') && (s[1] == '\\' || s[1] == '/');
}
static int is_abs_win_dir(const wchar_t *p, size_t len) {
    if (len >= 3 && ((p[0] >= L'A' && p[0] <= L'Z') || (p[0] >= L'a' && p[0] <= L'z')) &&
        p[1] == L':' && (p[2] == L'\\' || p[2] == L'/')) return 1;
    return len >= 3 && (p[0] == L'\\' || p[0] == L'/') && (p[1] == L'\\' || p[1] == L'/') && p[2] != L'\\' && p[2] != L'/';
}
char *ocean_process_lookpath(const char *name) {
    if (!name || !*name) return NULL;
    wchar_t *input = wide(name);
    if (!input) return NULL;
    wchar_t *found = malloc(32768 * sizeof(wchar_t));
    if (!found) { free(input); return NULL; }
    int explicit = strchr(name, '/') || strchr(name, '\\') || strchr(name, ':');
    if (explicit) {
        for (wchar_t *q = input; *q; q++) if (*q == L'/') *q = L'\\';
        DWORD n = GetFullPathNameW(input, 32768, found, NULL);
        if (n && n < 32768) {
            const wchar_t *base = wcsrchr(found, L'\\');
            if (!wcschr(base ? base + 1 : found, L'.')) {
                if (n + 4 >= 32768) n = 0;
                else { memcpy(found + n, L".exe", 5 * sizeof(wchar_t)); n += 4; }
            }
        }
        DWORD attr = n && n < 32768 ? GetFileAttributesW(found) : INVALID_FILE_ATTRIBUTES;
        free(input);
        if (!n || n >= 32768 || attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) {
            free(found); return NULL;
        }
        char *res = utf8(found);
        free(found);
        return res;
    }
    wchar_t *pathEnv = malloc(32768 * sizeof(wchar_t));
    wchar_t *dir = malloc(32768 * sizeof(wchar_t));
    if (!pathEnv || !dir) { free(input); free(found); free(pathEnv); free(dir); return NULL; }
    DWORD plen = GetEnvironmentVariableW(L"PATH", pathEnv, 32768);
    if (!plen || plen >= 32768) { free(input); free(found); free(pathEnv); free(dir); return NULL; }
    int matched = 0;
    for (const wchar_t *at = pathEnv; ; ) {
        const wchar_t *end = wcschr(at, L';');
        size_t len = end ? (size_t)(end - at) : wcslen(at);
        const wchar_t *seg = at;
        if (len >= 2 && seg[0] == L'"' && seg[len - 1] == L'"') { seg++; len -= 2; }
        if (len > 0 && len < 32768 && is_abs_win_dir(seg, len)) {
            memcpy(dir, seg, len * sizeof(wchar_t));
            for (size_t i = 0; i < len; i++) if (dir[i] == L'/') dir[i] = L'\\';
            size_t min_len = dir[1] == L':' ? 3 : ((len >= 7 && wcsncmp(dir, L"\\\\?\\", 4) == 0 && dir[5] == L':') ? 7 : 2);
            while (len > min_len && dir[len - 1] == L'\\') len--;
            dir[len] = 0;
            DWORD n = SearchPathW(dir, input, L".exe", 32768, found, NULL);
            DWORD attr = n && n < 32768 ? GetFileAttributesW(found) : INVALID_FILE_ATTRIBUTES;
            if (n && n < 32768 && attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
                matched = 1;
                break;
            }
        }
        if (!end) break;
        at = end + 1;
    }
    free(input); free(pathEnv); free(dir);
    if (!matched) { free(found); return NULL; }
    char *res = utf8(found);
    free(found);
    return res;
}
static int compare_env(const void *a, const void *b) {
    const wchar_t *sa = *(const wchar_t *const *)a;
    const wchar_t *sb = *(const wchar_t *const *)b;
    const wchar_t *ea = wcschr(sa[0] == L'=' ? sa + 1 : sa, L'=');
    const wchar_t *eb = wcschr(sb[0] == L'=' ? sb + 1 : sb, L'=');
    size_t la = ea ? (size_t)(ea - sa) : wcslen(sa);
    size_t lb = eb ? (size_t)(eb - sb) : wcslen(sb);
    if (!la || !lb) return (la > 0) - (lb > 0);
    int cmp = CompareStringOrdinal(sa, (int)la, sb, (int)lb, TRUE);
    if (cmp == CSTR_LESS_THAN) return -1;
    if (cmp == CSTR_GREATER_THAN) return 1;
    cmp = CompareStringOrdinal(sa, -1, sb, -1, FALSE);
    return (cmp == CSTR_GREATER_THAN) - (cmp == CSTR_LESS_THAN);
}
static HANDLE inherited(HANDLE original) {
    HANDLE result = INVALID_HANDLE_VALUE;
    if (!original || original == INVALID_HANDLE_VALUE || !DuplicateHandle(GetCurrentProcess(), original, GetCurrentProcess(), &result, 0, TRUE, DUPLICATE_SAME_ACCESS)) return INVALID_HANDLE_VALUE;
    return result;
}
static volatile LONG64 temp_sequence;
static wchar_t *put_hex(wchar_t *p, unsigned long long v) {
    static const wchar_t hex[] = L"0123456789abcdef";
    for (int shift = 60; shift >= 0; shift -= 4) *p++ = hex[(v >> shift) & 15];
    return p;
}
/* Atomically creates an inheritable, exclusive, delete-on-close temporary file,
 * supporting long paths via the \\?\ prefix without a reopen race. */
static HANDLE temp_file(const wchar_t *prefix) {
    wchar_t *base = malloc(32768 * sizeof(wchar_t));
    wchar_t *full = malloc(32768 * sizeof(wchar_t));
    wchar_t *path = malloc(32768 * sizeof(wchar_t));
    if (!base || !full || !path) { free(base); free(full); free(path); return INVALID_HANDLE_VALUE; }
    DWORD bn = GetTempPathW(32768, base);
    if (!bn || bn >= 32768) { free(base); free(full); free(path); return INVALID_HANDLE_VALUE; }
    DWORD fn = GetFullPathNameW(base, 32768, full, NULL);
    if (!fn || fn >= 32768) { free(base); free(full); free(path); return INVALID_HANDLE_VALUE; }
    size_t pos = 0;
    if (wcsncmp(full, L"\\\\?\\", 4) == 0) {
        if (fn >= 32700) { free(base); free(full); free(path); return INVALID_HANDLE_VALUE; }
        memcpy(path, full, fn * sizeof(wchar_t)); pos = fn;
    } else if (full[0] == L'\\' && full[1] == L'\\') {
        if (fn + 6 >= 32700) { free(base); free(full); free(path); return INVALID_HANDLE_VALUE; }
        memcpy(path, L"\\\\?\\UNC\\", 8 * sizeof(wchar_t));
        memcpy(path + 8, full + 2, (fn - 2) * sizeof(wchar_t)); pos = fn + 6;
    } else {
        if (fn + 4 >= 32700) { free(base); free(full); free(path); return INVALID_HANDLE_VALUE; }
        memcpy(path, L"\\\\?\\", 4 * sizeof(wchar_t));
        memcpy(path + 4, full, fn * sizeof(wchar_t)); pos = fn + 4;
    }
    if (pos && path[pos - 1] != L'\\') path[pos++] = L'\\';
    size_t plen = wcslen(prefix);
    if (pos + plen + 64 >= 32768) { free(base); free(full); free(path); return INVALID_HANDLE_VALUE; }
    SECURITY_ATTRIBUTES security = {sizeof(security), NULL, TRUE};
    unsigned long long pid = (unsigned long long)GetCurrentProcessId();
    HANDLE res = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 64; attempt++) {
        LARGE_INTEGER counter = {0}; QueryPerformanceCounter(&counter);
        unsigned long long seq = (unsigned long long)InterlockedIncrement64(&temp_sequence);
        wchar_t *at = path + pos;
        memcpy(at, prefix, plen * sizeof(wchar_t)); at += plen;
        *at++ = L'-'; at = put_hex(at, pid);
        *at++ = L'-'; at = put_hex(at, (unsigned long long)counter.QuadPart);
        *at++ = L'-'; at = put_hex(at, seq);
        memcpy(at, L".tmp", 5 * sizeof(wchar_t));
        HANDLE file = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, 0, &security, CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
        if (file != INVALID_HANDLE_VALUE) { res = file; break; }
        DWORD err = GetLastError();
        if (err != ERROR_FILE_EXISTS && err != ERROR_ALREADY_EXISTS) break;
    }
    free(base); free(full); free(path);
    return res;
}
/* Writes input to an inheritable, delete-on-close temporary file positioned at
 * its start, for use as a child's standard input. */
static HANDLE input_file(const char *input, int64_t size) {
    HANDLE file = temp_file(L"oci");
    if (file == INVALID_HANDLE_VALUE) return INVALID_HANDLE_VALUE;
    for (int64_t done = 0; done < size; ) {
        DWORD chunk = size - done > 1 << 30 ? 1 << 30 : (DWORD)(size - done), written = 0;
        if (!WriteFile(file, input + done, chunk, &written, NULL) || !written) { CloseHandle(file); return INVALID_HANDLE_VALUE; }
        done += written;
    }
    LARGE_INTEGER zero = {0};
    if (!SetFilePointerEx(file, zero, NULL, FILE_BEGIN)) { CloseHandle(file); return INVALID_HANDLE_VALUE; }
    return file;
}
/* Starts p with the given standard-input and capture handles (either may be
 * INVALID_HANDLE_VALUE to inherit). Returns the process handle or NULL. */
static HANDLE spawn(OceanProcess *p, HANDLE input, HANDLE capture) {
    if (!p->path || !*p->path) { fail(p, "exec: executable not found"); return NULL; }
    char *joined = NULL;
    const char *lookup = p->path;
    int has_sep = strchr(p->path, '/') != NULL || strchr(p->path, '\\') != NULL;
    if (p->directory && *p->directory && has_sep && !is_win_abs(p->path) && !is_win_drive(p->path)) {
        if (p->path[0] == '\\' || p->path[0] == '/') {
            if (is_win_drive(p->directory)) {
                size_t plen = strlen(p->path);
                if (plen > SIZE_MAX - 3) { fail(p, "exec: allocation failed"); return NULL; }
                joined = malloc(plen + 3);
                if (!joined) { fail(p, "exec: allocation failed"); return NULL; }
                joined[0] = p->directory[0];
                joined[1] = ':';
                memcpy(joined + 2, p->path, plen + 1);
                lookup = joined;
            }
        } else {
            size_t dlen = strlen(p->directory), plen = strlen(p->path);
            int need_sep = p->directory[dlen - 1] != '\\' && p->directory[dlen - 1] != '/';
            if (dlen > SIZE_MAX - plen - 2) { fail(p, "exec: allocation failed"); return NULL; }
            joined = malloc(dlen + (need_sep ? 1 : 0) + plen + 1);
            if (!joined) { fail(p, "exec: allocation failed"); return NULL; }
            memcpy(joined, p->directory, dlen);
            if (need_sep) joined[dlen++] = '\\';
            memcpy(joined + dlen, p->path, plen + 1);
            lookup = joined;
        }
    }
    char *resolved = ocean_process_lookpath(lookup);
    free(joined);
    if (!resolved) { fail(p, "exec: executable not found"); return NULL; }
    wchar_t *application = wide(resolved), *line = command_line(p->argv);
    wchar_t *directory = p->directory && *p->directory ? wide(p->directory) : NULL;
    free(resolved);
    if (!application || !line || (p->directory && *p->directory && !directory)) { free(application); free(line); free(directory); fail(p, "exec: invalid UTF-8 or allocation failed"); return NULL; }
    wchar_t *environment = NULL;
    if (p->environment) {
        size_t total = 0;
        for (size_t i = 0; p->environment[i]; i++) if (*p->environment[i]) total++;
        wchar_t **entries = calloc(total ? total : 1, sizeof(*entries));
        if (!entries) { free(application); free(line); free(directory); fail(p, "exec: allocation failed"); return NULL; }
        size_t count = 2, filled = 0;
        int valid = 1;
        for (size_t i = 0; p->environment[i]; i++) {
            if (!*p->environment[i]) continue;
            wchar_t *w = wide(p->environment[i]);
            if (!w) { valid = 0; break; }
            size_t len = wcslen(w) + 1;
            if (len > SIZE_MAX / sizeof(*environment) - count) { free(w); valid = 0; break; }
            count += len;
            entries[filled++] = w;
        }
        if (!valid) { for (size_t i = 0; i < filled; i++) free(entries[i]); free(entries); free(application); free(line); free(directory); fail(p, "exec: invalid environment"); return NULL; }
        if (filled > 1) qsort(entries, filled, sizeof(*entries), compare_env);
        environment = calloc(count, sizeof(*environment));
        if (!environment) { for (size_t i = 0; i < filled; i++) free(entries[i]); free(entries); free(application); free(line); free(directory); fail(p, "exec: allocation failed"); return NULL; }
        wchar_t *at = environment;
        for (size_t i = 0; i < filled; i++) { size_t n = wcslen(entries[i]) + 1; memcpy(at, entries[i], n * sizeof(*at)); at += n; free(entries[i]); }
        free(entries);
    }
    HANDLE handles[3] = {input != INVALID_HANDLE_VALUE ? input : inherited(GetStdHandle(STD_INPUT_HANDLE)), p->capture ? capture : inherited(GetStdHandle(STD_OUTPUT_HANDLE)), p->combined ? capture : inherited(GetStdHandle(STD_ERROR_HANDLE))};
    STARTUPINFOEXW startup = {0}; startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = handles[0]; startup.StartupInfo.hStdOutput = handles[1]; startup.StartupInfo.hStdError = handles[2];
    HANDLE allowed[3]; size_t used = 0;
    for (int i = 0; i < 3; i++) if (handles[i] != INVALID_HANDLE_VALUE) { int duplicate = 0; for (size_t j = 0; j < used; j++) if (allowed[j] == handles[i]) duplicate = 1; if (!duplicate) allowed[used++] = handles[i]; }
    int initialized = 0, configured = 1;
    DWORD create_flags = CREATE_UNICODE_ENVIRONMENT;
    if (used > 0) {
        SIZE_T bytes = 0; InitializeProcThreadAttributeList(NULL, 1, 0, &bytes);
        startup.lpAttributeList = malloc(bytes);
        initialized = startup.lpAttributeList && InitializeProcThreadAttributeList(startup.lpAttributeList, 1, 0, &bytes);
        configured = initialized && UpdateProcThreadAttribute(startup.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, allowed, used * sizeof(HANDLE), NULL, NULL);
        create_flags |= EXTENDED_STARTUPINFO_PRESENT;
    }
    PROCESS_INFORMATION process = {0};
    int created = configured && CreateProcessW(application, line, NULL, NULL, used > 0 ? TRUE : FALSE, create_flags, environment, directory, &startup.StartupInfo, &process);
    if (initialized) DeleteProcThreadAttributeList(startup.lpAttributeList); free(startup.lpAttributeList);
    for (int i = 0; i < 3; i++) if (handles[i] != INVALID_HANDLE_VALUE && handles[i] != capture && handles[i] != input) CloseHandle(handles[i]);
    free(application); free(line); free(directory); free(environment);
    if (!created) { fail(p, "exec: executable could not be started"); return NULL; }
    CloseHandle(process.hThread);
    return process.hProcess;
}
int32_t ocean_process_run_input(OceanProcess *p, const char *input, int64_t input_size, int64_t has_input) {
    p->exit_code = -1; p->output = NULL; p->output_size = 0; p->error = NULL;
    size_t out_cap = 0;
    HANDLE capture = INVALID_HANDLE_VALUE, stdin_file = INVALID_HANDLE_VALUE;
    if (p->capture) {
        capture = temp_file(L"ocx");
        if (capture == INVALID_HANDLE_VALUE) return fail(p, "exec: cannot create output file");
    }
    if (has_input && (stdin_file = input_file(input, input_size)) == INVALID_HANDLE_VALUE) { if (capture != INVALID_HANDLE_VALUE) CloseHandle(capture); return fail(p, "exec: cannot create input file"); }
    HANDLE child = spawn(p, stdin_file, capture);
    if (stdin_file != INVALID_HANDLE_VALUE) CloseHandle(stdin_file);
    if (!child) { if (capture != INVALID_HANDLE_VALUE) CloseHandle(capture); return 1; }
    DWORD code = 0;
    DWORD waiting;
    do { waiting = WaitForSingleObject(child, 20); if (interrupted) TerminateProcess(child, 130); } while (waiting == WAIT_TIMEOUT);
    int waited = waiting == WAIT_OBJECT_0 && GetExitCodeProcess(child, &code);
    CloseHandle(child); p->exit_code = waited ? (int64_t)code : -1;
    int read_ok = 1;
    if (capture != INVALID_HANDLE_VALUE) {
        LARGE_INTEGER zero = {0}; read_ok = SetFilePointerEx(capture, zero, NULL, FILE_BEGIN) != 0;
        char buffer[8192]; DWORD n;
        while (read_ok) { if (!ReadFile(capture, buffer, sizeof(buffer), &n, NULL)) { read_ok = 0; break; } if (!n) break; if (!append(p, &out_cap, buffer, n)) read_ok = 0; }
        CloseHandle(capture);
    }
    if (!waited) return fail(p, "exec: wait failed");
    if (!read_ok) return fail(p, "exec: output read failed");
    return code ? fail(p, "exec: process exited unsuccessfully") : 0;
}
/* Starts p without capture; *handle receives the process handle for wait/kill. */
int32_t ocean_process_start(OceanProcess *p, const char *input, int64_t input_size, int64_t has_input, int64_t *handle, int64_t *pid) {
    p->exit_code = -1; p->output = NULL; p->output_size = 0; p->error = NULL; *handle = 0; *pid = -1;
    HANDLE stdin_file = INVALID_HANDLE_VALUE;
    if (has_input && (stdin_file = input_file(input, input_size)) == INVALID_HANDLE_VALUE) return fail(p, "exec: cannot create input file");
    p->capture = 0; p->combined = 0;
    HANDLE child = spawn(p, stdin_file, INVALID_HANDLE_VALUE);
    if (stdin_file != INVALID_HANDLE_VALUE) CloseHandle(stdin_file);
    if (!child) return 1;
    *handle = (int64_t)(intptr_t)child; *pid = (int64_t)GetProcessId(child);
    return 0;
}
/* Returns 1 when the process has exited (releasing the handle), 0 while it
 * runs (only without block), or -1 on failure. */
int32_t ocean_process_wait(int64_t handle, int64_t block, int64_t *exit_code, int64_t *signal_number) {
    *exit_code = -1; *signal_number = 0;
    if (!handle || (HANDLE)(intptr_t)handle == INVALID_HANDLE_VALUE) return -1;
    HANDLE child = (HANDLE)(intptr_t)handle;
    DWORD waiting = WaitForSingleObject(child, block ? INFINITE : 0);
    if (waiting == WAIT_TIMEOUT) return 0;
    DWORD code = 0;
    int waited = waiting == WAIT_OBJECT_0 && GetExitCodeProcess(child, &code);
    CloseHandle(child);
    if (!waited) return -1;
    *exit_code = (int64_t)code; return 1;
}
int32_t ocean_process_test_kill(int64_t handle) { (void)handle; return -1; }
int32_t ocean_process_kill(int64_t handle) {
    if (!handle || (HANDLE)(intptr_t)handle == INVALID_HANDLE_VALUE) return -1;
    return TerminateProcess((HANDLE)(intptr_t)handle, 1) ? 0 : -1;
}
int32_t ocean_process_signal(int64_t handle, int64_t sig) { (void)handle; (void)sig; return -1; }
int32_t ocean_process_terminate(int64_t handle, int64_t pid, int64_t new_pgroup) {
    if (!handle || (HANDLE)(intptr_t)handle == INVALID_HANDLE_VALUE) return -1;
    if (new_pgroup && pid > 0 && pid <= 0xFFFFFFFFLL) {
        if (GenerateConsoleCtrlEvent(CTRL_BREAK_EVENT, (DWORD)pid)) return 0;
    }
    return TerminateProcess((HANDLE)(intptr_t)handle, 1) ? 0 : -1;
}
int32_t ocean_process_kill_group(int64_t handle, int64_t job_handle) {
    if (job_handle && (HANDLE)(intptr_t)job_handle != INVALID_HANDLE_VALUE) {
        return TerminateJobObject((HANDLE)(intptr_t)job_handle, 1) ? 0 : -1;
    }
    return ocean_process_kill(handle);
}
int32_t ocean_process_signal_group(int64_t handle, int64_t job_handle, int64_t sig) {
    if (sig == 9 || sig == 15) return ocean_process_kill_group(handle, job_handle);
    return -1;
}
void ocean_process_close_job(int64_t job_handle) {
    if (job_handle && (HANDLE)(intptr_t)job_handle != INVALID_HANDLE_VALUE) CloseHandle((HANDLE)(intptr_t)job_handle);
}
static HANDLE null_handle(DWORD access) {
    SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, TRUE};
    return CreateFileW(L"NUL", access, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
}
static wchar_t *build_win_env(OceanProcess *p, int64_t clear_env, int *ok) {
    *ok = 1;
    if (!p->environment) {
        if (!clear_env) return NULL;
        wchar_t *empty = calloc(2, sizeof(wchar_t));
        if (!empty) { *ok = 0; fail(p, "exec: allocation failed"); }
        return empty;
    }
    size_t total = 0;
    for (size_t i = 0; p->environment[i]; i++) if (*p->environment[i]) total++;
    wchar_t **entries = calloc(total ? total : 1, sizeof(*entries));
    if (!entries) { *ok = 0; fail(p, "exec: allocation failed"); return NULL; }
    size_t count = 2, filled = 0;
    int valid = 1;
    for (size_t i = 0; p->environment[i]; i++) {
        if (!*p->environment[i]) continue;
        wchar_t *w = wide(p->environment[i]);
        if (!w) { valid = 0; break; }
        size_t len = wcslen(w) + 1;
        if (len > SIZE_MAX / sizeof(wchar_t) - count) { free(w); valid = 0; break; }
        count += len;
        entries[filled++] = w;
    }
    if (!valid) {
        for (size_t i = 0; i < filled; i++) free(entries[i]);
        free(entries); *ok = 0; fail(p, "exec: invalid environment"); return NULL;
    }
    if (filled > 1) qsort(entries, filled, sizeof(*entries), compare_env);
    wchar_t *environment = calloc(count, sizeof(*environment));
    if (!environment) {
        for (size_t i = 0; i < filled; i++) free(entries[i]);
        free(entries); *ok = 0; fail(p, "exec: allocation failed"); return NULL;
    }
    wchar_t *at = environment;
    for (size_t i = 0; i < filled; i++) {
        size_t n = wcslen(entries[i]) + 1;
        memcpy(at, entries[i], n * sizeof(*at));
        at += n;
        free(entries[i]);
    }
    free(entries);
    return environment;
}
static int resolve_win_app(OceanProcess *p, wchar_t **app_out, wchar_t **line_out, wchar_t **dir_out) {
    *app_out = NULL; *line_out = NULL; *dir_out = NULL;
    if (!p->path || !*p->path) { fail(p, "exec: executable not found"); return 0; }
    char *joined = NULL;
    const char *lookup = p->path;
    int has_sep = strchr(p->path, '/') != NULL || strchr(p->path, '\\') != NULL;
    if (p->directory && *p->directory && has_sep && !is_win_abs(p->path) && !is_win_drive(p->path)) {
        if (p->path[0] == '\\' || p->path[0] == '/') {
            if (is_win_drive(p->directory)) {
                size_t plen = strlen(p->path);
                if (plen > SIZE_MAX - 3) { fail(p, "exec: allocation failed"); return 0; }
                joined = malloc(plen + 3);
                if (!joined) { fail(p, "exec: allocation failed"); return 0; }
                joined[0] = p->directory[0]; joined[1] = ':';
                memcpy(joined + 2, p->path, plen + 1);
                lookup = joined;
            }
        } else {
            size_t dlen = strlen(p->directory), plen = strlen(p->path);
            int need_sep = p->directory[dlen - 1] != '\\' && p->directory[dlen - 1] != '/';
            if (dlen > SIZE_MAX - plen - 2) { fail(p, "exec: allocation failed"); return 0; }
            joined = malloc(dlen + (need_sep ? 1 : 0) + plen + 1);
            if (!joined) { fail(p, "exec: allocation failed"); return 0; }
            memcpy(joined, p->directory, dlen);
            if (need_sep) joined[dlen++] = '\\';
            memcpy(joined + dlen, p->path, plen + 1);
            lookup = joined;
        }
    }
    char *resolved = ocean_process_lookpath(lookup);
    free(joined);
    if (!resolved) { fail(p, "exec: executable not found"); return 0; }
    wchar_t *application = wide(resolved), *line = command_line(p->argv);
    wchar_t *directory = p->directory && *p->directory ? wide(p->directory) : NULL;
    free(resolved);
    if (!application || !line || (p->directory && *p->directory && !directory)) {
        free(application); free(line); free(directory);
        fail(p, "exec: invalid UTF-8 or allocation failed"); return 0;
    }
    *app_out = application; *line_out = line; *dir_out = directory;
    return 1;
}
int32_t ocean_process_start_ex(OceanProcess *p, const OceanStartOptions *opts, int64_t *handle, int64_t *pid, int64_t *job_handle) {
    p->exit_code = -1; p->output = NULL; p->output_size = 0; p->error = NULL;
    *handle = 0; *pid = -1; *job_handle = 0;
    if (!opts) return fail(p, "exec: invalid start options");
    wchar_t *application = NULL, *line = NULL, *directory = NULL;
    if (!resolve_win_app(p, &application, &line, &directory)) return 1;
    int env_ok = 0;
    wchar_t *environment = build_win_env(p, opts->clear_env, &env_ok);
    if (!env_ok) { free(application); free(line); free(directory); return 1; }

    HANDLE handles[3] = {INVALID_HANDLE_VALUE, INVALID_HANDLE_VALUE, INVALID_HANDLE_VALUE};
    int owned[3] = {0, 0, 0};
    int setup_ok = 1;
    if (opts->stdin_mode == 0) { handles[0] = inherited(GetStdHandle(STD_INPUT_HANDLE)); owned[0] = handles[0] != INVALID_HANDLE_VALUE; }
    else if (opts->stdin_mode == 1) { handles[0] = null_handle(GENERIC_READ); owned[0] = 1; if (handles[0] == INVALID_HANDLE_VALUE) setup_ok = 0; }
    else if (opts->stdin_mode == 2) { handles[0] = inherited((HANDLE)(intptr_t)opts->stdin_handle); owned[0] = 1; if (handles[0] == INVALID_HANDLE_VALUE) setup_ok = 0; }
    else if (opts->stdin_mode == 3) { handles[0] = input_file(opts->input, opts->input_size); owned[0] = 1; if (handles[0] == INVALID_HANDLE_VALUE) setup_ok = 0; }
    else setup_ok = 0;

    if (setup_ok) {
        if (opts->stdout_mode == 0) { handles[1] = inherited(GetStdHandle(STD_OUTPUT_HANDLE)); owned[1] = handles[1] != INVALID_HANDLE_VALUE; }
        else if (opts->stdout_mode == 1) { handles[1] = null_handle(GENERIC_WRITE); owned[1] = 1; if (handles[1] == INVALID_HANDLE_VALUE) setup_ok = 0; }
        else if (opts->stdout_mode == 2) { handles[1] = inherited((HANDLE)(intptr_t)opts->stdout_handle); owned[1] = 1; if (handles[1] == INVALID_HANDLE_VALUE) setup_ok = 0; }
        else setup_ok = 0;
    }
    if (setup_ok) {
        if (opts->stderr_mode == 0) { handles[2] = inherited(GetStdHandle(STD_ERROR_HANDLE)); owned[2] = handles[2] != INVALID_HANDLE_VALUE; }
        else if (opts->stderr_mode == 1) { handles[2] = null_handle(GENERIC_WRITE); owned[2] = 1; if (handles[2] == INVALID_HANDLE_VALUE) setup_ok = 0; }
        else if (opts->stderr_mode == 2) { handles[2] = inherited((HANDLE)(intptr_t)opts->stderr_handle); owned[2] = 1; if (handles[2] == INVALID_HANDLE_VALUE) setup_ok = 0; }
        else if (opts->stderr_mode == 3) { handles[2] = handles[1]; owned[2] = 0; }
        else setup_ok = 0;
    }
    if (!setup_ok) {
        for (int i = 0; i < 3; i++) if (owned[i] && handles[i] != INVALID_HANDLE_VALUE) CloseHandle(handles[i]);
        free(application); free(line); free(directory); free(environment);
        return fail(p, "exec: cannot configure standard streams");
    }

    HANDLE job = NULL;
    if (opts->new_process_group || opts->kill_on_parent_exit) {
        job = CreateJobObjectW(NULL, NULL);
        if (!job) {
            for (int i = 0; i < 3; i++) if (owned[i] && handles[i] != INVALID_HANDLE_VALUE) CloseHandle(handles[i]);
            free(application); free(line); free(directory); free(environment);
            return fail(p, "exec: cannot create job object");
        }
        if (opts->kill_on_parent_exit) {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION info = {0};
            info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info, sizeof(info))) {
                CloseHandle(job);
                for (int i = 0; i < 3; i++) if (owned[i] && handles[i] != INVALID_HANDLE_VALUE) CloseHandle(handles[i]);
                free(application); free(line); free(directory); free(environment);
                return fail(p, "exec: cannot configure job object");
            }
        }
    }

    STARTUPINFOEXW startup = {0}; startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = handles[0];
    startup.StartupInfo.hStdOutput = handles[1];
    startup.StartupInfo.hStdError = handles[2];
    HANDLE allowed[3]; size_t used = 0;
    for (int i = 0; i < 3; i++) {
        if (handles[i] != INVALID_HANDLE_VALUE) {
            int dup = 0;
            for (size_t j = 0; j < used; j++) if (allowed[j] == handles[i]) dup = 1;
            if (!dup) allowed[used++] = handles[i];
        }
    }
    int initialized = 0, configured = 1;
    DWORD create_flags = CREATE_UNICODE_ENVIRONMENT;
    if (opts->new_process_group) create_flags |= CREATE_NEW_PROCESS_GROUP;
    if (job) create_flags |= CREATE_SUSPENDED;
    if (used > 0) {
        SIZE_T bytes = 0; InitializeProcThreadAttributeList(NULL, 1, 0, &bytes);
        startup.lpAttributeList = malloc(bytes);
        initialized = startup.lpAttributeList && InitializeProcThreadAttributeList(startup.lpAttributeList, 1, 0, &bytes);
        configured = initialized && UpdateProcThreadAttribute(startup.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, allowed, used * sizeof(HANDLE), NULL, NULL);
        create_flags |= EXTENDED_STARTUPINFO_PRESENT;
    }
    PROCESS_INFORMATION process = {0};
    int created = configured && CreateProcessW(application, line, NULL, NULL, used > 0 ? TRUE : FALSE, create_flags, environment, directory, &startup.StartupInfo, &process);
    if (initialized) DeleteProcThreadAttributeList(startup.lpAttributeList);
    free(startup.lpAttributeList);
    for (int i = 0; i < 3; i++) if (owned[i] && handles[i] != INVALID_HANDLE_VALUE) CloseHandle(handles[i]);
    free(application); free(line); free(directory); free(environment);
    if (!created) {
        if (job) CloseHandle(job);
        return fail(p, "exec: executable could not be started");
    }
    if (job) {
        if (!AssignProcessToJobObject(job, process.hProcess)) {
            TerminateProcess(process.hProcess, 1);
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            CloseHandle(job);
            return fail(p, "exec: cannot assign process to job object");
        }
        ResumeThread(process.hThread);
    }
    CloseHandle(process.hThread);
    *handle = (int64_t)(intptr_t)process.hProcess;
    *pid = (int64_t)GetProcessId(process.hProcess);
    *job_handle = job ? (int64_t)(intptr_t)job : 0;
    return 0;
}

typedef void *OceanHPCON;
typedef HRESULT (WINAPI *CreatePseudoConsoleFn)(COORD, HANDLE, HANDLE, DWORD, OceanHPCON *);
typedef HRESULT (WINAPI *ResizePseudoConsoleFn)(OceanHPCON, COORD);
typedef void (WINAPI *ClosePseudoConsoleFn)(OceanHPCON);
#ifndef PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE
#define PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE 0x00020016
#endif

int32_t ocean_pty_open(int64_t rows, int64_t cols, int64_t *master_fd, int64_t *slave_fd) {
    (void)rows; (void)cols; *master_fd = -1; *slave_fd = -1;
    return -1;
}
int32_t ocean_pty_start(OceanProcess *p, int64_t rows, int64_t cols, int64_t clear_env,
                        int64_t *read_handle, int64_t *write_handle, int64_t *pty_handle,
                        int64_t *proc_handle, int64_t *pid) {
    p->exit_code = -1; p->output = NULL; p->output_size = 0; p->error = NULL;
    *read_handle = -1; *write_handle = -1; *pty_handle = 0; *proc_handle = 0; *pid = -1;
    if (rows <= 0 || rows > 32767 || cols <= 0 || cols > 32767) return fail(p, "pty: invalid window size");
    HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
    CreatePseudoConsoleFn create_pty = k32 ? (CreatePseudoConsoleFn)(void *)GetProcAddress(k32, "CreatePseudoConsole") : NULL;
    ClosePseudoConsoleFn close_pty = k32 ? (ClosePseudoConsoleFn)(void *)GetProcAddress(k32, "ClosePseudoConsole") : NULL;
    if (!create_pty || !close_pty) return fail(p, "pty: ConPTY is unavailable on this Windows version");

    wchar_t *application = NULL, *line = NULL, *directory = NULL;
    if (!resolve_win_app(p, &application, &line, &directory)) return 1;
    int env_ok = 0;
    wchar_t *environment = build_win_env(p, clear_env, &env_ok);
    if (!env_ok) { free(application); free(line); free(directory); return 1; }

    HANDLE in_read = INVALID_HANDLE_VALUE, in_write = INVALID_HANDLE_VALUE;
    HANDLE out_read = INVALID_HANDLE_VALUE, out_write = INVALID_HANDLE_VALUE;
    SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, FALSE};
    if (!CreatePipe(&in_read, &in_write, &sa, 0) || !CreatePipe(&out_read, &out_write, &sa, 0)) {
        if (in_read != INVALID_HANDLE_VALUE) CloseHandle(in_read);
        if (in_write != INVALID_HANDLE_VALUE) CloseHandle(in_write);
        if (out_read != INVALID_HANDLE_VALUE) CloseHandle(out_read);
        if (out_write != INVALID_HANDLE_VALUE) CloseHandle(out_write);
        free(application); free(line); free(directory); free(environment);
        return fail(p, "pty: cannot create pipes");
    }
    COORD size = {(SHORT)cols, (SHORT)rows};
    OceanHPCON hpc = NULL;
    if (create_pty(size, in_read, out_write, 0, &hpc) != S_OK || !hpc) {
        CloseHandle(in_read); CloseHandle(in_write); CloseHandle(out_read); CloseHandle(out_write);
        free(application); free(line); free(directory); free(environment);
        return fail(p, "pty: cannot create pseudo console");
    }
    STARTUPINFOEXW startup = {0}; startup.StartupInfo.cb = sizeof(startup);
    SIZE_T bytes = 0; InitializeProcThreadAttributeList(NULL, 1, 0, &bytes);
    startup.lpAttributeList = malloc(bytes);
    int initialized = startup.lpAttributeList && InitializeProcThreadAttributeList(startup.lpAttributeList, 1, 0, &bytes);
    int configured = initialized && UpdateProcThreadAttribute(startup.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, hpc, sizeof(hpc), NULL, NULL);
    PROCESS_INFORMATION process = {0};
    int created = configured && CreateProcessW(application, line, NULL, NULL, FALSE,
        CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT, environment, directory, &startup.StartupInfo, &process);
    if (initialized) DeleteProcThreadAttributeList(startup.lpAttributeList);
    free(startup.lpAttributeList);
    CloseHandle(in_read);
    CloseHandle(out_write);
    free(application); free(line); free(directory); free(environment);
    if (!created) {
        close_pty(hpc);
        CloseHandle(in_write);
        CloseHandle(out_read);
        return fail(p, "pty: executable could not be started");
    }
    CloseHandle(process.hThread);
    *read_handle = (int64_t)(intptr_t)out_read;
    *write_handle = (int64_t)(intptr_t)in_write;
    *pty_handle = (int64_t)(intptr_t)hpc;
    *proc_handle = (int64_t)(intptr_t)process.hProcess;
    *pid = (int64_t)GetProcessId(process.hProcess);
    return 0;
}
int32_t ocean_pty_resize(int64_t pty_handle, int64_t rows, int64_t cols) {
    if (!pty_handle || rows <= 0 || rows > 32767 || cols <= 0 || cols > 32767) return -1;
    HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
    ResizePseudoConsoleFn resize_pty = k32 ? (ResizePseudoConsoleFn)(void *)GetProcAddress(k32, "ResizePseudoConsole") : NULL;
    if (!resize_pty) return -1;
    COORD size = {(SHORT)cols, (SHORT)rows};
    return resize_pty((OceanHPCON)(intptr_t)pty_handle, size) == S_OK ? 0 : -1;
}
void ocean_pty_close(int64_t pty_handle) {
    if (!pty_handle) return;
    HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
    ClosePseudoConsoleFn close_pty = k32 ? (ClosePseudoConsoleFn)(void *)GetProcAddress(k32, "ClosePseudoConsole") : NULL;
    if (close_pty) close_pty((OceanHPCON)(intptr_t)pty_handle);
}
int32_t ocean_process_run(OceanProcess *p) { return ocean_process_run_input(p, NULL, 0, 0); }
#else
char *ocean_process_argument(int64_t index) { (void)index; return NULL; }
char *ocean_process_lookpath(const char *name) {
    if (!name || !*name) return NULL;
    const char *path = getenv("PATH");
    int explicit = strchr(name, '/') != NULL;
    if (!explicit && (!path || !*path)) return NULL;
    if (!path) path = "";
    for (const char *at = path; ; ) {
        const char *end = strchr(at, ':'); size_t n = end ? (size_t)(end - at) : strlen(at);
        char *candidate = explicit ? strdup(name) : malloc(n + strlen(name) + 3);
        if (!candidate) return NULL;
        if (!explicit) {
            if (!n) {
                free(candidate);
                if (!end) return NULL;
                at = end + 1;
                continue;
            }
            memcpy(candidate, at, n); candidate[n] = '/'; strcpy(candidate + n + 1, name);
        }
        struct stat st;
        if (!access(candidate, X_OK) && stat(candidate, &st) == 0 && S_ISREG(st.st_mode)) {
            if (!explicit && candidate[0] != '/') { free(candidate); return NULL; }
            return candidate;
        }
        free(candidate); if (explicit || !end) return NULL; at = end + 1;
    }
}
// New SDKs deprecate the _np spelling, but older macOS releases still need it.
static int add_directory(posix_spawn_file_actions_t *actions, const char *directory) {
#ifdef __APPLE__
#if defined(__MAC_26_0) && __MAC_OS_X_VERSION_MAX_ALLOWED >= __MAC_26_0
    if (__builtin_available(macOS 26.0, *))
        return posix_spawn_file_actions_addchdir(actions, directory);
#endif
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    int result = posix_spawn_file_actions_addchdir_np(actions, directory);
#pragma clang diagnostic pop
    return result;
#else
    return posix_spawn_file_actions_addchdir_np(actions, directory);
#endif
}
/* Creates an unlinked, close-on-exec temporary file descriptor >= 3 so it
 * cannot leak to concurrently spawned children or collide with fds 0..2. */
static int temp_fd(void) {
    const char *dir = getenv("TMPDIR");
    if (!dir || !*dir) dir = "/tmp";
    size_t n = strlen(dir);
    while (n > 1 && dir[n - 1] == '/') n--;
    char *path = malloc(n + 16);
    if (!path) return -1;
    memcpy(path, dir, n);
    memcpy(path + n, "/ocean-XXXXXX", 14);
    int fd = mkostemp(path, O_CLOEXEC);
    if (fd >= 0) unlink(path);
    free(path);
    if (fd < 0) return -1;
    if (fd < 3) {
        int moved = fcntl(fd, F_DUPFD_CLOEXEC, 3);
        close(fd);
        if (moved < 0) return -1;
        fd = moved;
    }
    return fd;
}
/* A rewound temporary file holding input, for a child's standard input. */
static int input_file(const char *input, int64_t size) {
    int fd = temp_fd();
    if (fd < 0) return -1;
    for (int64_t done = 0; done < size; ) {
        ssize_t w = write(fd, input + done, (size_t)(size - done));
        if (w < 0) { if (errno == EINTR) continue; close(fd); return -1; }
        if (w == 0) { close(fd); return -1; }
        done += w;
    }
    if (lseek(fd, 0, SEEK_SET) < 0) { close(fd); return -1; }
    return fd;
}
/* Starts p with optional standard-input and capture fds (>= 3); returns the pid or -1. */
static pid_t spawn(OceanProcess *p, int input, int capture) {
    const char *exec_path = p->path;
    char *resolved = NULL;
    if (!exec_path || !*exec_path) { fail(p, "exec: executable could not be started"); return -1; }
    if (!strchr(exec_path, '/')) {
        resolved = ocean_process_lookpath(exec_path);
        if (!resolved) { fail(p, "exec: executable not found or resolves relative to current directory"); return -1; }
        exec_path = resolved;
    }
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions)) { free(resolved); fail(p, "exec: cannot initialize spawn actions"); return -1; }
    int failed = 0;
    if (input >= 0) failed = posix_spawn_file_actions_adddup2(&actions, input, 0);
    if (!failed && capture >= 0) {
        failed = posix_spawn_file_actions_adddup2(&actions, capture, 1);
        if (!failed && p->combined) failed = posix_spawn_file_actions_adddup2(&actions, capture, 2);
    }
    if (!failed && p->directory && *p->directory) failed = add_directory(&actions, p->directory);
#ifdef __APPLE__
    char **env = p->environment ? (char **)p->environment : *_NSGetEnviron();
#else
    char **env = p->environment ? (char **)p->environment : environ;
#endif
    pid_t child = -1;
    if (!failed) failed = posix_spawn(&child, exec_path, &actions, NULL, (char *const *)p->argv, env);
    free(resolved);
    posix_spawn_file_actions_destroy(&actions);
    if (failed) { fail(p, "exec: executable could not be started"); return -1; }
    return child;
}
int32_t ocean_process_run_input(OceanProcess *p, const char *input, int64_t input_size, int64_t has_input) {
    p->exit_code = -1; p->output = NULL; p->output_size = 0; p->error = NULL;
    size_t out_cap = 0;
    int file = p->capture ? temp_fd() : -1;
    if (p->capture && file < 0) return fail(p, "exec: executable could not be started");
    int stdin_file = has_input ? input_file(input, input_size) : -1;
    if (has_input && stdin_file < 0) { if (file >= 0) close(file); return fail(p, "exec: cannot create input file"); }
    pid_t child = spawn(p, stdin_file, file);
    if (stdin_file >= 0) close(stdin_file);
    if (child < 0) { if (file >= 0) close(file); return 1; }
    int status;
    int signaled = 0;
    for (;;) {
        pid_t waited = waitpid(child, &status, WNOHANG);
        if (waited == child) break;
        if (waited < 0 && errno != EINTR) {
            if (file >= 0) close(file);
            return fail(p, "exec: wait failed");
        }
        if (interrupted && !signaled) {
            kill(child, SIGTERM);
            signaled = 1;
        }
        // Bound the delay even if a handler ran just before sleeping.
        struct timespec delay = {0, 10000000};
        nanosleep(&delay, NULL);
    }
    p->exit_code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    int read_ok = 1;
    if (file >= 0) {
        if (lseek(file, 0, SEEK_SET) < 0) read_ok = 0;
        char buffer[8192];
        while (read_ok) {
            ssize_t n = read(file, buffer, sizeof(buffer));
            if (n < 0) { if (errno == EINTR) continue; read_ok = 0; break; }
            if (n == 0) break;
            if (!append(p, &out_cap, buffer, (size_t)n)) read_ok = 0;
        }
        close(file);
    }
    if (!read_ok) return fail(p, "exec: output read failed");
    return p->exit_code ? fail(p, "exec: process exited unsuccessfully") : 0;
}
/* Starts p without capture; *handle receives the pid for wait/kill. */
int32_t ocean_process_start(OceanProcess *p, const char *input, int64_t input_size, int64_t has_input, int64_t *handle, int64_t *pid) {
    p->exit_code = -1; p->output = NULL; p->output_size = 0; p->error = NULL; *handle = 0; *pid = -1;
    int stdin_file = has_input ? input_file(input, input_size) : -1;
    if (has_input && stdin_file < 0) return fail(p, "exec: cannot create input file");
    p->capture = 0; p->combined = 0;
    pid_t child = spawn(p, stdin_file, -1);
    if (stdin_file >= 0) close(stdin_file);
    if (child < 0) return 1;
    *handle = child; *pid = child;
    return 0;
}
/* Returns 1 when the process has exited (reaping it), 0 while it runs (only
 * without block), or -1 on failure. A signal exit reports exit code -1. */
int32_t ocean_process_wait(int64_t handle, int64_t block, int64_t *exit_code, int64_t *signal_number) {
    *exit_code = -1; *signal_number = 0;
    if (handle <= 0 || handle > INT32_MAX) return -1;
    int status; pid_t result;
    while ((result = waitpid((pid_t)handle, &status, block ? 0 : WNOHANG)) < 0) if (errno != EINTR) return -1;
    if (result == 0) return 0;
    if (WIFEXITED(status)) *exit_code = WEXITSTATUS(status);
    else if (WIFSIGNALED(status)) *signal_number = WTERMSIG(status);
    return 1;
}
static int send_kill(int64_t handle, int (*send)(pid_t, int)) {
    if (handle <= 0 || handle > INT32_MAX) return -1;
    return send((pid_t)handle, SIGKILL) ? -1 : 0;
}
int32_t ocean_process_kill(int64_t handle) { return send_kill(handle, kill); }
/* The regression test uses a harmless stand-in for the signaling syscall. */
static int record_kill_attempt(pid_t pid, int signal) { (void)pid; (void)signal; return 0; }
int32_t ocean_process_test_kill(int64_t handle) { return send_kill(handle, record_kill_attempt); }
int32_t ocean_process_signal(int64_t handle, int64_t sig) {
    if (handle <= 0 || handle > INT32_MAX || sig < 0 || sig > INT32_MAX) return -1;
    return kill((pid_t)handle, (int)sig) ? -1 : 0;
}
int32_t ocean_process_terminate(int64_t handle, int64_t pid, int64_t new_pgroup) {
    (void)pid; (void)new_pgroup;
    return ocean_process_signal(handle, SIGTERM);
}
int32_t ocean_process_signal_group(int64_t handle, int64_t job_handle, int64_t sig) {
    (void)job_handle;
    if (handle <= 0 || handle > INT32_MAX || sig < 0 || sig > INT32_MAX) return -1;
    return kill(-(pid_t)handle, (int)sig) ? -1 : 0;
}
int32_t ocean_process_kill_group(int64_t handle, int64_t job_handle) {
    return ocean_process_signal_group(handle, job_handle, SIGKILL);
}
void ocean_process_close_job(int64_t job_handle) { (void)job_handle; }

static int move_fd_above_std(int fd) {
    if (fd < 0) return -1;
    if (fd >= 3) return fd;
    int moved = fcntl(fd, F_DUPFD_CLOEXEC, 3);
    if (moved < 0) return -1;
    close(fd);
    return moved;
}
static int open_devnull(int flags) {
    int fd = open("/dev/null", flags | O_CLOEXEC);
    if (fd >= 0 && fd < 3) {
        int moved = move_fd_above_std(fd);
        if (moved < 0) { close(fd); return -1; }
        fd = moved;
    }
    return fd;
}
static int dup_above_std(int fd, int *owned) {
    if (fd < 0) { *owned = 0; return -1; }
    if (fd >= 3) { *owned = 0; return fd; }
    int moved = fcntl(fd, F_DUPFD_CLOEXEC, 3);
    if (moved < 0) { *owned = 0; return -1; }
    *owned = 1;
    return moved;
}
static int pipe_cloexec(int fds[2]) {
#ifdef __linux__
    if (pipe2(fds, O_CLOEXEC) != 0) return -1;
#else
    if (pipe(fds) != 0) return -1;
    if (fcntl(fds[0], F_SETFD, FD_CLOEXEC) != 0 || fcntl(fds[1], F_SETFD, FD_CLOEXEC) != 0) {
        close(fds[0]); close(fds[1]); return -1;
    }
#endif
    int r = move_fd_above_std(fds[0]);
    if (r < 0) { close(fds[0]); close(fds[1]); return -1; }
    fds[0] = r;
    int w = move_fd_above_std(fds[1]);
    if (w < 0) { close(fds[0]); close(fds[1]); return -1; }
    fds[1] = w;
    return 0;
}
static char *empty_env_list[1] = { NULL };
static char **select_env(OceanProcess *p, int64_t clear_env) {
    if (p->environment) return (char **)p->environment;
    if (clear_env) return empty_env_list;
#ifdef __APPLE__
    return *_NSGetEnviron();
#else
    return environ;
#endif
}
static const char *resolve_posix_exec(OceanProcess *p, char **resolved_out) {
    *resolved_out = NULL;
    if (!p->path || !*p->path) { fail(p, "exec: executable could not be started"); return NULL; }
    if (!strchr(p->path, '/')) {
        char *resolved = ocean_process_lookpath(p->path);
        if (!resolved) { fail(p, "exec: executable not found or resolves relative to current directory"); return NULL; }
        *resolved_out = resolved;
        return resolved;
    }
    return p->path;
}
static int write_all_err(int fd, int err) {
    ssize_t n;
    do { n = write(fd, &err, sizeof(err)); } while (n < 0 && errno == EINTR);
    return n == (ssize_t)sizeof(err);
}
static int read_exec_err(int fd, int *err_out) {
    char *buf = (char *)err_out;
    size_t got = 0;
    while (got < sizeof(*err_out)) {
        ssize_t n = read(fd, buf + got, sizeof(*err_out) - got);
        if (n < 0) { if (errno == EINTR) continue; return -1; }
        if (n == 0) return got == 0 ? 0 : -1;
        got += (size_t)n;
    }
    return 1;
}

#ifdef __linux__
typedef struct {
    uint64_t d_ino;
    int64_t d_off;
    uint16_t d_reclen;
    uint8_t d_type;
    char d_name[];
} OceanDirent64;

/* Supervises child for the lifetime of the parent process (not the calling
 * thread) using pidfd_open on both the parent thread-group leader and child.
 * Double-forks so the watcher leaves no zombie and closes all unrelated fds. */
static void close_fds_from(int min_fd) {
#ifdef SYS_close_range
    if (syscall(SYS_close_range, (unsigned int)min_fd, ~0U, 0U) == 0) return;
#endif
#ifdef SYS_getdents64
    int dirfd = open("/proc/self/fd", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (dirfd >= 0) {
        char buf[4096];
        int ok = 1;
        for (;;) {
            long n = syscall(SYS_getdents64, dirfd, buf, sizeof(buf));
            if (n < 0) {
                if (errno == EINTR) continue;
                ok = 0;
                break;
            }
            if (n == 0) break;
            for (long pos = 0; pos < n; ) {
                OceanDirent64 *ent = (OceanDirent64 *)(buf + pos);
                if (ent->d_reclen == 0) { ok = 0; break; }
                pos += ent->d_reclen;
                const char *s = ent->d_name;
                if (s[0] < '0' || s[0] > '9') continue;
                int fd = 0;
                int valid = 1;
                for (; *s; s++) {
                    if (*s < '0' || *s > '9' || fd > (INT32_MAX - 9) / 10) { valid = 0; break; }
                    fd = fd * 10 + (*s - '0');
                }
                if (valid && fd >= min_fd && fd != dirfd) close(fd);
            }
            if (!ok) break;
        }
        close(dirfd);
        if (ok) return;
    }
#endif
    struct rlimit rl;
    long limit = 1024;
    if (getrlimit(RLIMIT_NOFILE, &rl) == 0) {
        if (rl.rlim_cur != RLIM_INFINITY && (long)rl.rlim_cur > limit) limit = (long)rl.rlim_cur;
        if (rl.rlim_max != RLIM_INFINITY && (long)rl.rlim_max > limit) limit = (long)rl.rlim_max;
    }
    if (limit > 1048576) limit = 1048576;
    for (int fd = min_fd; fd < (int)limit; fd++) close(fd);
}
static int spawn_parent_death_watcher(pid_t child, int new_process_group) {
#if defined(SYS_pidfd_open) && defined(SYS_pidfd_send_signal)
    int parent_fd = (int)syscall(SYS_pidfd_open, getpid(), 0U);
    if (parent_fd < 0) return -1;
    int moved = move_fd_above_std(parent_fd);
    if (moved < 0) { close(parent_fd); return -1; }
    parent_fd = moved;

    int child_fd = (int)syscall(SYS_pidfd_open, child, 0U);
    if (child_fd < 0) { close(parent_fd); return -1; }
    moved = move_fd_above_std(child_fd);
    if (moved < 0) { close(child_fd); close(parent_fd); return -1; }
    child_fd = moved;

    int ready_pipe[2];
    if (pipe_cloexec(ready_pipe) != 0) { close(child_fd); close(parent_fd); return -1; }

    pid_t helper = fork();
    if (helper < 0) { close(ready_pipe[0]); close(ready_pipe[1]); close(child_fd); close(parent_fd); return -1; }
    if (helper == 0) {
        pid_t watcher = fork();
        if (watcher < 0) _exit(127);
        if (watcher > 0) _exit(0);
        (void)setsid();
        if (dup2(parent_fd, 0) < 0 || dup2(child_fd, 1) < 0 || dup2(ready_pipe[1], 2) < 0) _exit(127);
        close_fds_from(3);
        char ok = '1';
        ssize_t w;
        do { w = write(2, &ok, 1); } while (w < 0 && errno == EINTR);
        close(2);
        if (w != 1) _exit(127);
        struct pollfd pfds[2] = {{0, POLLIN, 0}, {1, POLLIN, 0}};
        for (;;) {
            int r = poll(pfds, 2, -1);
            if (r < 0) { if (errno == EINTR) continue; _exit(0); }
            if (pfds[1].revents & (POLLIN | POLLHUP | POLLERR | POLLNVAL)) _exit(0);
            if (pfds[0].revents & (POLLIN | POLLHUP | POLLERR | POLLNVAL)) {
                if (new_process_group) (void)kill(-child, SIGKILL);
                if (syscall(SYS_pidfd_send_signal, 1, SIGKILL, NULL, 0U) != 0) (void)kill(child, SIGKILL);
                _exit(0);
            }
        }
    }
    close(ready_pipe[1]);
    close(child_fd);
    close(parent_fd);
    int st = 0;
    while (waitpid(helper, &st, 0) < 0 && errno == EINTR) {}
    char ready = 0;
    ssize_t got;
    do { got = read(ready_pipe[0], &ready, 1); } while (got < 0 && errno == EINTR);
    close(ready_pipe[0]);
    return (WIFEXITED(st) && WEXITSTATUS(st) == 0 && got == 1 && ready == '1') ? 0 : -1;
#else
    (void)child; (void)new_process_group;
    return -1;
#endif
}
#endif

int32_t ocean_process_start_ex(OceanProcess *p, const OceanStartOptions *opts, int64_t *handle, int64_t *pid, int64_t *job_handle) {
    p->exit_code = -1; p->output = NULL; p->output_size = 0; p->error = NULL;
    *handle = 0; *pid = -1; *job_handle = 0;
    if (!opts) return fail(p, "exec: invalid start options");

    char *resolved = NULL;
    const char *exec_path = resolve_posix_exec(p, &resolved);
    if (!exec_path) return 1;

    int fds[3] = {-1, -1, -1};
    int owned[3] = {0, 0, 0};
    int setup_ok = 1;
    if (opts->stdin_mode == 1) { fds[0] = open_devnull(O_RDONLY); owned[0] = 1; if (fds[0] < 0) setup_ok = 0; }
    else if (opts->stdin_mode == 2) {
        if (opts->stdin_handle < 0 || opts->stdin_handle > INT32_MAX) setup_ok = 0;
        else { fds[0] = dup_above_std((int)opts->stdin_handle, &owned[0]); if (fds[0] < 0) setup_ok = 0; }
    } else if (opts->stdin_mode == 3) { fds[0] = input_file(opts->input, opts->input_size); owned[0] = 1; if (fds[0] < 0) setup_ok = 0; }
    else if (opts->stdin_mode != 0) setup_ok = 0;

    if (setup_ok) {
        if (opts->stdout_mode == 1) { fds[1] = open_devnull(O_WRONLY); owned[1] = 1; if (fds[1] < 0) setup_ok = 0; }
        else if (opts->stdout_mode == 2) {
            if (opts->stdout_handle < 0 || opts->stdout_handle > INT32_MAX) setup_ok = 0;
            else { fds[1] = dup_above_std((int)opts->stdout_handle, &owned[1]); if (fds[1] < 0) setup_ok = 0; }
        } else if (opts->stdout_mode != 0) setup_ok = 0;
    }
    if (setup_ok) {
        if (opts->stderr_mode == 1) { fds[2] = open_devnull(O_WRONLY); owned[2] = 1; if (fds[2] < 0) setup_ok = 0; }
        else if (opts->stderr_mode == 2) {
            if (opts->stderr_handle < 0 || opts->stderr_handle > INT32_MAX) setup_ok = 0;
            else { fds[2] = dup_above_std((int)opts->stderr_handle, &owned[2]); if (fds[2] < 0) setup_ok = 0; }
        } else if (opts->stderr_mode == 3) {
            fds[2] = fds[1] >= 0 ? fds[1] : 1;
            owned[2] = 0;
        } else if (opts->stderr_mode != 0) setup_ok = 0;
    }
    if (!setup_ok) {
        for (int i = 0; i < 3; i++) if (owned[i] && fds[i] >= 0) close(fds[i]);
        free(resolved);
        return fail(p, "exec: cannot configure standard streams");
    }

    char **env = select_env(p, opts->clear_env);
    pid_t child = -1;

#ifdef __linux__
    if (opts->kill_on_parent_exit) {
        int go_sock[2], err_pipe[2];
        if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, go_sock) != 0) {
            for (int i = 0; i < 3; i++) if (owned[i] && fds[i] >= 0) close(fds[i]);
            free(resolved);
            return fail(p, "exec: cannot create sync socket");
        }
        int g0 = move_fd_above_std(go_sock[0]);
        if (g0 < 0) {
            close(go_sock[0]); close(go_sock[1]);
            for (int i = 0; i < 3; i++) if (owned[i] && fds[i] >= 0) close(fds[i]);
            free(resolved);
            return fail(p, "exec: cannot create sync socket");
        }
        go_sock[0] = g0;
        int g1 = move_fd_above_std(go_sock[1]);
        if (g1 < 0) {
            close(go_sock[0]); close(go_sock[1]);
            for (int i = 0; i < 3; i++) if (owned[i] && fds[i] >= 0) close(fds[i]);
            free(resolved);
            return fail(p, "exec: cannot create sync socket");
        }
        go_sock[1] = g1;
        if (pipe_cloexec(err_pipe) != 0) {
            close(go_sock[0]); close(go_sock[1]);
            for (int i = 0; i < 3; i++) if (owned[i] && fds[i] >= 0) close(fds[i]);
            free(resolved);
            return fail(p, "exec: cannot create status pipe");
        }
        child = fork();
        if (child < 0) {
            close(go_sock[0]); close(go_sock[1]); close(err_pipe[0]); close(err_pipe[1]);
            for (int i = 0; i < 3; i++) if (owned[i] && fds[i] >= 0) close(fds[i]);
            free(resolved);
            return fail(p, "exec: executable could not be started");
        }
        if (child == 0) {
            close(go_sock[1]);
            close(err_pipe[0]);
            /* Wait until parent confirms the process-lifetime death watcher is active.
             * If the parent dies or watcher setup fails, go_sock[1] closes and we exit
             * without ever execing. */
            char go = 0;
            ssize_t n;
            do { n = read(go_sock[0], &go, 1); } while (n < 0 && errno == EINTR);
            close(go_sock[0]);
            if (n != 1 || go != 'G') _exit(127);
            if (opts->new_process_group && setpgid(0, 0) != 0) { write_all_err(err_pipe[1], errno); _exit(127); }
            if (fds[0] >= 0 && dup2(fds[0], 0) < 0) { write_all_err(err_pipe[1], errno); _exit(127); }
            if (fds[1] >= 0 && dup2(fds[1], 1) < 0) { write_all_err(err_pipe[1], errno); _exit(127); }
            if (fds[2] >= 0 && dup2(fds[2], 2) < 0) { write_all_err(err_pipe[1], errno); _exit(127); }
            for (int i = 0; i < 3; i++) {
                int seen = 0;
                for (int j = 0; j < i; j++) if (fds[j] == fds[i]) seen = 1;
                if (fds[i] >= 3 && !owned[i] && !seen) close(fds[i]);
            }
            if (p->directory && *p->directory && chdir(p->directory) != 0) { write_all_err(err_pipe[1], errno); _exit(127); }
            execve(exec_path, (char *const *)p->argv, env);
            write_all_err(err_pipe[1], errno);
            _exit(127);
        }
        close(go_sock[0]);
        close(err_pipe[1]);
        for (int i = 0; i < 3; i++) if (owned[i] && fds[i] >= 0) close(fds[i]);
        free(resolved);
        if (spawn_parent_death_watcher(child, opts->new_process_group != 0) != 0) {
            close(go_sock[1]);
            close(err_pipe[0]);
            int st;
            while (waitpid(child, &st, 0) < 0 && errno == EINTR) {}
            return fail(p, "exec: cannot configure parent-exit cleanup");
        }
        char go = 'G';
        ssize_t w;
        /* MSG_NOSIGNAL prevents SIGPIPE if the child died before this write. */
        do { w = send(go_sock[1], &go, 1, MSG_NOSIGNAL); } while (w < 0 && errno == EINTR);
        close(go_sock[1]);
        int child_err = 0;
        int got_err = read_exec_err(err_pipe[0], &child_err);
        close(err_pipe[0]);
        if (w != 1 || got_err != 0) {
            int st;
            while (waitpid(child, &st, 0) < 0 && errno == EINTR) {}
            return fail(p, "exec: executable could not be started");
        }
        *handle = child; *pid = child;
        return 0;
    }
#else
    if (opts->kill_on_parent_exit) {
        for (int i = 0; i < 3; i++) if (owned[i] && fds[i] >= 0) close(fds[i]);
        free(resolved);
        return fail(p, "exec: KillOnParentExit is unsupported on this platform");
    }
#endif

    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions)) {
        for (int i = 0; i < 3; i++) if (owned[i] && fds[i] >= 0) close(fds[i]);
        free(resolved);
        return fail(p, "exec: cannot initialize spawn actions");
    }
    posix_spawnattr_t attr;
    int has_attr = 0;
    int failed = 0;
    if (opts->new_process_group) {
        if (posix_spawnattr_init(&attr) != 0) failed = 1;
        else {
            has_attr = 1;
            if (posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP) != 0 || posix_spawnattr_setpgroup(&attr, 0) != 0) failed = 1;
        }
    }
    if (!failed && fds[0] >= 0) failed = posix_spawn_file_actions_adddup2(&actions, fds[0], 0);
    if (!failed && fds[1] >= 0) failed = posix_spawn_file_actions_adddup2(&actions, fds[1], 1);
    if (!failed && fds[2] >= 0) failed = posix_spawn_file_actions_adddup2(&actions, fds[2], 2);
    /* Close borrowed caller descriptors in the child after dup2 so non-CLOEXEC
     * caller handles do not remain open at extra fd numbers. */
    for (int i = 0; i < 3 && !failed; i++) {
        int seen = 0;
        for (int j = 0; j < i; j++) if (fds[j] == fds[i]) seen = 1;
        if (fds[i] >= 3 && !owned[i] && !seen) failed = posix_spawn_file_actions_addclose(&actions, fds[i]);
    }
    if (!failed && p->directory && *p->directory) failed = add_directory(&actions, p->directory);
    if (!failed) failed = posix_spawn(&child, exec_path, &actions, has_attr ? &attr : NULL, (char *const *)p->argv, env);
    if (has_attr) posix_spawnattr_destroy(&attr);
    posix_spawn_file_actions_destroy(&actions);
    for (int i = 0; i < 3; i++) if (owned[i] && fds[i] >= 0) close(fds[i]);
    free(resolved);
    if (failed) return fail(p, "exec: executable could not be started");
    *handle = child; *pid = child;
    return 0;
}

static int pty_set_winsize(int fd, int64_t rows, int64_t cols) {
    if (rows <= 0 || rows > 65535 || cols <= 0 || cols > 65535) return -1;
    struct winsize ws = {0};
    ws.ws_row = (unsigned short)rows;
    ws.ws_col = (unsigned short)cols;
    return ioctl(fd, TIOCSWINSZ, &ws) == 0 ? 0 : -1;
}

int32_t ocean_pty_open(int64_t rows, int64_t cols, int64_t *master_fd, int64_t *slave_fd) {
    *master_fd = -1; *slave_fd = -1;
    if (rows <= 0 || rows > 65535 || cols <= 0 || cols > 65535) return -1;
#ifdef __linux__
    int master = posix_openpt(O_RDWR | O_NOCTTY | O_CLOEXEC);
#else
    int master = posix_openpt(O_RDWR | O_NOCTTY);
#endif
    if (master < 0) return -1;
#ifndef __linux__
    if (fcntl(master, F_SETFD, FD_CLOEXEC) != 0) { close(master); return -1; }
#endif
    int moved_master = move_fd_above_std(master);
    if (moved_master < 0) { close(master); return -1; }
    master = moved_master;
    if (grantpt(master) != 0 || unlockpt(master) != 0) {
        close(master); return -1;
    }
    char name[256];
#ifdef __APPLE__
    if (ioctl(master, TIOCPTYGNAME, name) != 0) { close(master); return -1; }
#else
    if (ptsname_r(master, name, sizeof(name)) != 0) { close(master); return -1; }
#endif
    int slave = open(name, O_RDWR | O_NOCTTY | O_CLOEXEC);
    if (slave < 0) { close(master); return -1; }
    int moved_slave = move_fd_above_std(slave);
    if (moved_slave < 0) { close(slave); close(master); return -1; }
    slave = moved_slave;
    if (pty_set_winsize(master, rows, cols) != 0) { close(slave); close(master); return -1; }
    *master_fd = master;
    *slave_fd = slave;
    return 0;
}

int32_t ocean_pty_start(OceanProcess *p, int64_t rows, int64_t cols, int64_t clear_env,
                        int64_t *read_handle, int64_t *write_handle, int64_t *pty_handle,
                        int64_t *proc_handle, int64_t *pid) {
    p->exit_code = -1; p->output = NULL; p->output_size = 0; p->error = NULL;
    *read_handle = -1; *write_handle = -1; *pty_handle = 0; *proc_handle = 0; *pid = -1;
    if (rows <= 0 || rows > 65535 || cols <= 0 || cols > 65535) return fail(p, "pty: invalid window size");

    char *resolved = NULL;
    const char *exec_path = resolve_posix_exec(p, &resolved);
    if (!exec_path) return 1;

    int64_t mfd = -1, sfd = -1;
    if (ocean_pty_open(rows, cols, &mfd, &sfd) != 0) {
        free(resolved);
        return fail(p, "pty: cannot open pseudo-terminal");
    }
    int master = (int)mfd, slave = (int)sfd;
    int errpipe[2];
    if (pipe_cloexec(errpipe) != 0) {
        close(slave); close(master); free(resolved);
        return fail(p, "pty: cannot create status pipe");
    }
    char **env = select_env(p, clear_env);
    pid_t child = fork();
    if (child < 0) {
        close(errpipe[0]); close(errpipe[1]); close(slave); close(master); free(resolved);
        return fail(p, "pty: executable could not be started");
    }
    if (child == 0) {
        close(errpipe[0]);
        close(master);
        if (setsid() < 0) { write_all_err(errpipe[1], errno); _exit(127); }
        (void)ioctl(slave, TIOCSCTTY, 0);
        if (dup2(slave, 0) < 0 || dup2(slave, 1) < 0 || dup2(slave, 2) < 0) { write_all_err(errpipe[1], errno); _exit(127); }
        if (slave > 2) close(slave);
        if (p->directory && *p->directory && chdir(p->directory) != 0) { write_all_err(errpipe[1], errno); _exit(127); }
        execve(exec_path, (char *const *)p->argv, env);
        write_all_err(errpipe[1], errno);
        _exit(127);
    }
    close(errpipe[1]);
    close(slave);
    free(resolved);
    int child_err = 0;
    int got_err = read_exec_err(errpipe[0], &child_err);
    close(errpipe[0]);
    if (got_err != 0) {
        close(master);
        int st;
        while (waitpid(child, &st, 0) < 0 && errno == EINTR) {}
        return fail(p, "pty: executable could not be started");
    }
    *read_handle = master;
    *write_handle = master;
    *pty_handle = 0;
    *proc_handle = child;
    *pid = child;
    return 0;
}

int32_t ocean_pty_resize(int64_t fd_or_pty, int64_t rows, int64_t cols) {
    if (fd_or_pty < 0 || fd_or_pty > INT32_MAX) return -1;
    return pty_set_winsize((int)fd_or_pty, rows, cols);
}
void ocean_pty_close(int64_t pty_handle) { (void)pty_handle; }
int32_t ocean_process_run(OceanProcess *p) { return ocean_process_run_input(p, NULL, 0, 0); }
#endif
