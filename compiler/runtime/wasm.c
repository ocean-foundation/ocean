/* Ocean runtime support for wasm32-unknown-unknown: the small, freestanding
 * subset of the C library that core.c uses. It is used both as the header of
 * the generated <stdlib.h>, <stdio.h>, ... shims (declarations only) and, with
 * OCEAN_WASM_IMPL defined, as their implementation.
 *
 * Linear memory grows on demand through memory.grow. The host may provide
 * env.ocean_write(fd, pointer, length) to receive panic reports; nothing is
 * imported unless such output is reachable. Without native unwinding there is
 * no setjmp/longjmp: recovering from a panic traps. */
#ifndef OCEAN_WASM_LIBC
#define OCEAN_WASM_LIBC
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>

typedef long ssize_t;
typedef struct OcWasmFile { int fd; } FILE;
extern FILE *stdout, *stderr;
#define EOF (-1)

void *malloc(size_t n);
int posix_memalign(void **memptr, size_t alignment, size_t size);
void *calloc(size_t count, size_t size);
void *realloc(void *p, size_t n);
void free(void *p);
void *memcpy(void *dst, const void *src, size_t n);
void *memmove(void *dst, const void *src, size_t n);
void *memset(void *dst, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
char *strchr(const char *s, int c);
int vsnprintf(char *out, size_t size, const char *format, va_list args);
int snprintf(char *out, size_t size, const char *format, ...);
int fprintf(FILE *f, const char *format, ...);
int fputs(const char *s, FILE *f);
int fflush(FILE *f);
ssize_t write(int fd, const void *data, size_t n);
_Noreturn void exit(int status);
_Noreturn void _Exit(int status);
_Noreturn void abort(void);
int atexit(void (*fn)(void));
char *getenv(const char *name);

typedef long jmp_buf[8];
int _setjmp(jmp_buf env);
_Noreturn void _longjmp(jmp_buf env, int value);
#define setjmp _setjmp
#define longjmp _longjmp
#endif

#ifdef OCEAN_WASM_IMPL
FILE ocean_wasm_stdout = {1}, ocean_wasm_stderr = {2};
FILE *stdout = &ocean_wasm_stdout, *stderr = &ocean_wasm_stderr;

/* ---- memory ---- */
void *memcpy(void *dst, const void *src, size_t n) {
    unsigned char *d = dst; const unsigned char *s = src;
    while (n--) *d++ = *s++;
    return dst;
}
void *memmove(void *dst, const void *src, size_t n) {
    unsigned char *d = dst; const unsigned char *s = src;
    if (d < s) while (n--) *d++ = *s++;
    else { d += n; s += n; while (n--) *--d = *--s; }
    return dst;
}
void *memset(void *dst, int c, size_t n) {
    unsigned char *d = dst;
    while (n--) *d++ = (unsigned char)c;
    return dst;
}
int memcmp(const void *a, const void *b, size_t n) {
    const unsigned char *x = a, *y = b;
    for (; n; n--, x++, y++) if (*x != *y) return *x < *y ? -1 : 1;
    return 0;
}
size_t strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
int strcmp(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return (unsigned char)*a - (unsigned char)*b;
}
int strncmp(const char *a, const char *b, size_t n) {
    for (; n; n--, a++, b++) { if (*a != *b || !*a) return (unsigned char)*a - (unsigned char)*b; }
    return 0;
}
char *strchr(const char *s, int c) {
    for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return NULL; }
}

/* Address-ordered, coalescing 16-byte aligned free-list allocator over linear memory. */
typedef struct OcBlock { size_t size; struct OcBlock *next; } OcBlock;
#define OC_HEADER 16
#define OC_ALIGN 16
extern unsigned char __heap_base;
static uintptr_t heap_next;
/* The exclusive end can reach 4 GiB even though the cursor must fit uintptr_t. */
static uint64_t heap_end;
static OcBlock *free_blocks;

static size_t align_alloc_size(size_t n) {
    if (n > SIZE_MAX - (OC_ALIGN - 1) - OC_HEADER) return 0;
    size_t aligned = (n + (OC_ALIGN - 1)) & ~(size_t)(OC_ALIGN - 1);
    return aligned ? aligned : OC_ALIGN;
}
static int init_heap(void) {
    if (heap_next) return 1;
    uintptr_t base = (uintptr_t)&__heap_base;
    if (base > UINTPTR_MAX - (OC_ALIGN - 1)) return 0;
    heap_next = (base + (OC_ALIGN - 1)) & ~(uintptr_t)(OC_ALIGN - 1);
    if (!heap_next) heap_next = OC_ALIGN;
    heap_end = (uint64_t)__builtin_wasm_memory_size(0) * 65536u;
    return 1;
}
static int grow_heap_to(uint64_t target) {
    if (target > (uint64_t)UINTPTR_MAX) return 0;
    if (target <= heap_end) return 1;
    uint64_t shortfall = target - heap_end;
    uint64_t pages64 = (shortfall + 65535u) / 65536u;
    if (pages64 > (uint64_t)SIZE_MAX) return 0;
    size_t pages = (size_t)pages64;
    if (__builtin_wasm_memory_grow(0, pages) == (size_t)-1) return 0;
    heap_end += pages64 * 65536u;
    return 1;
}
static void insert_free_block(OcBlock *b) {
    OcBlock **prev_link = &free_blocks;
    OcBlock *prev = NULL;
    OcBlock *cur = free_blocks;
    while (cur && (uintptr_t)cur < (uintptr_t)b) {
        prev_link = prev ? &prev->next : &free_blocks;
        prev = cur;
        cur = cur->next;
    }
    if (cur == b) return;

    if (cur && (unsigned char *)b + OC_HEADER + b->size == (unsigned char *)cur) {
        b->size += OC_HEADER + cur->size;
        b->next = cur->next;
    } else {
        b->next = cur;
    }

    OcBlock **merged_link;
    OcBlock *merged;
    if (prev && (unsigned char *)prev + OC_HEADER + prev->size == (unsigned char *)b) {
        prev->size += OC_HEADER + b->size;
        prev->next = b->next;
        merged = prev;
        merged_link = prev_link;
    } else {
        merged = b;
        merged_link = prev ? &prev->next : &free_blocks;
        *merged_link = b;
    }

    if (heap_next && (unsigned char *)merged + OC_HEADER + merged->size == (unsigned char *)heap_next) {
        *merged_link = merged->next;
        heap_next = (uintptr_t)merged;
    }
}
static void *carve(size_t n) {
    if (!init_heap()) return NULL;
    if (n > SIZE_MAX - OC_HEADER) return NULL;
    size_t need = OC_HEADER + n;
    uint64_t next64 = (uint64_t)heap_next + (uint64_t)need;
    if (!grow_heap_to(next64)) return NULL;
    OcBlock *b = (OcBlock *)heap_next;
    b->size = n;
    b->next = NULL;
    heap_next = (uintptr_t)next64;
    return (unsigned char *)b + OC_HEADER;
}
void *malloc(size_t n) {
    size_t req = align_alloc_size(n);
    if (!req) return NULL;
    for (OcBlock **link = &free_blocks; *link; link = &(*link)->next) {
        OcBlock *b = *link;
        if (b->size >= req) {
            if (b->size - req >= OC_HEADER + OC_ALIGN) {
                OcBlock *rem = (OcBlock *)((unsigned char *)b + OC_HEADER + req);
                rem->size = b->size - req - OC_HEADER;
                rem->next = b->next;
                *link = rem;
                b->size = req;
            } else {
                *link = b->next;
            }
            b->next = NULL;
            return (unsigned char *)b + OC_HEADER;
        }
    }
    return carve(req);
}
int posix_memalign(void **memptr, size_t alignment, size_t size) {
    if (!memptr || alignment < sizeof(void *) || (alignment & (alignment - 1)) != 0) return 22;
    if (alignment <= OC_ALIGN) {
        void *p = malloc(size);
        if (!p) return 12;
        *memptr = p;
        return 0;
    }
    size_t req = align_alloc_size(size);
    if (!req || !init_heap()) return 12;
    for (OcBlock **link = &free_blocks; *link; link = &(*link)->next) {
        OcBlock *b = *link;
        uint64_t b_start = (uint64_t)(uintptr_t)b;
        uint64_t b_data = b_start + OC_HEADER;
        uint64_t b_end = b_data + (uint64_t)b->size;
        uint64_t aligned = (b_data + (uint64_t)alignment - 1u) & ~((uint64_t)alignment - 1u);
        if (aligned < b_data) continue;
        uint64_t pad = (aligned - OC_HEADER) - b_start;
        if (pad > 0 && pad < OC_HEADER + OC_ALIGN) {
            if (aligned > UINT64_MAX - (uint64_t)alignment) continue;
            aligned += (uint64_t)alignment;
            pad = (aligned - OC_HEADER) - b_start;
        }
        if (aligned > b_end || b_end - aligned < (uint64_t)req) continue;
        uint64_t suffix = b_end - (aligned + (uint64_t)req);
        OcBlock *alloc = (OcBlock *)(uintptr_t)(aligned - OC_HEADER);
        if (pad == 0) {
            if (suffix >= OC_HEADER + OC_ALIGN) {
                OcBlock *rem = (OcBlock *)(uintptr_t)(aligned + (uint64_t)req);
                rem->size = (size_t)suffix - OC_HEADER;
                rem->next = b->next;
                *link = rem;
                alloc->size = req;
            } else {
                *link = b->next;
            }
        } else {
            if (suffix >= OC_HEADER + OC_ALIGN) {
                OcBlock *rem = (OcBlock *)(uintptr_t)(aligned + (uint64_t)req);
                rem->size = (size_t)suffix - OC_HEADER;
                rem->next = b->next;
                b->next = rem;
                alloc->size = req;
            } else {
                alloc->size = (size_t)(b_end - aligned);
            }
            b->size = (size_t)pad - OC_HEADER;
        }
        alloc->next = NULL;
        *memptr = (void *)(uintptr_t)aligned;
        return 0;
    }
    uint64_t base = (uint64_t)heap_next + OC_HEADER;
    uint64_t aligned = (base + (uint64_t)alignment - 1u) & ~((uint64_t)alignment - 1u);
    if (aligned - (uint64_t)heap_next < OC_HEADER) aligned += (uint64_t)alignment;
    uint64_t pad = (aligned - OC_HEADER) - (uint64_t)heap_next;
    if (pad > 0 && pad < OC_HEADER + OC_ALIGN) {
        aligned += (uint64_t)alignment;
        pad = (aligned - OC_HEADER) - (uint64_t)heap_next;
    }
    uint64_t next64 = aligned + (uint64_t)req;
    if (!grow_heap_to(next64)) return 12;
    if (pad >= OC_HEADER + OC_ALIGN) {
        OcBlock *gap = (OcBlock *)heap_next;
        gap->size = (size_t)pad - OC_HEADER;
        gap->next = NULL;
        insert_free_block(gap);
    }
    OcBlock *b = (OcBlock *)(uintptr_t)(aligned - OC_HEADER);
    b->size = req;
    b->next = NULL;
    heap_next = (uintptr_t)next64;
    *memptr = (void *)(uintptr_t)aligned;
    return 0;
}
void free(void *p) {
    if (!p) return;
    OcBlock *b = (OcBlock *)((unsigned char *)p - OC_HEADER);
    insert_free_block(b);
}
void *calloc(size_t count, size_t size) {
    if (size && count > SIZE_MAX / size) return NULL;
    size_t n = count * size;
    void *p = malloc(n);
    if (p) memset(p, 0, n);
    return p;
}
void *realloc(void *p, size_t n) {
    if (!p) return malloc(n);
    size_t req = align_alloc_size(n);
    if (!req) return NULL;
    OcBlock *b = (OcBlock *)((unsigned char *)p - OC_HEADER);
    if (b->size >= req) {
        if (b->size - req >= OC_HEADER + OC_ALIGN) {
            if ((unsigned char *)b + OC_HEADER + b->size == (unsigned char *)heap_next) {
                heap_next = (uintptr_t)((unsigned char *)b + OC_HEADER + req);
                b->size = req;
            } else {
                OcBlock *rem = (OcBlock *)((unsigned char *)b + OC_HEADER + req);
                rem->size = b->size - req - OC_HEADER;
                b->size = req;
                insert_free_block(rem);
            }
        }
        return p;
    }
    if ((unsigned char *)b + OC_HEADER + b->size == (unsigned char *)heap_next) {
        size_t extra = req - b->size;
        uint64_t next64 = (uint64_t)heap_next + (uint64_t)extra;
        if (grow_heap_to(next64)) {
            heap_next = (uintptr_t)next64;
            b->size = req;
            return p;
        }
    }
    unsigned char *next_addr = (unsigned char *)b + OC_HEADER + b->size;
    for (OcBlock **link = &free_blocks; *link; link = &(*link)->next) {
        OcBlock *cur = *link;
        if ((unsigned char *)cur == next_addr) {
            size_t combined = b->size + OC_HEADER + cur->size;
            if (combined >= req) {
                *link = cur->next;
                if (combined - req >= OC_HEADER + OC_ALIGN) {
                    OcBlock *rem = (OcBlock *)((unsigned char *)b + OC_HEADER + req);
                    rem->size = combined - req - OC_HEADER;
                    rem->next = *link;
                    *link = rem;
                    b->size = req;
                } else {
                    b->size = combined;
                }
                return p;
            }
            break;
        }
        if ((uintptr_t)cur > (uintptr_t)next_addr) break;
    }
    void *q = malloc(n);
    if (q) {
        memcpy(q, p, b->size < n ? b->size : n);
        free(p);
    }
    return q;
}

/* ---- output ---- */
__attribute__((import_module("env"), import_name("ocean_write")))
extern int ocean_host_write(int fd, const void *data, int n);
ssize_t write(int fd, const void *data, size_t n) {
    size_t done = 0;
    while (done < n) {
        size_t rem = n - done;
        int chunk = rem > 0x7fffffffu ? 0x7fffffff : (int)rem;
        int w = ocean_host_write(fd, (const unsigned char *)data + done, chunk);
        if (w <= 0) return done ? (ssize_t)done : w;
        done += (size_t)w;
        if (w < chunk) break;
    }
    return (ssize_t)done;
}

enum {
    FL_LEFT  = 1 << 0,
    FL_PLUS  = 1 << 1,
    FL_SPACE = 1 << 2,
    FL_ALT   = 1 << 3,
    FL_ZERO  = 1 << 4
};
static void put_char(char *out, size_t size, size_t *len, char c) {
    if (size && *len < size - 1) out[*len] = c;
    if (*len <= (size_t)INT32_MAX) (*len)++;
}
static void put_repeat(char *out, size_t size, size_t *len, char c, int count) {
    if (count <= 0) return;
    size_t available = size && *len < size - 1 ? size - 1 - *len : 0;
    size_t written = available < (size_t)count ? available : (size_t)count;
    if (written) memset(out + *len, c, written);
    size_t max = (size_t)INT32_MAX + 1;
    *len = (size_t)count > max - *len ? max : *len + (size_t)count;
}
static void put_str(char *out, size_t size, size_t *len, const char *s, int n) {
    for (int i = 0; i < n; i++) put_char(out, size, len, s[i]);
}
static int emit_padded_num(char *out, size_t size, size_t *len,
                            char sign, const char *alt, int alt_len,
                            int prec_zeros, const char *body, int body_len,
                            int width, int flags, int zero_pad) {
    int prefix_len = (sign ? 1 : 0) + alt_len;
    int64_t total = (int64_t)prefix_len + prec_zeros + body_len;
    if (total > INT32_MAX) return -1;
    int total_len = (int)total;
    int pad = width > total_len ? width - total_len : 0;
    if (!(flags & FL_LEFT) && !zero_pad) put_repeat(out, size, len, ' ', pad);
    if (sign) put_char(out, size, len, sign);
    if (alt_len) put_str(out, size, len, alt, alt_len);
    if (!(flags & FL_LEFT) && zero_pad) put_repeat(out, size, len, '0', pad);
    put_repeat(out, size, len, '0', prec_zeros);
    put_str(out, size, len, body, body_len);
    if (flags & FL_LEFT) put_repeat(out, size, len, ' ', pad);
    return 0;
}
static int extract_double_digits(uint64_t m, int shift, char *sig, int *out_exp10) {
    while (shift < 0 && !(m & 1)) { m >>= 1; shift++; }
    int nsig = 0;
    if (shift >= 0) {
        uint32_t limbs[36];
        limbs[0] = (uint32_t)(m % 1000000000ULL);
        limbs[1] = (uint32_t)(m / 1000000000ULL);
        int nlimbs = limbs[1] ? 2 : 1;
        int rem_shift = shift;
        while (rem_shift > 0) {
            int step = rem_shift > 29 ? 29 : rem_shift;
            uint64_t carry = 0;
            for (int i = 0; i < nlimbs; i++) {
                uint64_t v = ((uint64_t)limbs[i] << step) + carry;
                limbs[i] = (uint32_t)(v % 1000000000ULL);
                carry = v / 1000000000ULL;
            }
            while (carry) {
                limbs[nlimbs++] = (uint32_t)(carry % 1000000000ULL);
                carry /= 1000000000ULL;
            }
            rem_shift -= step;
        }
        uint32_t top = limbs[nlimbs - 1];
        char tmp[12]; int tk = 0;
        do { tmp[tk++] = (char)('0' + (top % 10)); top /= 10; } while (top);
        while (tk) sig[nsig++] = tmp[--tk];
        for (int i = nlimbs - 2; i >= 0; i--) {
            uint32_t v = limbs[i];
            for (int d = 8; d >= 0; d--) { tmp[d] = (char)('0' + (v % 10)); v /= 10; }
            for (int d = 0; d < 9; d++) sig[nsig++] = tmp[d];
        }
        *out_exp10 = nsig - 1;
    } else {
        int k = -shift;
        uint64_t ip = k < 53 ? (m >> k) : 0;
        uint64_t rem64 = k < 53 ? (m & ((1ULL << k) - 1)) : m;
        int started = 0;
        int exp10 = 0;
        if (ip > 0) {
            char tmp[24]; int tk = 0;
            while (ip) { tmp[tk++] = (char)('0' + (ip % 10)); ip /= 10; }
            while (tk) sig[nsig++] = tmp[--tk];
            started = 1;
            exp10 = nsig - 1;
        }
        uint32_t rem[36];
        memset(rem, 0, sizeof rem);
        rem[0] = (uint32_t)rem64;
        rem[1] = (uint32_t)(rem64 >> 32);
        int top_word = k / 32;
        int top_bit = k % 32;
        int nwords = top_bit ? top_word + 1 : top_word;
        while (nsig < 780) {
            int nz = 0;
            for (int i = 0; i < nwords; i++) if (rem[i]) { nz = 1; break; }
            if (!nz) break;
            uint64_t carry = 0;
            for (int i = 0; i < top_word; i++) {
                uint64_t acc = (uint64_t)rem[i] * 1000000000ULL + carry;
                rem[i] = (uint32_t)acc;
                carry = acc >> 32;
            }
            uint32_t chunk;
            if (top_bit == 0) {
                chunk = (uint32_t)carry;
            } else {
                uint64_t acc = (uint64_t)rem[top_word] * 1000000000ULL + carry;
                chunk = (uint32_t)(acc >> top_bit);
                rem[top_word] = (uint32_t)(acc & ((1ULL << top_bit) - 1));
            }
            uint32_t div = 100000000u;
            for (int d = 0; d < 9; d++) {
                uint32_t digit = chunk / div;
                chunk %= div;
                div /= 10u;
                if (!started) {
                    exp10--;
                    if (digit != 0) {
                        started = 1;
                        sig[nsig++] = (char)('0' + digit);
                    }
                } else if (nsig < 780) {
                    sig[nsig++] = (char)('0' + digit);
                }
            }
        }
        *out_exp10 = exp10;
    }
    while (nsig > 0 && sig[nsig - 1] == '0') nsig--;
    return nsig;
}
static int round_digits(char *sig, int nsig, int *exp10, int keep) {
    if (nsig == 0 || keep < 0) return 0;
    if (keep >= nsig) return nsig;
    char rd = sig[keep];
    int sticky = 0;
    for (int i = keep + 1; i < nsig; i++) {
        if (sig[i] != '0') { sticky = 1; break; }
    }
    int odd = keep > 0 ? ((sig[keep - 1] - '0') & 1) : 0;
    int up = (rd > '5') || (rd == '5' && (sticky || odd));
    nsig = keep;
    if (up) {
        int i = keep - 1;
        while (i >= 0 && sig[i] == '9') {
            sig[i] = '0';
            i--;
        }
        if (i < 0) {
            sig[0] = '1';
            nsig = 1;
            (*exp10)++;
        } else {
            sig[i]++;
        }
    }
    while (nsig > 0 && sig[nsig - 1] == '0') nsig--;
    return nsig;
}
static int format_float(char *out, size_t size, size_t *len,
                         double val, char spec, int width, int precision, int flags) {
    uint64_t bits;
    memcpy(&bits, &val, 8);
    int neg = (int)(bits >> 63);
    int exp = (int)((bits >> 52) & 0x7ff);
    uint64_t frac = bits & ((1ULL << 52) - 1);
    int upper = (spec == 'F' || spec == 'E' || spec == 'G');
    char sign = neg ? '-' : ((flags & FL_PLUS) ? '+' : ((flags & FL_SPACE) ? ' ' : 0));

    if (exp == 0x7ff) {
        const char *word = frac ? (upper ? "NAN" : "nan") : (upper ? "INF" : "inf");
        return emit_padded_num(out, size, len, sign, "", 0, 0, word, 3, width, flags, 0);
    }

    int prec = precision < 0 ? 6 : precision;
    char sig[800];
    int nsig = 0;
    int exp10 = 0;
    if (exp != 0 || frac != 0) {
        uint64_t m = exp == 0 ? frac : (frac | (1ULL << 52));
        int shift = exp == 0 ? -1074 : (exp - 1075);
        nsig = extract_double_digits(m, shift, sig, &exp10);
    }

    int use_exp = 0;
    int64_t frac_digits = prec;
    if (spec == 'g' || spec == 'G') {
        int p = prec == 0 ? 1 : prec;
        if (nsig > 0) nsig = round_digits(sig, nsig, &exp10, p);
        int eff_exp = nsig > 0 ? exp10 : 0;
        if (eff_exp < -4 || eff_exp >= p) {
            use_exp = 1;
            frac_digits = (flags & FL_ALT) ? (p - 1) : (nsig > 1 ? nsig - 1 : 0);
        } else {
            use_exp = 0;
            if (flags & FL_ALT) {
                frac_digits = (int64_t)p - 1 - eff_exp;
            } else if (nsig == 0) {
                frac_digits = 0;
            } else if (eff_exp >= 0) {
                frac_digits = nsig > eff_exp + 1 ? nsig - (eff_exp + 1) : 0;
            } else {
                frac_digits = (-eff_exp - 1) + nsig;
            }
        }
    } else if (spec == 'e' || spec == 'E') {
        use_exp = 1;
        if (nsig > 0 && prec < nsig) nsig = round_digits(sig, nsig, &exp10, prec + 1);
    } else {
        use_exp = 0;
        if (nsig > 0) {
            int keep = (exp10 >= 0 && prec > INT32_MAX - (exp10 + 1)) ? INT32_MAX : (exp10 + 1 + prec);
            nsig = round_digits(sig, nsig, &exp10, keep);
        }
    }

    if (frac_digits > INT32_MAX) return -1;
    int frac_prec = (int)frac_digits;
    int eff_exp = nsig > 0 ? exp10 : 0;
    int zero_pad = (flags & FL_ZERO) && !(flags & FL_LEFT);
    int dot = (frac_prec > 0 || (flags & FL_ALT)) ? 1 : 0;

    if (use_exp) {
        int ae = eff_exp < 0 ? -eff_exp : eff_exp;
        char edigits[12]; int ek = 0;
        do { edigits[ek++] = (char)('0' + (ae % 10)); ae /= 10; } while (ae);
        if (ek < 2) edigits[ek++] = '0';
        int64_t total = 1 + dot + frac_digits + 2 + ek + (sign != 0);
        if (total > INT32_MAX) return -1;
        int total_len = (int)total;
        int pad = width > total_len ? width - total_len : 0;
        if (!(flags & FL_LEFT) && !zero_pad) put_repeat(out, size, len, ' ', pad);
        if (sign) put_char(out, size, len, sign);
        if (!(flags & FL_LEFT) && zero_pad) put_repeat(out, size, len, '0', pad);
        put_char(out, size, len, nsig > 0 ? sig[0] : '0');
        if (dot) put_char(out, size, len, '.');
        int frac_take = nsig > 1 ? (nsig - 1 < frac_prec ? nsig - 1 : frac_prec) : 0;
        put_str(out, size, len, sig + 1, frac_take);
        put_repeat(out, size, len, '0', frac_prec - frac_take);
        put_char(out, size, len, upper ? 'E' : 'e');
        put_char(out, size, len, eff_exp >= 0 ? '+' : '-');
        while (ek) put_char(out, size, len, edigits[--ek]);
        if (flags & FL_LEFT) put_repeat(out, size, len, ' ', pad);
    } else {
        int int_len = (nsig > 0 && eff_exp >= 0) ? (eff_exp + 1) : 1;
        int64_t total = int_len + dot + frac_digits + (sign != 0);
        if (total > INT32_MAX) return -1;
        int total_len = (int)total;
        int pad = width > total_len ? width - total_len : 0;
        if (!(flags & FL_LEFT) && !zero_pad) put_repeat(out, size, len, ' ', pad);
        if (sign) put_char(out, size, len, sign);
        if (!(flags & FL_LEFT) && zero_pad) put_repeat(out, size, len, '0', pad);
        if (nsig == 0) {
            put_char(out, size, len, '0');
            if (dot) put_char(out, size, len, '.');
            put_repeat(out, size, len, '0', frac_prec);
        } else if (eff_exp >= 0) {
            int int_take = eff_exp + 1 < nsig ? eff_exp + 1 : nsig;
            put_str(out, size, len, sig, int_take);
            put_repeat(out, size, len, '0', eff_exp + 1 - int_take);
            if (dot) put_char(out, size, len, '.');
            int avail = nsig > eff_exp + 1 ? nsig - (eff_exp + 1) : 0;
            int take = avail < frac_prec ? avail : frac_prec;
            put_str(out, size, len, sig + eff_exp + 1, take);
            put_repeat(out, size, len, '0', frac_prec - take);
        } else {
            put_char(out, size, len, '0');
            if (dot) put_char(out, size, len, '.');
            int lead_zeros = -eff_exp - 1;
            if (lead_zeros > frac_prec) lead_zeros = frac_prec;
            put_repeat(out, size, len, '0', lead_zeros);
            int rem_prec = frac_prec - lead_zeros;
            int take = nsig < rem_prec ? nsig : rem_prec;
            put_str(out, size, len, sig, take);
            put_repeat(out, size, len, '0', rem_prec - take);
        }
        if (flags & FL_LEFT) put_repeat(out, size, len, ' ', pad);
    }
    return 0;
}
int vsnprintf(char *out, size_t size, const char *f, va_list args) {
    size_t len = 0;
    for (; *f && len <= (size_t)INT32_MAX; f++) {
        if (*f != '%') { put_char(out, size, &len, *f); continue; }
        f++;
        int flags = 0;
        for (;; f++) {
            if (*f == '-') flags |= FL_LEFT;
            else if (*f == '+') flags |= FL_PLUS;
            else if (*f == ' ') flags |= FL_SPACE;
            else if (*f == '#') flags |= FL_ALT;
            else if (*f == '0') flags |= FL_ZERO;
            else break;
        }
        int width = 0;
        if (*f == '*') {
            int w = va_arg(args, int);
            if (w < 0) {
                flags |= FL_LEFT;
                if (w == INT32_MIN) goto overflow;
                width = -w;
            } else {
                width = w;
            }
            f++;
        } else {
            while (*f >= '0' && *f <= '9') {
                int digit = *f++ - '0';
                if (width > (INT32_MAX - digit) / 10) goto overflow;
                width = width * 10 + digit;
            }
        }
        int precision = -1, precision_overflow = 0;
        if (*f == '.') {
            f++;
            if (*f == '*') {
                int p = va_arg(args, int);
                precision = p < 0 ? -1 : p;
                f++;
            } else {
                precision = 0;
                while (*f >= '0' && *f <= '9') {
                    int digit = *f++ - '0';
                    if (precision > (INT32_MAX - digit) / 10) {
                        precision_overflow = 1;
                        precision = INT32_MAX;
                    } else {
                        precision = precision * 10 + digit;
                    }
                }
            }
        }
        enum { DEFAULT, CHAR, SHORT, LONG, LONG_LONG, INTMAX, SIZE, PTRDIFF } length = DEFAULT;
        if (*f == 'h') { length = SHORT; f++; if (*f == 'h') { length = CHAR; f++; } }
        else if (*f == 'l') { length = LONG; f++; if (*f == 'l') { length = LONG_LONG; f++; } }
        else if (*f == 'j') { length = INTMAX; f++; }
        else if (*f == 'z') { length = SIZE; f++; }
        else if (*f == 't') { length = PTRDIFF; f++; }
        if (!*f) break;
        char spec = *f;
        if (spec == '%') { put_char(out, size, &len, '%'); continue; }
        if (spec == 's') {
            const char *s = va_arg(args, const char *);
            if (!s) s = "(null)";
            size_t scanned = 0;
            size_t limit = precision < 0 ? (size_t)INT32_MAX + 1 : (size_t)precision;
            while (scanned < limit && s[scanned]) scanned++;
            if (scanned > (size_t)INT32_MAX) goto overflow;
            int slen = (int)scanned;
            int pad = width > slen ? width - slen : 0;
            if (!(flags & FL_LEFT)) put_repeat(out, size, &len, ' ', pad);
            put_str(out, size, &len, s, slen);
            if (flags & FL_LEFT) put_repeat(out, size, &len, ' ', pad);
            continue;
        }
        if (spec == 'c') {
            char ch = (char)va_arg(args, int);
            int pad = width > 1 ? width - 1 : 0;
            if (!(flags & FL_LEFT)) put_repeat(out, size, &len, ' ', pad);
            put_char(out, size, &len, ch);
            if (flags & FL_LEFT) put_repeat(out, size, &len, ' ', pad);
            continue;
        }
        if (spec == 'f' || spec == 'F' || spec == 'e' || spec == 'E' || spec == 'g' || spec == 'G') {
            double val = va_arg(args, double);
            if (format_float(out, size, &len, val, spec, width, precision, flags) < 0) goto overflow;
            continue;
        }
        if (spec == 'd' || spec == 'i' || spec == 'u' || spec == 'x' || spec == 'X' || spec == 'o' || spec == 'p') {
            if (precision_overflow) goto overflow;
            unsigned long long v;
            char sign = 0;
            int nonzero = 0;
            if (spec == 'p') {
                v = (uintptr_t)va_arg(args, void *);
                nonzero = v != 0;
            } else if (spec == 'd' || spec == 'i') {
                long long s;
                switch (length) {
                case CHAR: s = (signed char)va_arg(args, int); break;
                case SHORT: s = (short)va_arg(args, int); break;
                case LONG: s = va_arg(args, long); break;
                case LONG_LONG: s = va_arg(args, long long); break;
                case INTMAX: s = va_arg(args, intmax_t); break;
                case SIZE: s = va_arg(args, ssize_t); break;
                case PTRDIFF: s = va_arg(args, ptrdiff_t); break;
                default: s = va_arg(args, int); break;
                }
                if (s < 0) { sign = '-'; v = 0ull - (unsigned long long)s; }
                else {
                    v = (unsigned long long)s;
                    if (flags & FL_PLUS) sign = '+';
                    else if (flags & FL_SPACE) sign = ' ';
                }
                nonzero = v != 0;
            } else {
                switch (length) {
                case CHAR: v = (unsigned char)va_arg(args, int); break;
                case SHORT: v = (unsigned short)va_arg(args, int); break;
                case LONG: v = va_arg(args, unsigned long); break;
                case LONG_LONG: v = va_arg(args, unsigned long long); break;
                case INTMAX: v = va_arg(args, uintmax_t); break;
                case SIZE: case PTRDIFF: v = va_arg(args, size_t); break;
                default: v = va_arg(args, unsigned); break;
                }
                nonzero = v != 0;
            }
            unsigned base = (spec == 'x' || spec == 'X' || spec == 'p') ? 16u : (spec == 'o' ? 8u : 10u);
            const char *digits_hex = spec == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
            char rev[24]; int k = 0;
            if (v || precision != 0) {
                do { rev[k++] = digits_hex[v % base]; v /= base; } while (v);
            }
            char digits[24];
            for (int i = 0; i < k; i++) digits[i] = rev[k - 1 - i];
            int prec_zeros = precision > k ? precision - k : 0;
            const char *alt = ""; int alt_len = 0;
            if (spec == 'p' || ((spec == 'x' || spec == 'X') && (flags & FL_ALT) && nonzero)) {
                alt = spec == 'X' ? "0X" : "0x";
                alt_len = 2;
            } else if (spec == 'o' && (flags & FL_ALT) && prec_zeros == 0 && (k == 0 || digits[0] != '0')) {
                prec_zeros = 1;
            }
            int zero_pad = (flags & FL_ZERO) && !(flags & FL_LEFT) && precision < 0;
            if (emit_padded_num(out, size, &len, sign, alt, alt_len, prec_zeros, digits, k, width, flags, zero_pad) < 0) goto overflow;
            continue;
        }
        put_char(out, size, &len, '%');
        put_char(out, size, &len, spec);
    }
    if (len > (size_t)INT32_MAX) goto overflow;
    if (size) out[len < size ? len : size - 1] = 0;
    return (int)len;
overflow:
    if (size) out[len < size ? len : size - 1] = 0;
    return -1;
}
int snprintf(char *out, size_t size, const char *format, ...) {
    va_list args; va_start(args, format);
    int n = vsnprintf(out, size, format, args);
    va_end(args);
    return n;
}
static int write_all(int fd, const char *buf, size_t total) {
    size_t off = 0;
    while (off < total) {
        size_t remaining = total - off;
        size_t chunk = remaining > (size_t)INT32_MAX ? (size_t)INT32_MAX : remaining;
        ssize_t w = write(fd, buf + off, chunk);
        if (w <= 0) return -1;
        off += (size_t)w;
    }
    return 0;
}
int fputs(const char *s, FILE *f) {
    if (!f || !s) return EOF;
    return write_all(f->fd, s, strlen(s)) < 0 ? EOF : 0;
}
int fprintf(FILE *f, const char *format, ...) {
    if (!f || !format) return -1;
    char stack_buf[512];
    va_list args, copy;
    va_start(args, format);
    va_copy(copy, args);
    int n = vsnprintf(stack_buf, sizeof stack_buf, format, args);
    va_end(args);
    if (n < 0) { va_end(copy); return -1; }
    char *buf = stack_buf;
    if ((size_t)n >= sizeof stack_buf) {
        buf = malloc((size_t)n + 1);
        if (!buf) { va_end(copy); return -1; }
        int m = vsnprintf(buf, (size_t)n + 1, format, copy);
        if (m < 0) { free(buf); va_end(copy); return -1; }
        n = m;
    }
    va_end(copy);
    int rc = write_all(f->fd, buf, (size_t)n);
    if (buf != stack_buf) free(buf);
    return rc < 0 ? -1 : n;
}
int fflush(FILE *f) { (void)f; return 0; }

/* ---- process ---- */
_Noreturn void abort(void) { __builtin_trap(); }
_Noreturn void exit(int status) { (void)status; __builtin_trap(); }
_Noreturn void _Exit(int status) { (void)status; __builtin_trap(); }
int atexit(void (*fn)(void)) { (void)fn; return 0; }
char *getenv(const char *name) { (void)name; return NULL; }
int _setjmp(jmp_buf env) { (void)env; return 0; }
_Noreturn void _longjmp(jmp_buf env, int value) { (void)env; (void)value; __builtin_trap(); }
#endif
