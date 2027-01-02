---
name: ocean
description: Write, check, run, and build Ocean (.oc) programs using the Ocean compiler, module and package system, native tooling, and current language syntax.
---

# Coding in Ocean

Use this skill for Ocean programs and libraries. Ocean is actively evolving;
confirm version-sensitive behavior against the target compiler. In its checkout,
`README.md`, `types.txt`, `testcode/`, and executable tests under `tests/` provide
examples. Parser acceptance alone does not establish backend support. Prefer
`ocean check` to validate complete programs. This file is self-contained so it can
be downloaded and installed as `ocean/SKILL.md` in an agent's skills directory.

Argument-count errors point at the call and report expected and actual counts
(including the minimum for variadic functions). Return-count errors point at the
return statement. Type mismatches show expected and actual Ocean types at the
argument or returned expression; strings display as `string`.

## Tooling and build workflow

The Ocean compiler is written in Ocean (`github.com/ocean-foundation/ocean`);
the matching standard library is at `https://github.com/ocean-foundation/ocean-src`.
Clone them as sibling checkouts when building from source.

An installed compiler is named `ocean` (`ocean-c` is the legacy C bootstrap name).
From a compiler checkout, build it with GNU Make using an installed bootstrap `ocean`
compiler (with a matching standard library), Clang, libffi development headers,
`pkg-config`, and Git. Clang must be on PATH to check, link, or run Ocean programs.
LLVM development libraries are unnecessary: Ocean emits textual LLVM IR and invokes Clang.
Wasm program/package code uses `-O1` for register coloring to stay within
JavaScript engine local-variable limits; large shared reflection support keeps
the default pipeline to bound compilation time. Native Windows executables
reserve an 8 MiB default stack. Native Windows run/test helpers use `.exe`
paths, and deferred recovery uses the matching host CRT ABI.

```sh
make              # produces build/ocean
make selfhost     # produces build/ocean-stage2
make test         # runs compiler unit tests
make runtime      # regenerates compiler/runtime/source.oc after editing compiler/runtime/*.c
```

Override the bootstrap compiler or version with `make OCEAN=/path/to/ocean VERSION=1.2.3`
(default: `VERSION=dev`). `ocean -v` and `ocean --version` print the ASCII art logo,
version, full Git commit hash, commit date, and UTC build date;
`ocean logo` prints only the logo. Metadata is injected via
`-ldflags "-X importpath.name=value"` (supported by `ocean build` and `ocean run` to
set package-level `string` variables). `-ldflags "-lname -Ldir"` links C
libraries for one build (`ocean build -ldflags "-lraylib -L/opt/raylib/lib"`).
`-clangflags "..."` (also `--clangflags`, supported by `ocean build` and
`ocean run`) passes allowed optimization and code-generation flags to Clang
(`-O0`–`-O3`/`-Os`/`-Oz`/`-Ofast`, `-march=`/`-mcpu=`/`-mtune=`/`-mfpu=`/`-mfloat-abi=`/`-m<feature>`,
`-flto[=thin|full]`, `-ffp-contract=`, `-ffast-math`, `-f[no-]vectorize`,
`-f[no-]slp-vectorize`, `-f[no-]unroll-loops`, `-f[no-]omit-frame-pointer`,
`-f[no-]strict-aliasing`, `-f[no-]PIC`/`-f[no-]PIE`, and `-g[0-3]`). Native builds
default to `-O0` for faster edit–compile cycles; pass `--release` (supported by
`ocean build` and `ocean run`) for `-O1 -funroll-loops -fvectorize -fslp-vectorize`
(freestanding soft-float routines stay at `-O1`). Linux host links automatically
use `-fuse-ld=lld` when `ld.lld` is available alongside Clang.
`SOURCE_DATE_EPOCH` can fix the build timestamp
for reproducible builds. The top-level `-v` does not change `ocean test -v` (verbose test reporting).

The compiler repository also contains an interactive release installer in
`installer/`. Build it with `ocean build installer -o installer/ocean-installer` and
use the resulting native executable directly. It requires Git and system file
utilities, and offers system package installation or a relocatable Clang/libffi/
libcurl bundle within the selected Ocean prefix (including user-local paths).
See `installer/README.md` for platform requirements. The offline native installer
integration suite also exercises serialized system-wide apply plans with a fake
package manager; it does not require sudo or change host packages or profiles.

`.github/workflows/nightly.yml` checks both repositories' `main` snapshots at
00:00 UTC daily (GitHub scheduling can be delayed). If either commit differs
from the last published nightly, or 30 days have passed without one, it creates
matching annotated `nightly-YYYY.MM.DD` tags for the preceding UTC calendar day
(December 1 midnight uses November 30) and calls the release workflow
directly. Unchanged recent sources skip every build job. The `nightly` branches
are retired. Published nightlies are prereleases; the installer recognizes their
dated tags reachable from `main`, with stable releases still selected from
`stable`. `latest-nightly` never falls back to stable. Each tag records both
snapshots; retries reuse them and never move a tag. Missing/failed releases do
not reset the 30-day clock. Manual dispatch applies the same gating rules.
`NIGHTLY_STDLIB_SSH_KEY` is a dedicated write deploy key for ocean-src, stored
only in the compiler repository's Actions secrets. The compiler tag uses its
own GITHUB_TOKEN. The explicit reusable-workflow call builds the new tag even
though token-created tag pushes do not trigger another workflow.
All release targets use ccache for compiler objects, checking compiler contents.
A stdlib-only change reuses compiler code objects; the compiler is relinked with
fresh tag/date metadata, and the Ocean installer is rebuilt and verified.

Tagged compiler releases build all seven native targets: Linux x86_64,
AArch64, and RISC-V64; macOS x86_64 and AArch64; Windows x86_64 and AArch64.
Release builds pass the literal tag and commit/date metadata through Make.
Metadata can also be supplied as `COMMIT`, `COMMIT_DATE`, and
`BUILD_DATE` Make variables.
Compiler and installer tar assets use `<name>_<version>_<arch>-<os>.tar`;
Windows additionally gets zip assets. Archives contain one executable only.
The installer is entirely native Ocean. Matching ocean-deps tar.xz assets
provide optional toolchain and library bundles.
Releases retain separate native runners (RISC-V uses QEMU). The release smoke
test accepts a positive integer `OCEAN_RELEASE_TEST_TIMEOUT_SCALE` (default 1);
the QEMU job uses 10 for compilation, execution, and LSP wait limits. Its prepared
dependency image and static curl are cached with weekly refreshes; compiler
objects use ccache. Keys separate RISC-V/Ubuntu/LLVM versions and dependency
configuration. Compilation and release checks still execute under QEMU. RISC-V uses
`--defer-dependency-compression` to stage a verified dependency tar, then
`--finalize-dependency-compression` on the x86-64 host to create the `.tar.xz`
and final SHA256SUMS. Relocated tool/probe checks remain inside QEMU. Linux release
installers use a private static libcurl with OpenSSL and c-ares DNS, built by
`.github/scripts/build-static-curl.sh`; `RELEASE_STATIC_PKG_CONFIG_PATH` selects
its metadata only for the installer link. Linux release builders require
`libc-ares-dev` (including `libcares.a` or `libcares_static.a`); the build
stages it under the private prefix as `libcares.a` so pkg-config's `-lcares`
works with Ubuntu 24.04 too. c-ares avoids loading host glibc
NSS modules into the static installer, which can crash during DNS resolution. Ordinary builds and dependency bundles
use system libcurl. Windows release metadata checks use the checkout Git via
`RELEASE_GIT`. Windows release setup supplies a real `pkg-config.exe` alias
from `pkgconf.exe` when absent, and probes static curl flags from native Python
before building (the compiler uses cmd.exe, which cannot run a Bash alias).
The installer's `--platform` prints one `<arch>-<os>` token.
Linux dependency bundles locate libffi/libcurl through Clang's library lookup
and multiarch directories as well as pkg-config, and reject missing shared
libraries before packaging. RISC-V's emulated build installs the curl executable
and CA certificates for its checksum-verified source downloads.
Linux sysroots also retain the ELF interpreter's absolute runtime path for
glibc linker scripts. macOS release jobs install Homebrew `llvm` and `lld`
separately, bundle `ld.lld` and `ld64.lld`, and relocate dylib imports and install
IDs before signing the tools/libraries.
The Ubuntu 26.04 RISC-V build also installs `libjitterentropy3-dev`, required by
that distribution's static OpenSSL libraries.

Build Windows compilers with GNU Make from an MSYS2 CLANG64 or CLANGARM64 shell
using native LLVM/MinGW, `llvm-ar`, `pkg-config`, target-matching libffi headers,
and a bootstrap `ocean.exe` on PATH. Ocean programs require a
Windows GNU/MinGW Clang toolchain on PATH. Decimal floating-point literals are
converted directly to binary64 rather than accumulated in host `long double`, including on Windows ARM64.
Integer literals through 64 bits use fixed-width storage on every native host, including Windows where C `long` is 32-bit; larger literals retain their exact magnitude for wide integer types.
Synthesized enum comparison and match tags use `long long` storage as well,
preventing reads past a 32-bit `long` allocation on Windows.
Windows LSP requests run in isolated re-executed workers with editor overlays;
Windows unit tests use captured reports, not the Unix live terminal frontend.
Package/module resolution and installed `bin/`/`src/` layout are unchanged.

Installation places the executable in `bin/` and standard-library sources in
`src/`. `OCEAN_SRC` overrides the runtime source lookup;
otherwise it is `<executable-directory>/../src`. Keep standard-library source
files and package directories intact; do not precompile the library.

In an Ocean project:

```sh
ocean mod init codeberg.org/example/application
ocean fetch codeberg.org/example/collections@v1.2.3
ocean fetch
ocean check .
ocean test .
ocean run . arg1 --verbose
ocean build . -o application
ocean build --release . -o application
ocean build -c . -o application.o
ocean build --target=aarch64-linux . -o application
ocean build --runtime ./myrt . -o application
ocean build --emit-llvm . -o application.ll
ocean build --check .
ocean target --list
ocean target x86_64-windows riscv64-linux armv7a-vexv5 wasm-js
ocean target --sets
ocean target --linux --arm
ocean target --force --native
ocean target --remove x86_64-windows
ocean check --target=armv7a-vexv5 .
ocean check --all-targets .
ocean check --lsp
ocean clean --cache
ocean fix ./...
ocean migrate <version> ./...
ocean logo
```

`ocean fix [location...]` rewrites the removed postfix type syntax (`int[]`,
`T*`, `buffer<T>[N]`) to prefix syntax (`[]int`, `*T`, `buffer<T, N>`) in place,
including `*_test.oc` files; `dir/...` covers every package below `dir`. It is
idempotent and leaves everything outside rewritten types unchanged.
`ocean migrate <version> [location...]` migrates source files in place for
registered breaking-change versions (the `v0.6.0` migration was removed in
`v0.7.0` along with the legacy syntax).

A location is a directory or a file selecting its entire containing package.
`check` defaults to the current directory and checks imports, semantics, backend
lowering, LLVM verification, and native linking without running or publishing an
output. It also validates same-package and external `*_test.oc` files in the
selected package, without running tests; imported packages’ test files remain excluded.
`build --check` does the same. Normal `build` and `run` ignore test files.
Fix errors and inspect warnings before using `run` for behavior checks.
`build` produces a native executable for a root `main` package; other packages
produce object files and cannot be run. Pass `-c` to compile to an object file
(`.o`) without running the final link (including relocatable linking metadata
for WebAssembly `-c`; incompatible with `run`, `--check`, `--emit-llvm`, and
`--static`/`-s`). Default output is the directory name for
executables, `<package>.o` for libraries (or `<dir>.o` for `main -c`), and `a.ll` for emitted LLVM. `-o` overrides it.
Unix and Wasm library objects use relocatable linking (`-r -nostdlib`).
Native Windows library artifacts and cached objects bundled with C runtimes are
indexed COFF archives, even when named `.o`; `llvm-ar` must be on PATH with Clang.
CI uses Clang 23 on x86-64/AArch64 and native Clang 21 on RISC-V. Use Clang 23
for JavaScript/Wasm, including cached programs with shared method specializations.

With caching enabled, native builds emit LLVM directly into one module per source
package and a shared support module for globals, startup, concrete specializations,
and runtime helpers. Native-module symbol serialization uses an in-memory
buffer on all hosts, including Windows; it does not create a temporary file for
each LLVM line.
Compiler runtime libc imports preserve each target's symbol spelling: Mach-O
imports have a leading underscore, while ELF, Win64 COFF, and Wasm do not.
POSIX worker threads reserve at least 8 MiB of stack, preserving larger host
defaults; this also applies to native test workers on macOS.
Darwin relocatable runtime and library links preserve private external symbols
so cached package objects can resolve shared constants and helpers.
Native Darwin recovery pairs `_setjmp` with `_longjmp`; WebAssembly and
Windows keep their target-specific recovery ABI. On WebAssembly, recovery
does not resume the panicking function: a deferred call that recovers a
panic traps there, so WebAssembly programs must not rely on `recover()`.
The embedded process runtime uses the standard spawn working-directory API on
macOS 26, with a guarded Darwin extension fallback for older SDKs and systems.

Each source package compiles all its ordinary functions, so the same cached object
can serve callers using different functions. Executable linking removes unreachable
functions and data using function/data sections (`--gc-sections`, or `-dead_strip`
on macOS). Non-main library builds retain callable functions for downstream users.
`--emit-llvm` remains a single merged inspection file, with reachable executable
functions, rather than the native package-module format.

Use `ocean build --static . -o application` (or `ocean build -s .`) to
statically link a main package executable. This passes `-static` to Clang and
requires a host toolchain with static system libraries (and static libffi when
needed). Unsupported targets or missing static libraries cause a linker error.
`ocean run --static .` (or `ocean run -s .`) uses static linking for its
temporary executable too. The flag cannot be combined with `check`, `--check`,
or `--emit-llvm`, and is rejected for non-main packages. Cached objects are
reused and relinked. Use `--` to forward literal `--static` or `-s` program arguments.

`run` executes a private temporary build with the current working directory and
inherited standard streams, returns the program's status, and cleans up afterward.
Compiler flags `-o`, `--check`, and `--emit-llvm` are incompatible with `run`;
use `ocean run . -- -o literal --check` to forward those strings as program arguments.

Configure an editor's LSP client with command `ocean` and arguments
`["check", "--lsp"]`. It supports diagnostics for ordinary and test files with unsaved buffers, completion,
hover, navigation, references, and rename for symbols in the current module and
local replacements. References and rename use the active package and its loaded
dependencies. Sibling packages that import a local replacement are outside that
index unless loaded. Diagnostics stop after scanning, parsing,
package resolution, and semantic analysis; the server does not run backend lowering,
LLVM verification, or native compilation/linking and does not require Clang for
validation. Use standalone `ocean check` to verify backend support and linking.
The server coalesces/debounces `textDocument/didChange`, cancels in-flight
diagnostics and superseded `completion`/`hover` requests (including `$/cancelRequest`),
deduplicates package diagnostics across parallel workers, skips dependency body
checks, and caches warm per-package analysis snapshots.
Protocol positions use UTF-16. Completion includes `@` attributes, visible locals, parameters,
package functions/types, import qualifiers, struct fields, interface/receiver
methods, enum variants (on enum types, including specialized generic enums, and
on enum values including through pointers and defined pointer types), and collection
operations, respecting `@export`/`@private` visibility. Hover includes doc comments. After `extern.` it offers the file's `extern` declarations and the
package's `extern func` definitions; bare-name completion omits `extern func`s,
since they can only be called as `extern.name(...)`. Names are filtered by the
typed prefix and lexical scope.
Completing an unimported package name supplies `additionalTextEdits` to insert
its import after a blank line following the package declaration (or directly into
the existing import block). Candidates come from installed standard
packages, the current module, local replacements, and cached declared dependencies;
discovery does not download packages. Existing imports and visible bindings
suppress conflicting suggestions. Package suggestions require a nonempty prefix.
Editor analysis recovers valid statements and declarations around scanner, syntax,
package-resolution, and type errors, including errors in sibling files. Recovery
is best effort: an unterminated string/comment or malformed declaration can hide
symbols in the damaged region. CLI builds remain strict. Arity diagnostics point
at the call; return-count errors point at the return statement.
The maintained Helix token grammar and queries live in `editors/helix/` in the
compiler checkout; see its README for installation and regeneration. In Helix,
use `completion` for a manual completion key binding (for example Ctrl-Space);
`signature_help` requests a separate feature that Ocean does not advertise.
When an editor starts a checkout binary, set its server environment's `OCEAN_SRC`
to the matching standard-library source tree. The installed-layout default
`<executable-directory>/../src` usually does not exist for a checkout binary;
unresolved standard-library imports prevent completing their exports; unrelated
local symbols remain available when recoverable.

Native objects are cached under `~/.cache/ocean-build`; override with
`OCEAN_BUILD_CACHE` or set it to `off`. Package keys use 256-bit SHA-256 hashes of
source contents/paths, package and transitive dependency ABIs, compiler/toolchain
identity, host, working directory, and environment; emitted LLVM is not a native
cache input. Packages use content-addressed symbols and parallel intra-package
sharded LLVM IR compilation, compiling all ordinary functions while executable
linkers prune unused functions/data. Unchanged packages skip frontend body checking,
LLVM IR generation, and Clang; a source-manifest cache also avoids redundant
relinks on unchanged inputs. Shared support (globals, startup, specializations,
and type-dependent runtime helpers) uses a whole-program key, and ABI/signature
or layout changes automatically invalidate dependent packages. `--emit-llvm` keeps
its separate source-keyed merged output cache, and `check` validates direct package
modules in temporary files. Cleaning the build cache does not remove downloaded
modules.

When caching is disabled (`OCEAN_BUILD_CACHE=off`) or cannot be initialized,
native builds instead emit a single LLVM module and invoke Clang once. Executables
lower only reachable functions; libraries retain ordinary functions for downstream
callers. An empty usable cache still uses package modules and stores their objects.
Individual missing or corrupt entries remain cache misses.

## Modules and packages

Every `.oc` file starts with `package name;`. It is idiomatic to leave a blank
line between the `package` declaration and `import` declarations. All non-test `.oc` files in one directory
form one package, share ordinary declarations, and must agree on the package name.
Put independent programs in separate directories. Only a root package named
`main` gets an executable entry point: `func main()` or `func main() int`.
Imported functions named `main` are ordinary functions.

`ocean mod init [module-path]` creates `ocean.mod` in the current directory,
defaulting to the directory name, and preserves an existing file. Example:

```text
module codeberg.org/example/application

ocean 0.1

require (
    codeberg.org/example/collections v1.2.3
)
replace codeberg.org/example/collections => ../collections
```

Module subdirectories are separate packages. `require` selects Git tags or
branches. `replace` accepts a local module directory with its own `ocean.mod`, or
another module and version. `runtime <import-path>` selects a custom async
runtime package for the module (overridable per invocation with `--runtime <pkg>`
on `build`, `run`, `check`, and `test`). Single-line and parenthesized directives, quoted
paths, and `//` comments work. A `go <version>` directive is an error.

`link` adds C libraries and prebuilt files to the final link of any executable
using the module's packages (including as a dependency):

```text
link raylib m            // -lraylib -lm
link libs/ray.o shim.bc  // files inside the module (.o .obj .a .lib .so .dylib .bc .ll)
link (
    curl
)
```

Words containing `/` or with those extensions are module-relative files that
must exist inside the module; other words are library names. Linker options
(`-Wl,...`, `-L...`) are rejected; pass per-build flags on the command line.
Library builds ignore `link`.

```ocean
package main;

import "codeberg.org/example/application/helper";
import "codeberg.org/example/collections/list" as lists;

func main() int { return helper.Answer(); }
```

Imports resolve within the module, the standard-library source tree, or external
modules declared in `ocean.mod` and fetched ahead of time with `ocean fetch`.
Module-relative imports such as `"helper"` work.
The default qualifier is the imported package's declared name, except at a module
root: importing any root package uses the final component of the module import
path, regardless of its package declaration (including `package main;`). For
example, `import "example.com/calculator";` binds `calculator`. Explicit
`as alias`, dot imports, and blank imports override the default. Import bindings
are file-scoped and visible throughout the file regardless of position.

Use `use` declarations at file scope or inside a block to bring package members
or enum variants into local scope without re-exporting them:

```ocean
import "math";
use math.{Sin, Cos as cosine};
use graphics.Color.{Red, Blue};

func wave(x float) float {
    use math.*;
    return Sin(x) + cosine(x) + math.Cos(x);
}
```

`use` takes a bound package import or an accessible enum type (optionally
package-qualified or specialized), followed by `.Item`, `.{Item1, Item2 as alias}`,
or `.*`. Bindings take effect after the semicolon through the end of the
enclosing file or block; duplicate bound names in the same scope are errors.
A bare generic enum in `use` retains its unspecialized qualifier and resolves
specialization at each use site (from context first, then defaults).

Target-specific source files are selected before import loading and name
resolution by attaching `@target(...)` to the file's `package` declaration
(for example, `@target(native) package foo;` or `@target(wasm) package foo;`).
Non-matching files are still parsed for syntax, package name agreement, and
valid attribute/selector syntax. Files without `@target` on `package` are
included on every target. Legacy `*_native.oc` / `*_wasm.oc` filename-suffix
filtering was removed in v0.7. Within a file, use `@target(...)` on individual
declarations/imports or `@target(...) { ... }` grouping blocks.

Visibility is controlled by explicit `@export` and `@private` attributes,
falling back to capitalization defaults: top-level declarations, methods, and
enum variants are exported when their first code point is a Unicode uppercase
letter; struct fields are exported by default unless marked `@private`; and
`extern` / `extern func` declarations are package-private by default regardless
of capitalization and exported only with `@export` (under their C name, any
case). Union fields and anonymous-record fields reject `@export` and `@private`.
`@export` and `@private` control Ocean package visibility only (not C linker
symbol linkage). Import cycles and conflicting declarations fail.

Unknown external modules are **not** automatically fetched during compilation
(`ocean build`, `ocean check`, or `ocean test`); declare and fetch remote
dependencies explicitly with `ocean fetch`:

- `ocean fetch <url>[@version]` (`@latest` or a Git tag; defaults to `latest`)
  clones the dependency with Git hooks and interactive prompts disabled (silencing
  Git output) into `$OCEAN_MOD_CACHE` or `$HOME/.cache/ocean/modules/`
  (failing if neither is set rather than falling back to `/tmp`; slashes in
  versions are encoded as `%2F`, and `@latest` fetches refresh to immutable
  content-addressed snapshots), adds or updates `ocean.mod`, and records the
  dependency's deterministic SHA-256 checksum (computed over sorted relative
  file paths and contents, excluding `.git/`) in the root project's `ocean.sum`.
- If `<url>` is already declared in `ocean.mod` and no `@version` is passed,
  `ocean fetch <url>` fetches the recorded version without altering `ocean.mod`.
- Bare `ocean fetch` follows dependency declarations in the root `ocean.mod` and
  transitively in each dependency's `ocean.mod`, recording all checksums in the
  root `ocean.sum`.
- `ocean build`, `ocean check`, and `ocean test` verify cached external
  dependencies against the root project's `ocean.sum` and refuse to compile if
  any dependency is missing from the cache, absent from `ocean.sum`, or modified
  since download.

There is no module proxy or Go vanity-URL discovery. Dependencies initialize
before importers; files initialize in filename order, then declaration order.
Globals initially have zero values, even when their explicit initializer has not
run yet.

## Core syntax

Statements end in `;` unless they end in a block. Use braces and parenthesized
control-flow conditions. Variables use `name: Type` and inferred declarations
use `:=`. Parameters, named results, and fields use `name Type`. Extern
declarations use C ordering.
Parenthesized result lists may use unnamed types, including qualified and
generic types such as `(string, Optional<float>)`. To name results, name every
result in the list.

Every type modifier is a prefix that applies to the whole type after it:
`[]T` (dynamic array), `[n]T` (array), `[...]T{...}` (array sized by its literal),
`*T` (pointer), `mixed []I`, and `map[K]V`. So `[]*Node` is an array of pointers,
`*[]Node` a pointer to an array, `[3][2]int` three `[2]int`s, `[]map[string]int`
an array of maps, and `[]func() int` an array of functions. Raw buffers take their
size as a second argument: `buffer<T, n>` (sized) and `buffer<T>` (unsized). The
same spellings work in expressions: `[]int{1, 2}`, `[n]T` allocation,
`buffer<int, n>` allocation, and casts such as `data->[n]int`. Postfix forms
(`int[]`, `T*`, `buffer<T>[N]`) are errors that name the prefix spelling, e.g.
"Square brackets go before the type for an array. Did you mean '[]int'?";
`ocean fix` rewrites them.

```ocean
package main;

struct Point { x, y int; }
func twice(value int) int { return value * 2; }
func sum(values ...int) (int, int) {
    total := 0;
    for (i, value := range values) { total += value; }
    return total, len(values);
}
func main() int {
    count: int = 3;
    values: []int = {1, 2, 3};
    total, length := sum(values...);
    if (length != count) { panic "unexpected length"; }
    for (i := 0; i < count; i++) { total += twice(i); }
    return total - 12;
}
```

Types: `int`/`i64`, `i32`, `i16`, `i8`, `uint`/`u64`, `u32`, `u16`, `u8`,
`float`/`f64`, `f32`, `f16`, `bf16`, `f128` (IEEE binary128), `f80` (x87
extended, x86 targets only), `bool`, and `string`. Literals for `f80`/`f128`
round once from their exact decimal value, and a literal beside one takes its
type. `complex<T>` (for those float types but `bf16`; `complex64` and
`complex128`) is a pair of floats: `z := complex(1.0, 2.0)`, `real(z)`,
`imag(z)`, `+ - * /`, unary `-`, `==`/`!=`, a real operand of its part type
promoted, and `z -> complex64` part by part; it is C's `T _Complex` at
`extern` boundaries. Ocean `int` is signed 64-bit,
not C `int`. Strings are immutable bytes; indexing reads a signed byte and `len`
counts bytes. Character literals decode Unicode scalars. Identifiers support
Unicode; exported names begin with Unicode uppercase letters.

`varint(n)` is a built-in signed integer with exactly `n` bits including the sign bit, where
`n` is an integer literal from 1 through 8388608. Its range is -2^(n-1) through
2^(n-1)-1; storage occupies whole bytes with target ABI alignment. Casts that
narrow truncate bits. Integer widening and fitting-literal rules also apply.
It is idiomatic to define a custom type with `type nibble varint(4);` rather
than repeat `varint(4)` at every use. Named types are distinct: initialize with
`x := 3->nibble;` and convert back with `x->int`. Use `varint(4)` directly when
an anonymous width is appropriate, for example `x: varint(4) = 3;`.
`varint`, `varuint`, and `async` are keywords: they
cannot name variables, fields, parameters, functions, or types.

`varuint(n)` is the unsigned counterpart of `varint(n)`, with an integer
literal width from 1 through 8388608 and range 0 through 2^n-1. For example,
`x: varuint(4) = 15; x++;` wraps to zero. Widening zero-extends; narrowing
casts truncate. Signed-to-unsigned conversions require an explicit cast;
unsigned-to-signed widening is implicit only if the signed destination can
represent the full unsigned range. Division, remainder, comparisons, and
right shifts use unsigned semantics. As with `varint`, prefer a named type
such as `type nibble varuint(4);` for repeated use, initialized with
`x := 15->nibble;`. Arrays, pointers, boxing, and bitfields support `varuint`.
An explicit `varuint(6) : 5` bitfield warns and compiles; named types and
aliases backed by `varuint` are exempt, just as for `varint`.

Both parameterized integer families accept widths through **8,388,608 bits**,
LLVM's inclusive maximum. Ordinary `int` and `uint` remain 64-bit. Decimal,
hexadecimal, binary, and octal integer literals preserve their complete value.
Literals exceeding `uint` infer `varuint(k)` with the minimum magnitude width;
negative literals exceeding the ordinary range infer a fitting signed width.
Integer literals used as floats round once to the destination width; one too
large for it becomes infinity with a warning, unless explicitly cast with `->f64`.
Prefer an explicit destination or named type for a stable storage width:

```ocean
type Counter varuint(256);
value: varuint(128) = 340282366920938463463374607431768211455;
count := 340282366920938463463374607431768211456->Counter;
```

Signed widening sign-extends and unsigned widening zero-extends. Integer arithmetic on identical types keeps that type. With one signedness the
wider operand's type wins (`i32 + i16` is `i32`, `u16 + u8` is `u16`); distinct
types of one width give the standard type (`varint(32) + i32` is `i32`). Mixed
signedness is rejected in arithmetic, bitwise (other than shifts), and ternary
expressions—cast one operand explicitly first. Shift counts accept any integer
width and signedness, and the result keeps the left operand's type. Mixed-signedness
comparisons (`==`, `!=`, `<`, `<=`, `>`, `>=`) remain supported via signed
comparison at the wider width. Results wrap at their width.
Fitting literals use the other operand's type. `x op= y` is valid only when
`x op y` is and its result is assignable to `x` (`i32 += i16` works,
`u8 += u16` does not).
Boxed values wider than 64 bits use owned heap storage and retain their exact
type and value through copies, containers, and reflection. Very large widths
can require substantial compilation time and memory; native lowering also
depends on the installed LLVM target. Extern parameters and results may use widths C has (8, 16, 32, 64, or 128 bits,
with 128-bit integers matching `__int128`/`unsigned __int128` except in
runtime-expanded libffi calls); passing other widths wider than 64 bits (or any
integer wider than 64 bits as a C variadic argument) requires an explicit
narrowing cast or a pointer to its storage. C variadic arguments sign- or
zero-extend to `int` or `long long`.
Boxed wide integers cannot be passed directly to C variadic formatting.
Standard-library `io.ParseInt` still returns a 64-bit `int`.
Bitfield sizes remain 1–64 bits, even when their backing integer is wider.

Struct bitfields use `name T : size;`, for example:

```ocean
struct Flags { low uint : 4; high uint : 4; ready bool : 1; }
```

The size is an integer literal from 1 through 64, no greater than the backing
type's width. Integer types, named integer types, and `bool` (size 1) are
supported. Consecutive bitfields pack in declaration order, starting at the low
bits, into shared storage of at most 64 bits; an ordinary field starts separate
storage. Each group uses whole bytes and target ABI alignment. Two adjacent
4-bit fields occupy one byte. Reads preserve the declared type and sign-extend
signed fields from their field width. Writes truncate to the field width and
preserve neighboring fields; an assignment or prefix `++`/`--` yields the
stored value. Bitfields cannot have their address taken, including implicit
borrowing for a pointer receiver. `any` fields and enum payload fields cannot
be bitfields.

An explicitly written `varint(n)` field with a smaller bitfield size produces a
warning and still compiles: `struct Small { num varint(6) : 5; }`. This warning
does not apply to named types or aliases backed by `varint`, such as
`type nibble varint(4); struct Packed { low nibble : 3; }`.

`union` declares a C-style untagged union (`union` is a keyword): every field
starts at offset 0, the size is the largest field's rounded up to the strictest
field alignment, and writing one field changes what the others read.

```ocean
union intOrFloat {
    integer int;    // 64-bit int
    floating float; // 64-bit float
}
x := intOrFloat{floating: 1.0};
bits := x.integer;  // the same bytes as an int
```

Fields must be plain data: scalars, pointers, `buffer<T>`, `buffer<T, N>` of
plain data, and structs/unions of those. Strings, dynamic arrays, maps,
interfaces, functions, enums and `[N]T` (use `buffer<T, N>`) are rejected. No
type/value parameters or bitfields. A literal sets at most one field (keyed, or
positionally the first) and zeroes the rest. Unions are otherwise used like
structs (methods, pointers, `any`); `==` and map hashing compare their bytes.
Keep a separate tag, or use an enum, to know which field is meaningful.

Anonymous `struct { ... }` and `union { ... }` types work anywhere a type
does, with structural identity (same kind, field names, types and order are
the same type, across packages). `type Name struct { ... }` is the same as
`struct Name { ... }` (no type/value parameters in that form).

```ocean
v := struct { a int; b string; }{a: 1, b: "x"};
w: struct { a int; b string; } = {a: 2, b: "y"};
w = v;
struct Outer { tag int; val union { i i32; f f32; }; }   // nested, as in C
```

Anonymous fields may use an enclosing generic's type parameters (the
anonymous type is then generic over them); anonymous types have no methods.

### Attributes (`@...`)

Attributes attach compiler-checked modifiers and metadata to `package`,
imports, declarations, methods, fields, enum variants, anonymous record or
`extern func` types, and `@target(...) { ... }` grouping blocks. Write
`@name` or `@name(args)` with no whitespace between `@` and the name, and omit
`()` when an attribute takes no arguments. Attribute names are case-sensitive
and live in their own namespace (`pack`, `align`, `export`, `target`,
`thread_local`, etc. are ordinary identifiers outside `@...`). Unknown,
duplicate, or conflicting attributes are compile errors. Pre-v0.6 contextual
modifiers (`pack struct`, field `pack`/`align`, `export extern`,
`extern thread_local`, trailing `asm("...")`, and bare `target ... { ... }`)
were removed in v0.7.

| Attribute | Valid subjects |
| --- | --- |
| `@pack` | `struct`, `union`, record fields |
| `@align(N)` | `struct`, `union`, record fields (constant power of two, 1–4096) |
| `@abi("vector" \| "transparent")` | `struct` (named or anonymous) |
| `@export`, `@private` | Top-level decls, methods, `extern`, `extern func`, named struct fields, enum variants |
| `@target(selectors)` | `package`, top-level decls, imports, `{ ... }` blocks |
| `@callconv("...")` | `extern`, `extern func` decls and types |
| `@symbol("...")` | `extern`, `extern func` |
| `@thread_local` | `extern` global variables |
| `@inline("always" \| "never")` | Functions, methods, `extern func` definitions |
| `@deprecated`, `@deprecated("msg")` | Top-level decls, methods, `extern`, `extern func`, named record fields, enum variants |
| `@test` | Top-level functions in `*_test.oc` files |

On a struct/union field, attributes before the field name modify the **field**
(`@align(16) first struct { x i32; };`), while attributes before the type
modify the **anonymous type** (`second @align(16) struct { x i32; };`). Layout
and ABI attributes are rejected on `type N T;` / `type Alias = T;` (put them on
the anonymous record type instead). `@deprecated` emits one warning per source
use site (exempting references inside the declaration itself, inside another
`@deprecated` declaration, or in a method's receiver type). `@inline("always")`
and `@inline("never")` override inlining heuristics on definitions (bare
`@inline` is an error).

### Layout and ABI (`@pack`, `@align`, `@abi`)

`@pack name T;` gives a field placement alignment 1 (no padding before it), and
`@align(n) name T;` raises it to at least `n` (a constant power of two from 1
through 4096; `@pack @align(n)` makes it exactly `n`). `@pack struct Name { ... }`,
`@pack union`, and `@pack struct { ... }` pack every immediate field (not
recursively). `@align(n)` on a `struct` or `union` raises the record's overall
alignment to at least `n` without moving internal field offsets and rounds its
size up to that alignment (distinct from aligning the first field, which also
affects C ABI classification on targets like AArch64 Linux). Heap allocations
(`new`, dynamic arrays, maps, boxes, closures) align to 16 bytes or the
allocated type's alignment when larger (per-type, without over-aligning
unrelated allocations).

```ocean
struct Header { tag u8; @pack length u32; @align(16) data buffer<u8, 16>; }
@pack struct Wire { kind u8; id u64; }                  // size 9, align 1
@pack @align(16) struct Packet { tag u8; value u32; }   // size 16, align 16
@abi("vector") struct Vec4 { x, y, z, w f32; }          // <4 x f32> ABI
@abi("transparent") struct Meter { value f64; }         // passed/returned as f64
```

`@abi("vector")` applies to structs whose fields all share one numeric scalar
type (`i8`/`u8`–`i64`/`u64`, `f16`, `bf16`, `f32`, `f64`), with a power-of-two
lane count `N >= 2`, total byte size 8, 16, 32, or 64, and no padding, `@pack`,
field `@align`, bitfields, blank fields, or value parameters; it matches
Clang's `T __attribute__((vector_size(S)))` ABI across both Ocean and C calls.
`@abi("transparent")` applies to single-field structs (no `@pack`, field
`@align`, bitfields, blank fields, value parameters, sized-buffer fields, or
differing record `@align`); it passes and returns identically to its inner
field's type across Ocean and C calls.

A packed field may have any type (including owned types and type parameters).
A field whose guaranteed alignment `gcd(record_align, field_offset)` is less
than its type's alignment is **not addressable**: `&s.field`, pointer-receiver
calls, taking `.data` of a fixed array stored in it (direct `s.arr.data[i]` and
`.data = ...` remain allowed), passing a sized buffer stored in it on an
addressable record to a sized-buffer parameter or C variadic, or casting that
sized buffer to a pointer, aliasing buffer view, `extern func`, integer
address, or array copy are compile errors (non-aliasing copies like local
assignment or same-type `-> buffer<T, N>` remain allowed). A deferred `delete`,
`free`, or dynamic-array method on a packed field is also an error (deferred
value-receiver methods copy through an aligned temporary).

`const` makes a global variable immutable. `X: const T = v;` (and
`extern const T x;`) cannot be assigned, incremented, appended
to, deleted from, freed, copied into via `.data = ...`, or borrowed by
pointer-receiver methods, including fields and elements held by value.
`&constVar` is a `*const T` and `.data` of a const array or string a
`buffer<const T>`. `*const T` and `buffer<const T>` (C's
`const T *`) are read-only pointers: nothing can be assigned, appended, or
freed through them and pointer-receiver methods cannot be called; `*T` converts
implicitly to `*const T` (and any pointer/unsized buffer/`extern func` to
`*const void`), and dropping const takes a cast (`p -> (*T)`). An addressable
read-only fixed buffer (`const`, `*const`, value-parameter field, or enum
payload) converts implicitly only to `buffer<const T>`, cannot be passed to a
`buffer<T, N>` parameter or directly as a C variadic argument (copy to a
mutable local for `i8`, or use `b -> buffer<const T>` for other element types),
and cannot be cast directly to a mutable pointer, buffer view, or `extern func`
without casting through a read-only pointer/buffer first. `p: const *T` is an
immutable pointer variable whose pointee stays mutable; const is shallow through
pointers. `n := constVar;` gives a mutable copy. Locals, parameters, struct
fields, results, elements, and type arguments cannot be `const T`.

```ocean
Limit: const int = 10;
Primes: const []int = {2, 3, 5, 7};   // Primes[0] = 1 is an error
```

Integer variables convert implicitly only when the destination represents the full
source range: `i8` to `i32`, `u8` to `u16`, and `u8` to `i16` work. Narrowing,
signed-to-unsigned conversions, and unsigned-to-signed conversions without an
extra destination bit require `value -> Type`. This applies to arguments,
initializers, assignments, returns, and collection elements. Fitting integer
literals may directly initialize or supply narrower types (`small: i8 = 42`);
integer expressions and variables are checked by type, not their current value.
Pointer and collection element storage types must match; scalar widening does
not convert an `[]i8` into an `[]i32`. Integer arithmetic on identical types keeps that type. With one signedness the
wider operand's type wins (`i32 + i16` is `i32`, `u16 + u8` is `u16`); distinct
types of one width give the standard type (`varint(32) + i32` is `i32`). Mixed
signedness gives a signed type of the wider width (`i64 + u64` is `i64`,
`i8 + u32` is `i32`); only when both operands are `varint`/`varuint` does it grow
to hold both ranges (`varint(64) + varuint(64)` is `varint(65)`,
`varint(64) + varuint(63)` is `varint(64)`). Results wrap at their width.
Fitting literals use the other operand's type. `x op= y` is valid only when
`x op y` is and its result is assignable to `x` (`i32 += i16` works,
`u8 += u16` does not).

Integer literals (including negative literals) automatically convert in float contexts,
including typed initializers, assignments, arguments, returns, arithmetic, and
comparisons such as `myFloat == 0`. Integer variables and expressions also mix
with floats in `+`, `-`, `*`, `/`, and all six numeric comparisons. Arithmetic
with a float operand produces a float; comparisons produce `bool`. Two integer
operands keep an integer result: `5 / 3 == 1`, truncating toward zero. Bitwise
operators and `%` require integers. Float compound assignments accept integer
operands; storing a float result in an integer requires an explicit cast.
Integer variables and expressions still require an explicit cast in float
initializers, ordinary assignments, arguments, and returns; `value := 0` infers `int`.

An `f32` value widens implicitly to `float` (`f64`). A typed `f64` value
requires a cast to narrow to `f32`. A floating-point literal takes the expected
type, as in `small: f32 = 1.5;`, and defaults to `float` without a narrower
context.

Use `value -> Type` for casts and parentheses for compound targets, such as
`raw -> (*Point)` or `value -> (pkg.Type)`. Float-to-int casts truncate toward
zero and **saturate** on `NaN` (`0`), `±Inf`, and out-of-range values to the
destination type's bounds. Fixed-array casts (`[M]T -> [N]U`) are permitted only
when both element types are plain data (no owned types, interfaces, enums, or
inaccessible `@private` fields) and total payload byte sizes are equal
(`M * sizeof(T) == N * sizeof(U)`). Layout-equivalent struct/union casts also
cannot bypass inaccessible `@private` fields. Pointers or buffers whose
pointee/element underlying type is `string` (`*string`, `*const string`,
`buffer<string>`, `buffer<string, N>`, etc.) cannot be cast to or from any
pointer or buffer with a different non-`void` element/pointee type (mutable or
`const`), in either direction. Sized buffer casts `p -> buffer<T, N>` (constant
`N`) form an aliasing fixed-buffer view when the source's underlying type
differs from `buffer<T, N>` (or in generic bodies when not all admitted
substitutions share that underlying type), and perform a non-aliasing copy when
underlying types match (`buffer<T, N> -> buffer<T, N>`, `MyBuf -> buffer<T, N>`);
`p -> buffer<T, n>` (nonconstant `n`) forms an aliasing runtime-sized view.
Integers cast to raw pointers, unsized buffers, or `extern func` types, not
directly to sized buffers (cast through a pointer or unsized buffer first).
Typed buffers cast to arrays (`p -> [N]T` / `p -> [n]T`) by copying `N`/`n`
elements (deeply when element types match, or plain-data reinterpretation when
they differ; traps on `0x0` with positive count).
Unboxing `any`/interface values to a concrete type uses type assertions `x.(T)`
or type switches `x.(type)`, not `->`; narrowing interface-to-interface casts
(`wide -> Narrow`) preserve `null` and trap if a non-null dynamic value does not
satisfy `Narrow`. Arithmetic, bit operations, comparisons, compound assignments,
`++`, `--`, short-circuit `&&`/`||`, and `condition ? yes : no` work. Integer
`+`, `-`, `*`, `++`, and `--` wrap at their width; integer division or remainder
by `0` and shifting by a negative count raise a **recoverable panic**; signed
`INT_MIN / -1` wraps to `INT_MIN` (`INT_MIN % -1 == 0`); and shifts by a count
`>=` the operand bit width yield `0`. `sizeof(value)` does not evaluate its
operand (runtime-sized `[n]T` and `buffer<T, n>` have pointer-sized reference
storage `sizeof(*void)`), and static type layout sizes must not exceed
`isize::MAX` (`INT64_MAX` on 64-bit targets, `INT32_MAX` / 2 GiB on
32-bit/`wasm32`); `zero(Type)` takes a type and produces its default value
(rejected for `void`, literal `any`, bare `buffer`, literal `array<T>`, bare
generic families, runtime-dimension arrays `[n]T`/`[2][n]int`, and
runtime-sized buffers). Uninitialized locals are defaulted. Explicit returns
avoid implicit zero-return warnings.

Multiple results unpack with `a, b := f();` or simultaneous assignment; `_`
discards a result. Named results use `(total, count int)` and allow `return;`.
A final `values ...T` parameter accepts variadic values; use a final `items...`
to expand an array. `...any` permits heterogeneous arguments.

Function literals use `func(parameters) resultType { body }`; omit the result
type for a function with no results. Function types always start with `func`
and omit the body, as in `func(int) int`, `func()`, or `func() (int, bool)`.
Parameter names do not affect type identity. Parameter and result types, their storage widths,
and the variadic marker must match. Functions can be assigned to variables,
passed as arguments, returned, stored in structs or arrays, and boxed in `any`.
Named functions are values too; specialize generic functions explicitly, such
as `identity<int>`, before passing them as values. Function literals can use
outer generic type parameters but cannot declare their own type parameters.

Function values are owned values (SPEC 11.8, 12). A closure kept local to its
creating function shares that function's variables: the function and the
closure see each other's writes. It stays local when stored by `:=`, a
declaration, or `=` into a local variable (from a literal or another such
variable), called immediately (`func() { ... }()`), or used as a `defer`
callee. Calling a function value never copies it.

Every other transfer escapes and copies: passing as an argument, returning,
storing in a struct field, array/dynamic-array/map element, enum payload,
global, or through a pointer (`*p = f`), boxing in `any`/an interface, a
ternary result, capture by an escaping closure, and `threads.Spawn`. The copy
owns deep copies of the captured variables' current values; its writes persist
across its calls but are invisible to the creator, and it does not see the
creator's later writes. Copying an escaped closure copies its environment again.
Separate calls to a factory create independent environments. To share state
with an escaping closure, capture a pointer (`p := &x;`) whose pointee outlives
the closure's use. Raw pointer and buffer captures still borrow their pointees
and backing storage.

Block rule: captured variables are released at the end of their block. Storing
a local closure into a local variable shares only when the target is declared
in the same block as, or a block nested inside, each variable the store would
share: for a literal, every variable it captures; for another local function
variable (`f = g`), the source variable `g` itself. Otherwise the store is an
escaping copy. Parameters, named results, and variables
captured from an enclosing function belong to the function's outermost block.
`if`/`for`/`switch` initializers and each `switch`/type switch/`match` clause
have their own scope. In a function containing `defer`, captured variables,
address-taken variables (including fixed buffers decayed/cast/borrowed),
variables rooting a defer's receiver or arguments, runtime-sized buffers, and
block-scoped unsized buffer literals are kept until the function returns. Range bindings and locals declared in a
loop body have separate storage per iteration; a variable declared in a loop
initializer is one variable for the whole loop.

An escaped closure's environment is released with the value holding it (scope
exit, reassignment, its containing struct/collection/box, or thread finish). A
closure that captures itself (recursive `fib = func(n int) int { ... }`) keeps
self-references pointing to the copy when copied. `new(F)` for a function type
returns a `*F` heap slot; `p(args)` calls `*p` without dereferencing, storing
into it escapes, and `free(p)` releases the closure and slot (never freed
leaks). A call through a function value keeps its environment alive until the
call returns, even if the call overwrites the value it was called through.

Type modifiers are prefixes, so arrays of functions need no alias:
`callbacks: [3]func() int;` holds three functions, while `func() [3]int` is a
function returning an array. An uninitialized function value panics if called. Function values use an
Ocean closure ABI and cannot be passed directly as native C function pointers;
use an `extern func(P) R` type (below) for those.
Calls through interface methods dispatch to the boxed concrete receiver. Bound method values remain unsupported.

```ocean
func map(data array<int>, closure func(int) int) []int {
    result := make([]int);
    for (i := 0; i < len(data); i++) {
        result.append(closure(data[i]));
    }
    return result;
}

func main() int {
    offset := 3;
    values := [2]int{1, 2};
    mapped := map(values, func(n int) int { return n + offset; });
    return mapped[0] + mapped[1]; // 9
}
```

Return-path analysis recognizes exhaustive enum `match` statements. When every
variant returns or panics, the match does not trigger an implicit-zero-return
warning. Covering every variant still warns if a reachable arm can fall through.

Control flow includes `if`/`else`, `for`, range loops, `switch`, `match`
(statement and expression), `try` / `try ... else`, `break`, `continue`, and
explicit `fallthrough`. Both `if` and `for` support non-panicking conditional
enum unpacking (`if (v := e.V() [; guard])`, `for (v := e.V() [; guard])`; see
Enums below). A one-binding range receives the index,
not the element. Use `_` in either binding to discard it, such as
`for (_, value := range values)`. `for (_ := range values)` runs once per
entry without binding a variable. `range` evaluates once and iterates over a
snapshot of the collection (for arrays, dynamic arrays, strings, and maps
alike), so mutating, resizing, or freeing the original collection during the
loop does not invalidate traversal. Type switches use `switch (v := value.(type)) { case int: ... }`.
Labels and `goto` are function-local and cannot enter nested scopes or skip
in-scope declarations. An unrecovered `panic "message";` terminates with a diagnostic and call
trace. `return panic "message";` reports at the caller. Use
`forward panic return helper();` for a single statement, or
`forward panic { first(); second(); }` for a block, to forward returned panics
from those calls to the current function's caller. Only failures originating
from `return panic` participate: `forward panic { panic "hi"; }` still reports
at `panic "hi"`. Consecutive forwarding callers move the location outward;
nested forwarding blocks in one function do not skip extra frames. Successful
calls behave normally; messages and full traces are preserved. A wrapped
declaration remains visible in its enclosing scope. Forwarding does not catch
panics or allow execution to continue.

`defer cleanup(arg);` evaluates the callee, receiver, and arguments immediately
and runs the call when the enclosing function exits. Deferred calls run in
reverse registration order, including calls scheduled in loops and nested
blocks. Return expressions are evaluated before deferred calls. A closure
deferred while still local (`defer func() { ... }();`, or `defer f();` with `f`
a local closure variable) shares the function's variables, so it can assign named
results directly. A closure that already escaped, such as one stored in a
struct field (`defer h.cb();`), changes only its own copies unless it has a
pointer, in which case it can still modify values through the pointer. Ocean's
usual value-copy rules apply to captured arguments; pointers retain their
aliasing behavior. For a fixed buffer (`buffer<T, N>`) passed to a sized-buffer
parameter or directly as a C variadic argument in `defer`, storage is borrowed
only when statically **stable** (variables, pointer dereferences, or
pointer/unsized/runtime-buffer-origin cast views); unstable locations (elements
of dynamic, runtime-sized, or length-erased arrays, map entries, or
temporaries) are copied at defer registration.

`recover()` returns `any`. Called directly in a deferred Ocean function during
panic unwinding, it returns the panic message as a boxed `string` and stops the
panic. The panicking function finishes its remaining deferred calls and returns
its named results, or zero values for unnamed results. Execution resumes in its
caller. Outside that context, including an indirect helper call or a normally
returning function's deferred call, `recover()` returns `null`. A second call
after recovery also returns `null`; `defer recover();` does not recover a panic.
Use an inline deferred literal for recovery: `defer func() { message := recover(); }();`
On WebAssembly, deferred recovery traps instead of resuming the panicking
function, so WebAssembly programs must not rely on `recover()`.

An ordinary `panic` runs the function's defers, then its callers' defers as it
propagates. `return panic` skips the originating function's defers. A caller
that forwards that returned panic with `forward panic` also skips its defers;
the first caller that does not forward runs its defers and can recover. The
runtime releases owned arguments and receivers captured by skipped deferred
calls, as well as active defer captures and statement temporaries during panic
unwinding. Further propagation runs callers' defers normally. A direct panic inside
`forward panic { panic "hi"; }` runs local defers, as does an ordinary panic from
a called function. Runtime panics (integer division/remainder by zero, negative
shift counts, missing map key, null-interface method call, `unwrap` failures)
are recoverable via `defer`/`recover`. An unrecovered panic prints its diagnostic
and exits with status 1. A new panic in a deferred call starts unwinding from that call.

Compiler CLI, module/package discovery, and build configuration use the existing
commands. Callable values can cross Ocean package boundaries; ordinary standard-library
calls work inside literals, including deferred recovery functions. Deferred standard-library methods such as
`defer file.Close();` use the same rules as other concrete methods.

## Collections and ownership

Choose the collection explicitly; these types have different storage and APIs:

| Form | Meaning |
| --- | --- |
| `[n]T` | Value array with length in its type when constant; immutable `.size` is payload bytes, `.data` exposes raw elements. |
| `array<T>` | Length-independent array value/constraint; accepts `[n]T` of any length. |
| `[]T` | Heap-backed dynamic array with length, capacity, and data; grows with mutation methods. |
| `buffer<T, n>` | Raw unchecked storage with lexical length metadata; runtime `buffer<T, n>` and function-body `buffer<T>{…}` literals are block-scoped stack views (global-initializer `buffer<T>{…}` literals have process-lifetime storage; both are rejected directly in enum fixed-variant payloads). |
| `buffer<T>` | Non-nullable raw pointer view, without stored length or ownership (`zero(buffer<T>)` is `0x0`; use `Optional<buffer<T>>` if nullable). |
| `string` | Immutable 16-byte (8-byte aligned, including `wasm32`) byte string storing up to 15 bytes inline (SSO-16); longer strings reference exact-length storage; capacity equals length; `.data` is always `buffer<const i8>` borrowing `len(s)` bytes with no NUL terminator or copy. |
| `map[K]V` | Hash map with independently typed keys and values; interface sides always allow mixed concrete types. |

```ocean
fixed: [3]int = {1, 2, 3};
counted := [...]int{4, 5};       // [2]int
inferred := {6, 7};             // [2]int, not a dynamic array
total := sumAll({1, 2, 3});     // with func sumAll(xs []int) int: untyped {...} takes
                                // a known destination type: arguments, returns,
                                // cases, map keys, p == {1, 2}
n := 4;
runtime: [n]int;
items := make([]int);
items.append(2, 3);
items.prepend(1);
items.add(1, 8, 9);
removed := items.remove(1);
last := items.pop();
snapshot := items.array();       // independent array<int>
found := items.contains(8);      // true; compares with ==
value, ok := fixed[3];           // zero and false, rather than a trap
```

Ordinary array/dynamic-array indexing checks bounds. Raw buffer indexing does
not. Buffer lengths are erased at function boundaries: pass an explicit count;
a sized cast can restore lexical metadata. `len` is element count; `.size` is
payload bytes. Dynamic arrays expose `.length` and `.capacity`. Empty dynamic
arrays (`items: []int`, `make([]int)`, `zero([]int)`, or `[]int{}`) start with
length and capacity zero; the first single-element append grows capacity to eight.
Arrays initialized with values start with capacity equal to their length.
`append`, `prepend`, `add`, and dynamic-array `+=` reuse spare capacity and grow to the
larger of twice the capacity, eight elements,
or the required length. Repeated single-element appends take amortized constant
time for scalar elements with side-effect-free arguments; arguments that can
mutate the receiver require a snapshot. `pop` and `remove` retain capacity and
reuse the payload, clearing the vacated slot; `remove`, `prepend`, and `add` shift
only the affected suffix. `contains(v)` reports whether any element `== v`
using Ocean equality (strings and aggregates by content, NaN never matches);
it does not mutate, and is available on dynamic arrays only. Removed values remain independent copies. Value copies
remain independent. Dynamic-array `+=` accepts a single element or concatenates
compatible arrays, including self-concatenation. Use `+` to construct a larger
fixed array. Strings expose byte counts and `.array()`,
but reject element writes and mutation methods.

Construct arrays using `x: [n]T` or `[n]T{...}`. For compatibility, expression
`[n]T` without a literal body creates a dynamic array. `array<T>` is not a
constructor: no `array<T>{...}`, uninitialized `array<T>`, `zero(array<T>)`, or
`new(array<T>)`. Construct `[n]T` and pass it to `array<T>` parameters instead.
Bare `array` is invalid; `array<any>` matches arrays, not dynamic arrays/buffers.

Typed literals are not required when the destination type is known (call
arguments, return expressions, assignments, cases, map keys, and `==` operands
all supply the type for untyped `{...}`). Fixed array/buffer literals zero-fill
omitted elements. Struct literals accept positional or keyed fields (external
packages cannot name `@private` fields or use positional literals for structs
containing `@private` fields). `+` concatenates collections or adds a compatible
element. `+=` replaces a writable dynamic-array destination; using it on a fixed
array is a compile error. `.data = src` copies into existing payload storage
without changing length (overlap-safe deep copy for owned elements); `src` may
be an untyped `{...}` or typed array/buffer literal (zero-padded; excess entries
error/trap) or a buffer expression assignable to `buffer<const T>` (traps if a
sized buffer is shorter than `len(arr)` or if `src == 0x0` with `len(arr) > 0`).

Slicing uses `items[start:end]`, including `start` and excluding `end`.
`items[:]`, `items[:2]`, `items[2:]`, and `items[1:2]` are supported;
omitted bounds default to zero and the collection length. For example,
`{0, 1, 2, 3, 4}[1:3]` produces `[]int{1, 2}`. Arrays, dynamic arrays,
and typed buffers produce a new dynamic array; strings produce a new string
(sliced by byte). The result owns only the selected elements, with no shared
backing storage, and nested owned values are copied recursively. Empty slices
are valid. Bounds must satisfy `0 <= start <= end <= length`; invalid bounds
report a runtime bounds error. Unsized raw buffer pointers require an explicit
end bound and the caller must ensure that the selected memory is valid.

Value assignments, arguments, and returns copy owned data recursively. Mutating
a copy does not mutate the original. Scope exit and reassignment clean up owned
strings/dynamic arrays/function values, including nested values, without
garbage collection. The one sharing exception is a closure kept local to its
creating function (see Functions).
Dynamic-array elements recursively own boxed `any` fields inside structs, tuples,
and fixed arrays. Removal, explicit `free`, and scope exit release those boxes;
returned or copied aggregates remain independently owned. Replacing a runtime-sized
array field in an owned element releases the previous field and gives the element
ownership of the replacement. Borrowed raw buffer fields still alias their
original storage.
Pointers and buffer views copy addresses. Use `*T`, `&value`, and `*pointer` for
shared access; `*[]T` points to a dynamic array while `[]*T` holds pointers.
For a sized pointee, `p + n`, `n + p`, and `p - n` count elements. Pointer
updates use `+=`, `-=`, `++`, and `--`. Subtract identical pointer types into
one array to get an `int` element difference. Pointer arithmetic has no bounds
checks. `ip: *int = 5;` and `ip := 5->(*int);` both initialize the
pointer to address `0x5`. Use an explicit cast for integer addresses in
reassignments and function arguments, as in `ip = 5->(*int)` or `f(5->(*int))`.
An addressable fixed buffer casts to its storage address (`st: buffer<i8, 256>; a := st->int;`
or `st->(*int)`), and an integer address casts directly to a pointer or unsized
view (`(a + 19)->(buffer<i8>)`); for a sized view cast through a pointer or
unsized buffer first (`(a + 48)->(*i8)->(buffer<i8, 4>)`).
Fixed `buffer<T, N>` parameters borrow addressable mutable caller storage
(non-addressable rvalues—including packed fields of temporary records such as
`P{}.buf` or `makeP().buf`—and map entries copy into an aligned call-scoped
temporary; addressable read-only fixed buffers and unaddressable packed fields
of addressable records are rejected; `len(b)` is rejected directly on a
`buffer<T, N>` parameter). A defined type
over a fixed buffer (`type MyBuf buffer<T, N>;`) is an ordinary value-copy type
(never borrows, `len(m)` works on parameters, rejected as `extern`/`extern func`
parameters/results, C variadic args, and `@abi("transparent")` fields).
Runtime `buffer<T, n>` allocations (`x: buffer<T, n>;`, or bodyless
`buffer<T, n>` expressions—which always produce a runtime-sized view even if
`n` is constant; use `buffer<T, N>{}` for fixed) and `buffer<T>{…}` literals
evaluated inside a function body (including function literals) allocate
block-scoped stack storage (live until block exit, or function exit with
`defer`; repeated evaluations in a loop do not invalidate earlier live views in
the same block). A `buffer<T>{…}` literal evaluated directly in a package-level
global initializer has process-lifetime storage instead. Both bodyless
`buffer<T, n>` allocations and unsized buffer literals (`buffer<T>{…}` or
untyped `{…}` with an unsized-buffer destination) are rejected when evaluated
directly in an enum fixed-variant payload expression—even for an enum declared
inside a function body (though allowed inside a nested function literal). Runtime `n == 0` is
permitted (unlike constant `buffer<T, 0>`); negative `n` traps. Runtime-sized
buffers cannot have `&` taken or be captured by closures; binding/reassignment
aliases storage and adopts the source's length. Returning a stack buffer as an
unsized view, or assigning a stack buffer view to an outer-scope local or
global, emits a compiler warning (casting to `*T` or returning `&buf` on a
fixed/unsized buffer does not).
`new(T)` returns an explicitly managed `*T` initialized to `zero(T)`;
`free(pointer)` releases owned contents and the allocation, without following
pointer fields. Calling `free(&local)` or `free(&global)` is a compile error.
`free(p)` leaves the pointer value intact and invalidates all aliases to that
allocation; the compiler does not track freed raw pointers, so accessing a
released allocation or freeing twice is undefined behavior. Pointer scope exit
never frees the pointee. `free(items)` can release dynamic storage early;
recreate it before further use.

Raw pointers (`*T` and `*void`) and unsized buffers (`buffer<T>`) are
**non-nullable**: `null` cannot be assigned to or compared with them. An
uninitialized pointer or `zero(*T)` is address `0x0`, which is a valid machine
address on flat-memory targets and corresponds directly to C `NULL`. Use
`Optional<*T>` (or `Optional<buffer<T>>`) when a pointer may be absent. `null`
is only for interfaces, `any`, `Optional<T>`, and unions, and `p := null`
cannot infer a type.
Strings compare byte contents with `==`/`!=` and support unsigned-byte
lexicographic ordering with `<`, `<=`, `>`, and `>=`. String-to-`[]i8` conversions copy.
String `.data` always borrows a `buffer<const i8>`. Pass it only to fixed
read-only C parameters. Keep the source alive through the call, including
deferred calls. Add `"\0"` explicitly for C strings. For writable buffers or
C variadic extras use an explicit mutable byte array, terminated if needed.

`==` and `!=` are available for every generic type parameter, including an
unconstrained `T`; no comparability constraint is required. Operands still follow
the language's type-compatibility and pointer/null rules.

Aggregate equality helpers pass borrowed snapshots by pointer, avoiding native
aggregate argument packing differences across targets.
Struct equality recursively compares stored fields, ignoring padding. Arrays
compare lengths and then elements recursively, including nested arrays and
structs. Capacity and allocation address do not affect array equality. Fixed,
runtime-sized, and dynamic arrays can compare when their element types match;
different lengths compare unequal. Fixed raw buffers compare their elements;
raw buffer pointer views and typed pointers compare addresses, without following
pointees. Enum value equality compares both the tag and the active payload;
comparison with a variant selector, such as `event == Event.Key`, tests only
the tag. Function values compare identity: a closure equals its copies
(escaping copies included); separately created closures never compare equal,
even after one is released, and a named function equals itself.

Boxed `any` and interface values dispatch equality using their concrete types.
Matching concrete types compare by the rules above; different types compare
unequal, except primitive numeric values retain the usual numeric conversions.
Two `any` values containing explicit `null` compare equal.
Floating-point equality is numeric even inside aggregates: positive and negative
zero are equal, and NaN is unequal to itself. Both operands are evaluated once,
left to right; the left value is preserved if the right expression mutates it.

Strings support all six comparisons: `==`, `!=`, `<`, `<=`, `>`, and `>=`.
Ordering is lexicographic over unsigned byte values, includes embedded NUL bytes,
and puts a shorter equal prefix first. It is case-sensitive and does not perform
locale collation or Unicode normalization. String constraints, including
`T string`, support ordering. An unconstrained `T` promises equality but does not
promise ordering or arithmetic.

```ocean
func indexOf<T>(data array<T>, value T) int {
    for (i := 0; i < len(data); i++) {
        if (data[i] == value) return i;
    }
    return -1;
}

struct Person { name string; age int; }

func main() int {
    people := [2]Person{{"Ada", 36}, {"Lin", 28}};
    if (indexOf<Person>(people, Person{"Lin", 28}) != 1) return 1;
    if (!("apple" < "banana" && "a" < "aa")) return 2;
    return 0;
}
```

Struct operator overloading is not supported. Use named receiver methods for
custom struct operations.

### Maps

`map[K]V` is a built-in hash map from keys of type `K` to values of type `V`.
Use `map[string]int{"Ocean": 1}` or a contextual initializer such as
`counts: map[string]int = {"Ocean": 1};`. A declaration without an initializer,
`zero(map[K]V)`, and `make(map[K]V)` create an empty map.

```ocean
counts := map[string]int{"Ocean": 1};
counts["Ocean"] += 1;
counts["compiler"] = 3;
value, present := counts["missing"]; // 0, false; reading does not insert
size := len(counts);                  // 2
for (key, value := range counts) {
    // key is string, value is int; iteration order is unspecified
}
names := counts.keys();               // []string, unspecified order
totals := counts.values();            // []int, same order as keys()
delete(counts, "compiler");           // missing keys are harmless
```

A single-value read such as `value := counts[key]` panics if the key is absent.
Use `value, present := counts[key]` for a checked read: it returns the value
type's zero value and `false` when absent, or the stored value and `true` when
present. The boolean reports success. Neither form inserts an entry.
Indexed assignment inserts or replaces an entry. `len` counts entries. Range
loops bind keys, or keys and values, from a snapshot of the map. `keys()` and
`values()` return independent dynamic-array copies (`[]K`, `[]V`; `mixed` when
that side is an interface) whose orders match for an unmodified map. Map entries
cannot have their addresses taken, since insertion may move buckets.

Interfaces, including `any`, can be keys, values, or both. Maps always permit
mixed concrete types independently on each interface side; there is no
homogeneous-map mode and no `mixed` modifier. Every entry must satisfy its key
and value interface constraints; boxed values receive runtime checks.

```ocean
items := map[any]any{1: "one", "two": 2, true: false};
items["three"] = true;
```

Keys use Ocean equality: strings and aggregates compare contents, pointers
compare addresses, and boxed primitive numbers compare by exact value.
Keys `1` and `1.0` refer to the same entry in `map[any]V`. A boxed integer
and float compare equal only when the float represents that exact integer.
Positive and negative floating zero are equal; NaN keys are unequal to themselves.
Copies of maps own independent keys and values recursively. Maps compare equal
when they have the same entries, regardless of insertion order or capacity.
Mutable map types require identical key and value types; map conversion does
not implicitly widen an existing concrete map to an interface map.

Type modifiers are prefixes: `map[string][]int` maps strings to dynamic arrays,
`map[string]*int` maps strings to pointers, and `[]map[string]int` is a dynamic
array of maps. Maps support normal
parameters, results, struct fields, explicit generics, and boxed type assertions.
Map storage is managed automatically and has no public `.data` or capacity API.
Updating an existing key reuses its bucket without growing or rehashing the table,
including at the load threshold. Growth is reserved for inserting new keys.
No standard-library import or build/module configuration change is required.


## User types and generics

Generic parameters and arguments use only angle brackets: `func identity<T>(x T) T`
and `identity<int>(42)`. Square brackets denote indexing, slicing, array dimensions,
or map key types; `vars[v.name]` is a map lookup, never generic specialization.

Interface values, including `any`, are nullable. Uninitialized interfaces and
`zero(InterfaceType)` equal `null`; assign, pass, or return `null` where an
interface is expected. Check with `iface == null` or `iface != null`. Calling a
method on a null interface panics and supports ordinary `defer`/`recover`.

Interfaces contain either method signatures or one type list; the two forms
cannot be mixed. Method receivers are implied, parameter names are optional,
and methods can declare their own constrained type parameters:

```ocean
interface Arithmetic {
    func add(int) int;
    func subtract(other int) int;
    func multiply<T int | float>(T) float;
}
interface Number { int | float }
interface Integer { ~int }
func add<T int | float>(x, y T) T { return x + y; }
func sum(x, y int | float) int | float { return x + y; }
```

The `func` keyword is optional for interface method signatures. Type-list
interfaces allow an optional final semicolon. `int | float` matches exactly
those types (including aliases); a distinct `type ID int` requires `~int` to
match its underlying representation. `~int` does not include narrower types
such as `i8` or `i32`. Type lists also work directly in parameter lists and as
generic constraints. Smaller numeric value arguments can widen to an accepted
parameter type, for example an `i8` argument to `multiply<int>`. This does not
make `i8` satisfy an exact `int | float` generic type constraint.

Equality (`==` and `!=`) is available for every generic type parameter, including
unconstrained `T`. Other operators in generic or interface bodies must be valid
for every possible operand type, even if the function is unused. `int | float` permits arithmetic
and numeric comparisons; integer-only operators require integer-only lists.
An unconstrained `any` parameter does not promise arithmetic. Operands sharing
a generic parameter have the same concrete type; ordinary interface parameters
can hold different listed types, so their operations must support all pairs.
Named type-list parameters use boxed runtime dispatch; generic calls specialize
normally. Generic interface method implementations must match the required
signature and constraints, independently of parameter names. Generic methods
still require explicit type arguments at calls. Calls through a boxed method
interface dispatch to its concrete receiver, including generic methods with explicit
type arguments, variadic methods, embedded methods, and deferred calls.

Interface operator requirements (`self * T`) and signed membership prefixes
(`-Type`, `+Type`, `=Type`) are no longer part of the language. Use type lists
for supported operations and named methods for custom struct behavior.


```ocean
struct Box<T> { value T; }
func identity<T>(value T) T { return value; }
func (b *Box<T>) Set(value T) { b.value = value; }
func (b Box<T>) Pair<U>(other U) (T, U) { return b.value, other; }
struct Matrix(height, width int) { data [width][height]int; }
type UserID int;                 // distinct identity
type ID = UserID;                // alias, same identity
```

Generic arguments use `<...>`; supply explicit function/method arguments unless
all omitted trailing parameters have defaults: `identity<int>(42)`,
`box.Pair<bool>(true)`. Type inference from call arguments is unsupported.
Each generic constraint applies **only to the immediately preceding parameter**
(`<T, U G>` constrains only `U`; write `<T G, U G>` to constrain both), and
missing constraints default to `any`. Trailing type parameters may declare
defaults (`struct Pair<T, U = T>`, `func identity<T = int>(x T) T`), which may
refer only to earlier parameters; omitting trailing arguments (or the entire
argument list when all parameters have defaults) substitutes those defaults
left to right (`Pair<int>` is `Pair<int, int>`, `identity(1)` uses `int`).
Receiver type parameters bind fresh names for every position (including
defaulted ones) from the struct or enum. Value receivers copy; pointer receivers borrow addressable
values automatically. Struct value parameters are immutable fields preceding
ordinary fields, initialized once in literals such as `Matrix{2, 3}`.

A defined type needs explicit casts to/from its underlying type; aliases do not.
Boxing a defined type in `any` preserves its concrete type identity.
If `x` is `any`, `z := (x = y)` gives `z` the boxed value stored in `x`.
Generic constraints include interfaces, unions, `~T` underlying types, and struct
families (`Box` versus `Box<int>`). Boxed `any` values support type assertions
and type switches. `value.(T)` traps on a mismatch; the two-binding form
`msg, ok := value.(string);` yields the zero value and `false` instead (also in
`=` assignments and `if (s, ok := value.(string); ok)` initializers). `mixed []any` allows heterogeneous elements; ordinary
interface arrays require one concrete element type. Interface method calls
dispatch to the boxed concrete receiver.

Interface calls preserve value receivers as snapshots and pointer receivers as
borrowed pointers. A concrete value only satisfies a pointer-method requirement
when boxed as a pointer. An interface with no concrete implementation traps on
method invocation. `any` has no callable methods; assert a method interface or a
concrete type first. Module/package resolution, build commands, standard-library
requirements, and native linking dependencies are unchanged by method dispatch.

```ocean
enum WebEvent {
    Click { x, y int },
    Resize(int, int, int),
    Key(int),
    Close,
}

func describe(e WebEvent) string {
    return match (e) {
        .Click{x, y} => io.Sprint("click ", x, ",", y),
        .Resize(w, h, _) => io.Sprint("resize ", w, "x", h),
        .Key(code) => io.Sprint("key ", code),
        .Close => "close",
    };
}

func handle(e WebEvent) Optional<int> {
    if (e.Close()) return .none;                    // unit variant -> bool
    if (c := e.Click()) return c.x + c.y;           // conditional unpack
    if (w, h, _ := e.Resize(); h > 0) return w * h; // conditional unpack + guard
    code := try e.Key();                            // early return .none on mismatch
    return code;
}
```

Enums are nominal tagged variants, not integers. They support unit, tuple,
record (`Click { x, y int }`), and fixed payload variants. Payloads are
immutable. Generic constructors take explicit type arguments unless a known
expected type provides the specialization (e.g., `return Result.value(42);` or
leading-dot contextual variants `.Red`, `.Key(65)`, `.Click{x: 1, y: 2}`).
Contextual `.Variant` lookup works anywhere a concrete enum type is statically
known (typed initializers, assignments, parameters, returns, `match` subjects,
`switch` cases, and `==`/`!=` with a typed enum sibling); in an `Optional<E>`
destination, a leading dot selects from `Optional` itself (write `E.V` or
`.value(.V)`, not bare `.V`).

- **Variant extraction calls (`e.V()`):** For any value `e` whose type (after
  alias resolution and automatic `*T`/`*const T` pointer dereference) is a
  statically known enum `E` and any visible variant `V`:
  - Unit variant `e.V()` returns `bool` (`true` iff `e` holds `V`; never panics).
  - Single-field tuple or fixed variant returns a copy of the payload `T`.
  - Multi-field tuple variant returns a multi-value `(T1, ..., TN)` usable in
    multi-value declarations (`w, h, _ := e.Resize()`), simultaneous
    assignments, multi-value returns, or call forwarding `g(e.Resize())`.
  - Record variant returns an immutable copy of the payload record (`c := e.Click(); c.x`).
  - Calling a non-unit `e.V()` directly when `e` holds another variant raises a
    caller-attributed recoverable panic (runs defers / `recover()`, and
    participates in `forward panic`). `defer e.V();` copies `e` at registration.
  - Variant extraction calls are not methods and do not satisfy interfaces
    (built-in `Result<V, E>.error()` is a real method that also participates as
    a variant extraction call in `if`, `for`, and `try`).
- **Conditional unpacking (`if` / `for`):** `if (v := e.V())`,
  `if (w, h, _ := e.V(); guard)`, `for (v := e.V())`, and
  `for (w, h, _ := e.V(); guard)` test the tag without panicking. Bindings are
  scoped only to the optional `; guard` and true/loop body (never to `else`),
  and `for` allocates fresh per-iteration storage. Unit variants use
  `if (e.Close())` / `for (e.Close())` directly (`if (b := e.Close())` without
  a guard is an error). Parenthesizing the call (`(e.V())`) disables conditional
  unpacking and evaluates `e.V()` as an ordinary panicking extraction.
- **`match` statements and expressions:** Use `match` (not enum type switches)
  to dispatch on variants. Patterns support unit `.Close`, tuple `.Resize(w, h, _)`,
  record `.Click{cx = x, y}` (subset of fields, no `_`), fixed `.One(v)`,
  alternatives `.Down(x, _) | .Up(x, _)`, and `_ =>` (or legacy `EnumName =>`)
  defaults. `match` statements warn on incomplete coverage; `match` expressions
  (comma-separated `Pattern => Expr` arms) require exhaustive coverage. An enum
  with `@private` variants is non-exhaustive in external packages without a
  default arm.
- **Methods:** Enums support value and pointer receiver methods, including
  generic receivers (`func (r Result<V, E>) unwrap() V`). Method names cannot
  collide with variant names or named payload fields (except built-in
  `Result.error()`). Methods are called on values; `E.m(v)` is invalid.

`reflect.IsEnum(value any)` identifies enum values, including generic enums,
`Optional<T>`, and `Result<T>`. `reflect.EnumVariant(value any)` returns the
qualified declaration name such as `Event.Key` (without generic arguments), or
an empty string for a non-enum. Pointers are not dereferenced.
`reflect.Fields` returns `[]reflect.Field` (each carrying `Name`, `Value`, and
`Exported bool`, including `@private` struct fields with `Exported: false`) and
also snapshots the active enum payload: record fields keep
their names, tuple entries have empty names, fixed payloads return one unnamed
field, and unit variants return no fields. The same deep-copy rules apply.
`reflect.IsStruct` returns false for enum values.

`io.Print`, `io.Println`, `io.Sprint`, and formatted output use this reflection
to print enums recursively: `Event.Load`, `Event.Key(65)`, and
`Event.Click(x: 2, y: 3)`. Fixed payloads print as `Number.One(1)`.

`reflect.VarIntegerDecimal(value)` returns exact decimal text for boxed
`varint(n)` and `varuint(n)` values, including named types, or an empty string
for other types. The `io` print and format functions use it automatically.

## Native calls and current limits

```ocean
extern i32 puts(buffer<const i8> text);
extern i32 printf(buffer<const i8> format, ...);
func hello() { extern.puts("Hello, Ocean!\0".data); }
```

Extern declarations use return-type-first and parameter-type-first syntax,
end with `;`, and are called as `extern.name(...)` from any file of the
package (redeclarations must agree). `@export extern i32 abs(i32 x);` also lets
other packages use it as `pkg.abs(...)` (and `@export extern i32 opterr;` as
`pkg.opterr`). `@symbol("...")` binds an exact assembler-level C symbol name
(verbatim, without adding the target's leading `_` prefix on macOS; e.g.
`@symbol("_stat$INODE64")`). `@callconv("...")` selects a calling convention
(default `"c"`; on 64-bit targets `"stdcall"`, `"cdecl"`, `"fastcall"`, and
`"thiscall"` normalize to `"c"`; unsupported names are errors; variadic
externs must use `"c"`). Match the host C ABI: use `i32` for typical C `int`, raw buffers for C
strings, and explicit NUL terminators when required. Ocean collection headers
are not C pointers; pass `.data`. A string's `.data` is always `buffer<const i8>`
and borrows `len(s)` bytes directly without copying or adding a NUL terminator
even when passed to an `extern` call—append `"\0"` explicitly (`(s + "\0").data`)
for C APIs expecting NUL-terminated strings. Use `*void` for C void pointers; conversion
back to a typed pointer requires a cast. C variadic forwarding uses libffi;
manually linking saved IR/objects using it requires `-lffi`.

C-compatible structs pass and return by value, lowered exactly as the target's
C compiler passes the same struct (registers, stack, or pointer to a copy);
on AArch64 Linux, field-level `@align(16)` vs record-level `@align(16)` are
classified distinctly to match Clang.
Every field must be `bool`, a float, an 8/16/32/64/128-bit integer, a pointer, an
unsized `buffer<T>`, a `buffer<T, N>` (or defined type over one) of those (C's
`T[N]`; Ocean `[N]T` has a header and is rejected), or another such struct or
union (C-compatible unions pass by value too), with `@pack`, `@align(n)`,
`@abi("vector"|"transparent")`, and blank `_` padding as C's
attributes and padding. Bitfields, empty structs, value-parameter structs,
`f80`/`f128` fields on targets without those C types, strings, dynamic arrays,
maps, interfaces, functions, and enums are rejected with the offending field
named; pass a pointer instead.
Variadic externs may take and return structs, as C passes them (on Windows
ARM64, `@abi("vector")` structs are rejected as C variadic arguments). A fixed
buffer `buffer<T, N>` passed directly as a C variadic argument passes a `T *`
pointer under the same borrowing/temporary-copy/const/packed rules as a
`buffer<T, N>` parameter (while a boxed `any`/union/array-spread `buffer<T, N>`
always passes a call-scoped copy); a defined type over a fixed buffer (`MyBuf`)
is rejected statically (and panics if encountered at run time in `any`/spread).
A call that expands its arguments at run time (an `any` extra, or `xs...`) goes
through libffi, which cannot pass a struct with `@pack`, `@align(n)`,
`@abi(...)`, or blank padding off natural offsets, a union, an empty struct, or
a 16-bit float, `f80`, or `f128` field: such a call panics; pass a pointer for
these structs there.

C global variables are declared `extern T name;` and used as `extern.name`
(read, assign, `&extern.name`). Active `extern` global variables are compile
errors when targeting WebAssembly:

```ocean
extern i32 opterr;
extern *void stdout;          // glibc; macOS names it __stdoutp
extern extern func(i32) i32 hook;
func quiet() { extern.opterr = 0; }
```

`@thread_local extern T name;` declares a C thread-local variable (each thread
reads and writes its own). `errno` is a macro, not a variable: `ocean cgen`
translates it as an accessor (`Errno_ptr()`).

```ocean
struct DivT { quot, rem i32; }
extern DivT div(i32 numerator, i32 denominator);
func split() int { d := extern.div(17, 5); return d.quot->int; } // 3
```

### Generating bindings: `ocean cgen`

`ocean cgen -o zlib/zlib.oc zlib.h` translates C headers into checked-in Ocean
source using Clang: structs, typedef aliases, enum and constant-macro
variables, and `@export extern` declarations (no wrappers).

```ocean
// generated
Z_OK: const i32 = 0;
@export extern i32 compress2(buffer<u8> dest, *u64 destLen, buffer<u8> source, u64 sourceLen, i32 level);
```

Put the output in its own package and add `link z` to `ocean.mod`; other
packages call C functions and use C globals under their C names
(`zlib.compress2(...)`). Type and constant names are capitalized to export
them (`--raw` keeps all C names and exports nothing). Options: `-p package`, `-I dir`, `-D name=value`, and
`--targets x86_64-linux,aarch64-macos` (or `native`, `all`, or `installed`
for the targets whose headers are available), which writes
shared declarations once and `@target(...)` blocks for the differences (each
non-host target needs its headers: `ocean target <name>` or `OCEAN_SYSROOT`). Declarations
come from the named headers, plus their directory for header paths and for
names like `SDL2/SDL.h`. C unions become Ocean unions (anonymous members get
named types like `Outer_member` when opaque); packed and aligned fields and
records get `@pack` and `@align(n)`; bitfield records get packed bitfields checked against Clang's layout; function pointers become `extern func` types (or
`*void` if variadic); globals become `@export extern T name;`
(`cstdio.stdout`, skipped on Wasm); `const T *` becomes `*const T` (`const char *` is
`buffer<const i8>`); `long double` becomes `f80` on x86-64, `f128` on AArch64
Linux, RISC-V and wasm, and `f64` on ARM64 Windows and macOS; `_Complex`
types become `complex<T>`; C names that are Ocean keywords get a `_` suffix
and a `@symbol("...")` attribute.

### Exporting functions to C: `extern func`

Ocean function symbols are mangled (`ocean.__pkg0_funcName`). To define a
function C can call, write `extern func`: an ordinary Ocean body whose LLVM and
object-file symbol is its declared name (or verbatim `@symbol("...")` name),
using the C calling convention (or `@callconv("...")`). The `extern func`
itself is the C entry point (no extra wrapper is generated), so write it as the
thin C-facing layer.

```ocean
extern func exported(arg i32) float {
    return arg->float / 2;
}
```

- Use it to give a library (non-`main` root package) its C entry points, or to
  export symbols from an executable that C code linked into it calls by name. A
  C caller just declares `double exported(int);` and links the object;
  `ocean build --header lib.h` (or `-h lib.h`) writes those declarations, with
  the structs they pass (including `@pack`, `@align(n)`, `@abi("vector")`,
  `@abi("transparent")`, `@callconv`, and `@symbol`), to a C header.
- `&extern.f` is its C function pointer, typed `extern func(...)` with its
  signature and calling convention (decaying any `buffer<T, N>` parameter of an
  `extern` declaration to `buffer<T>`; assignable to `*void` and `*const void`),
  for C callbacks such as a `qsort` comparator or `pthread_create` start
  routine (it also works on a file's `extern` declaration). Callbacks may run
  on threads C created; `threads` APIs needing the current thread ID panic there.
- `[@callconv("...")] extern func(P) R` is a C function pointer type: no
  environment, foreign calling convention (default `"c"`), non-nullable (zero
  value is `0x0`; use `Optional<extern func(P) R>` if nullable). Call it like a
  function (`f(x)`; calling `0x0` panics), store it in C structs and globals,
  receive it from C, and convert to/from `*void` or pointers with `->`. Write a
  void result as `void` (or omit it):
  `extern void atexit(extern func() void fn);`. Not variadic, not deferrable
  directly, distinct from closure `func` types.

```ocean
extern void qsort(*void base, u64 count, u64 size, extern func(*void, *void) i32 compare);
extern func byValue(a *void, b *void) i32 {
    x := *(a -> (*i32)); y := *(b -> (*i32));
    return x < y ? -1 : (x > y ? 1 : 0);
}
// extern.qsort(xs -> (*void), 5, 4, &extern.byValue);
```
- Call an `extern func` only as `extern.name(...)`, even in its own package
  (no `extern` declaration needed there): `extern.exported(4)`. A bare
  `exported(4)` or `f := exported` is an error, so every C-convention call is
  explicit. `defer extern.exported(4);` works.
- `extern func`s are **not visible to other packages**, even when
  capitalized, unless declared `@export extern func name(...)`: then other
  packages call it as `pkg.name(...)`. Otherwise another package can only
  reach one through a matching `extern float exported(i32 arg);` declaration.
- Only C ABI scalars and C-compatible structs (above) cross the boundary:
  `bool`, floats, 8/16/32/64/128-bit integers, pointers (`*void`, `*T`),
  `extern func` types, unsized `buffer<T>` (a C pointer), and structs of those.
  At most one result; no methods, generics, or variadics. Strings, arrays,
  sized buffers (and defined types over them), maps, other structs, enums, and
  interfaces are rejected; pass `.data` or pointers.
- Names are program-wide C symbols. The checker rejects duplicates, `main`,
  `init`, `oc_*`/`ocean_*`, C-reserved `__x`/`_X` names, and any C function the
  compiler, LLVM, or runtime use (`exit`, `memcpy`, `malloc`, `free`, `getenv`,
  `write`, `pthread_*`, ...) or that a used standard package declares. Clashes
  with other linked C code are not detected: a duplicate in another object is a
  link error, and a same-named shared-library function (libc) is silently
  replaced for the whole program, so pick distinctive, prefixed names.
- Allowed in `*_test.oc` files, but never as a test: marking an `extern func`
  with `@test` is a compile error (tests are ordinary `func`s).
- A library with `extern func`s initializes its globals from a load-time
  constructor, and each extern func also initializes the library on its first
  call, so C constructors may call into Ocean. On WebAssembly they are also
  module exports.
- Library limits when called from C: `os.Args()` holds the host's command
  line (empty on Wasm); `threads.Return()` on the C main thread exits the process; the constructor's thread is the
  threads runtime's main thread. Each library carries a private runtime (its
  only global symbols are its extern funcs, using `llvm-link` and `opt`), so
  several Ocean libraries link into one C program. A dynamically linked executable's
  extern funcs are in its dynamic symbol table, so `dlsym` finds them.

Idiomatic style: keep the behavior in a normal Ocean function (usable from
other packages and tests) and make the `extern func` a thin wrapper that only
adapts it to C:

```ocean
func Behavior(x, y i32) i32 { // can be used by other packages and such
    return x + y;
}

extern func wrapBehavior(x, y i32) i32 {
    return Behavior(x, y);
}

extern func double(x i32) i32 {
    return Behavior(x, x);
}
```

Do not assume Go or C features exist merely because syntax looks familiar.
Current unsupported backend features include bound method values. Generic function values require explicit type arguments.
Parameterized array-field layout and dynamic array ABI are compiler-specific;
do not rely on their layout at native boundaries. Validate unfamiliar features
with a minimal package and the target compiler before building on them.

## Inline assembly

Inside a function, write `asm architecture[/platform] { assembly }`. The
architecture is required: `x86_64`, `aarch64`, `armv7a`, `riscv64`, or `wasm`. An optional `/linux`,
`/macos`, `/windows`, `/none`, or `/vexv5` restricts the block to that target platform.
`js` is not a valid assembly platform selector: use `asm wasm { ... }`
without `/js`, since the JavaScript target always uses Wasm. Wasm blocks
currently accept raw instructions only, without `${variable}` operands. Braces are
required; a trailing semicolon is optional. Unknown selectors are errors.

```ocean
func main() {
    asm x86_64/linux {
        mov rax, 39
        syscall
    }
    asm aarch64 {
        nop
    }
}
```

Ocean builds for the host through Clang by default; `--target=wasm32-unknown-unknown`
(or `--target=wasm-js`; `OCOS=js OCARCH=wasm` is deprecated and removed in v0.11)
selects WebAssembly. Nonmatching blocks are omitted without assembling their
bodies; assembly selectors do not change the build target.
Every matching block executes in source order. x86-64 uses Intel syntax;
AArch64, ARMv7-A, and RISC-V use their standard LLVM assembler syntax. Bodies are raw
assembly, including newlines, directives, and literal `$` characters, with balanced
braces outside quoted strings and comments. Use `#` line comments on x86-64 and
RISC-V, `@` on ARMv7-A, and `//` on AArch64 and ARMv7-A; `/* ... */` comments are also recognized.
Put assembly instructions on separate lines for portability. Darwin AArch64
treats `;` as a comment marker: later instructions on the same line are ignored.
The installer uses separate ARM64 instruction lines so target detection works
on macOS as well as Linux and Windows.

Use `${name}` outside assembly strings/comments to read or write a mutable
scalar variable or pointer. Each placeholder is a memory operand, not its value
or an address register; use an instruction of the variable's storage width.
Initialize variables before the block. Operand limits differ by architecture:

| Architecture | Distinct operand names per block |
| --- | --- |
| `x86_64` | No compiler-imposed count limit; more than four are supported |
| `aarch64` | At most four |
| `riscv64` | At most four |

AArch64 and RISC-V currently reserve registers to address operands, which limits
how many distinct variables a block can reference. x86-64 can address stack
variables directly and does not have this four-operand restriction. Repeated
references to `${name}` share one operand: reading and then writing `${value}`
counts as one distinct variable, regardless of architecture. Collections,
structs, constants, and arbitrary Ocean expressions are not operands.

```ocean
value := 7;
asm x86_64 {
    mov rax, ${value}
    add rax, 3
    mov ${value}, rax
}
// value is now 10 on x86-64.
```

Ordinary integer and vector/floating-point registers are conservatively
clobbered, with read/write effects for operands, a memory barrier, and condition
codes where applicable. Preserve frame pointers, reserved registers, and special
machine state: x86-64 `rbp`; AArch64 `x18`/`x29`; RISC-V `gp`/`tp`/`s0`.
When operands are present, also preserve AArch64 `x9`–`x15` and RISC-V
`t3`–`t6`: the compiler uses them to address operands. Native calls may overwrite
these address registers, so save and restore them around calls.

Blocks enter with an aligned stack. Functions containing matching asm use no
red zone and are not inlined. Stack use and native calls must follow the platform
ABI, restore the stack pointer exactly, preserve operand-address registers, and
provide any required call space. Access operands before changing the stack and
after restoring it. Do not return, branch out of the block, or unwind through
it. Numeric local labels avoid collisions when blocks are repeated.
RISC-V blocks run in small non-inlined helpers with named scalar slots passed
by address. This avoids register-spill failures and crashes in callers with large
frames or stack save/restore. The helpers stay with their owning native package
so cached and uncached builds preserve the same read/write operand behavior.

Instructions must be supported by the selected Clang target; there is no
CPU-feature selection. Native `check`/build reports assembler errors through
Clang; `--emit-llvm` alone does not assemble instructions.

The standard-library `io` package has no `extern` declarations. Output uses
assembly system calls on Linux (x86-64, AArch64, RISC-V64) and macOS (x86-64,
AArch64). Windows x86-64/AArch64 assembly calls `GetStdHandle` and `WriteFile`;
native Windows executable links include `kernel32` (use `-lkernel32` when linking
saved IR manually). Other architecture/platform combinations report unsupported
output. Writes handle partial results and retry Unix interruptions; other output
failures return error Results. Float formatting is portable Ocean code with exact binary64
conversion and round-to-nearest, ties-to-even, independent of the C locale.
Default printed floats retain two decimal places. Mutable `[]i8` values print as
comma-separated decimal bytes, for example `[1, 5, 3]`; strings print as text.
Use `bytes -> string` to print byte contents as text. Concrete `string` and
`[]i8` type-switch cases are distinct, including inside nested collection types.
Compiler runtime and boxed values still use native libraries/libffi; this does
not make executables freestanding.

## Input scanning and files

Recoverable standard-library I/O failures return `Result<T>`. Use `.unwrap()` to
panic on an error, or inspect the error variant to recover. `Close()` and
`Setpos()` return no value and panic on failure; neither returns `Result<unit>`.

`os.Stdin()`, `os.Stdout()`, and `os.Stderr()` return `Result<os.File>`.
Stdin is readable; stdout and stderr are writable and cannot be scanned.
`os.Open(path string, mode os.FileMode)` also returns `Result<os.File>`.
Modes are `Read`, `Write` (create/truncate), `ReadWrite` (create without
truncating), `Append`, and `ReadAppend`. Binary counterparts are `Binary`
(read-only), `BinaryWrite`, `BinaryReadWrite`, `BinaryAppend`, and
`BinaryReadAppend`. `io.NewScanner(file)` panics for binary, closed, or
nonreadable files. Copies share native cursor, close state and EOF state.

```oc
package main;

import "io";
import "os";

func main() {
    file := os.Open("input.txt", os.FileMode.Read).unwrap();
    scanner := io.NewScanner(file);
    line := scanner.Scanln().unwrap();
    io.Println(line).unwrap();
    file.Close();
}
```

`io.Scan()` and `io.Scanln()` return `Result<string>` using a shared stdin
scanner. Scanner `Scan()`, `Scanln()`, and `Scanc(delimiter i8)` likewise return
`Result<string>`. They consume the delimiter and return an empty string when it
is immediately encountered. Scan stops at ASCII whitespace; Scanln stops at
newline or EOF; a preceding CR is retained. Scanc stops at the requested
byte or EOF. EOF is a successful result, including an empty string.

`scanner.Scann(n)` returns `Result<io.ScanResult>`, with `Bytes []i8` and
`End bool` fields. It reads up to n bytes; End is true when EOF prevents filling
the request. Unlike File.Readn, the scanner buffer contains only bytes read.
Zero reads succeed without consuming input; negative sizes panic.
`HasNext()`, `HasNextln()`, and `HasNextc(delimiter)` return `Result<bool>`.
They inspect buffered input and check OS readiness without waiting for more
input, returning true for a complete delimited segment or remaining EOF data.
Readiness errors return errors rather than false. Readiness is a snapshot;
another reader can consume data before a subsequent scan.

## Byte reads, binary files, and file positions

| File method | Return value and behavior |
| --- | --- |
| `Read()` | `Result<int>`: unsigned byte 0–255, or -1 at EOF |
| `Readn(n)` | `Result<os.ReadResult>`: `Bytes array<i8>` of length n, `End bool` for early EOF; unused bytes are zero-filled |
| `Readend()` | `Result<[]i8>`: current position through EOF, advances cursor |
| `Readall()` | `Result<[]i8>`: entire file, preserves cursor and previous EOF state |
| `Readchunk(n)` | `Result<[]i8>`: up to n bytes; successful empty buffer at EOF |
| `Size()` | `Result<int>`: size in bytes, requires a seekable file |
| `PollRead()` | `Result<int>`: OS readiness information without blocking |
| `Write(text)` | `Result<int>`: number of bytes written |
| `Close()` | Closes the shared file; repeated close succeeds; native failure panics |
| `Setpos(position)` | Sets next byte offset from 0 through size inclusive; bounds and native failures panic |

```oc
file := os.Open("data.bin", os.FileMode.Binary).unwrap();
read := file.Readn(16).unwrap();
bytes := read.Bytes;
shortRead := read.End;
file.Setpos(0);
wholeFile := file.Readall().unwrap();
file.Close();
```

Read, Readn and Readend advance the shared position. Readall attempts to restore
the cursor even after a read failure; restoration failure returns an error and
invalidates buffered scanner state. Setpos also invalidates scanner buffers.
Another Read after EOF has already been reported panics. Negative sizes panic.
Ordinary access errors, closed files and native I/O errors return error Results,
not EOF. Failed operations can have consumed bytes or written part of the output.
Close failures are not retried because the OS may already have released the handle.

`File.IsOpen()`, `CanRead()`, `CanWrite()`, and `IsBinary()` return bool.
`os.FromDescriptor(fd, readable, writable)` adopts a native descriptor as a text
stream; negative descriptors panic. `File.NativeHandle()` returns the native
handle and panics when closed. Keep one scanner per stream and avoid mixing its
buffered reads with direct reads or writes.

`io.Print`, `Println`, `Printf`, and `Printfln` return `Result<int>` containing
the emitted byte count, including a newline where applicable. `io.Sprintf`
returns `Result<string>` and reports argument-count mismatches as errors.
`io.Sprint` remains a plain string conversion. Unix writes retry interruptions;
other native output failures return errors.

## Built-in Optional

`Optional<T>` needs no imports or standard-library files. It is an enum with
`Optional<T>.none` (variant 0) carrying no payload and `Optional<T>.value(value)`
carrying one `T`. `none` equals `null`; assigning `null` to an optional selects
`none`. Uninitialized optionals and `zero(Optional<T>)` are `none`.
`Optional<*int>.value(zero(*int))` and `Optional<any>.value(null)` are still
`value`, so they do not equal `null`. Raw `*T` and unsized `buffer<T>` are
non-nullable (use `Optional<*T>` or `Optional<buffer<T>>`).

**Single-level implicit wrapping:** Where an `Optional<T>` destination is
expected (typed initializers, assignments, parameters, returns, composite slots,
ternary/match arms), a value assignable to `T` wraps automatically into
`.value(v)` by one level (`n: Optional<int> = 3;`,
`a: Optional<int> = null; b: Optional<Optional<int>> = a;` produces
`value(none)`). Wrapping never applies two levels implicitly, and a leading dot
in an `Optional<E>` destination still selects from `Optional` (`.none`,
`.value(...)`), not `E`.

The built-in `hasValue() bool` method returns `true` for `value` and `false`
for `none` (including `true` for `value(null)`). `unwrap() T` returns the
payload of `value` and raises a caller-attributed recoverable panic on `none`.
Variant extraction calls `o.value()` and `o.none()` also work directly, in
`if`/`for` conditional unpacking, and with `try`.

```ocean
value: Optional<int> = null;
value = 42;                                   // implicit wrap -> .value(42)
if (number := value.value()) { /* use number */ }
match (value) {
    .value(number) => { /* use number */ }
    .none => { /* absent */ }
}
```

Normal enum equality, extraction, match, ownership, and explicit generic type
arguments apply. Its lowercase variants and methods are public built-ins,
independent of package capitalization rules. A user declaration can shadow
`Optional`.

## Built-in Error, Result, `try`, and number parsing

The built-in `Error` interface and `Result<V, E = string>` enum are available
without imports or standard-library files:

```ocean
interface Error {
    String() string;
}

enum Result<V, E Error = string> { value(V), error(E) }
```

`string` implements `Error` (`s.String()` returns `s`). `Result<V>` is
identical to `Result<V, string>` via the default error type parameter `E`.
Construct values with explicit type arguments (`Result<int>.value(42)`,
`Result<int, MyErr>.error(MyErr.NotFound)`) or contextually (`.value(42)`,
`.error("invalid number")`). Its lowercase variants and methods are public
language built-ins, independent of package capitalization rules.
`result.error()` is a real method (an exception to the usual ban on methods
sharing a variant name) that also participates as a variant extraction call in
`if`, `for`, and `try`; `Result<V, E>.error(err)` constructs the error variant.
A user-declared `Result` or `Error` may shadow the built-in name and remains a
distinct type.

| Method | value case | error case |
| --- | --- | --- |
| `hasError() bool` | Returns `false` | Returns `true` |
| `error() E` | Caller-attributed recoverable panic | Returns the stored error `E` |
| `unwrap() V` | Returns the payload | Caller-attributed recoverable panic with `e.String()` |
| `unwrapOrElse(fallback V) V` | Returns the payload | Returns the eagerly evaluated `fallback` |
| `unwrapOrZero() V` | Returns the payload | Returns `zero(V)` |

### Propagating and handling failures (`try` and `try ... else`)

`try` is a prefix expression (postfix operations bind tighter: `try f().g()`
applies to `g`'s result; `(try f()).g()` calls `g` on the unwrapped payload).
Its operand must be either a built-in `Optional<T>`, a built-in `Result<V, E>`,
or an **unparenthesized** enum variant extraction call `e.V()` (including
`r.error()`). Parenthesizing `try (e.V())` evaluates `e.V()` as a panicking
extraction first, then applies `try` to its result.

- **Without `else` (early return):**
  - On `Result<V, E>` error: the enclosing function must return a single
    `Result<W, F>` where `E` converts implicitly to `F` (e.g., identical type,
    boxing concrete `E` into `Error`, or safe interface widening); returns
    `.error(e)`.
  - On `Optional<T>` `none` or wrong-variant `e.V()`: returns `.none` if the
    enclosing function returns a single `Optional<U>`; executes `return;` if
    the function has no results; or executes `return;` preserving current named
    results if all results are named. Otherwise it is a compile-time error.
- **With `else` (`try expr else [(err)] Statement`):**
  - Works in **any** function signature (no return-type restriction).
  - Attaches to a `try` that is the sole initializer of a local variable
    declaration (`x := try ... else ...`), the sole RHS of a plain or
    simultaneous `=` assignment (`a, b = try ... else ...`), or a standalone
    expression statement (`try ... else ...`).
  - The optional `(err)` or `(_)` binding is allowed **only** when the `try`
    operand is a direct `Result<V, E>` expression (not `Optional<T>` and not
    `e.V()`).
  - Control must not reach the end of the `else` statement (it must diverge via
    `return`, `panic`, `break`, `continue`, or `goto` to an outer target).

```ocean
package main;

import "io";

func parsePair(a, b string) Result<int> {
    x := try io.ParseInt(a);                       // propagates error to Result<int>
    y := try io.ParseInt(b) else (err) {           // handles error in any signature
        io.Println("bad b: ", err);
        return .error(err);
    }
    return .value(x + y);
}

func main() {
    count := io.ParseInt("42").unwrap();
    ratio := io.ParseFloat("1.25e-2").unwrapOrElse(0.0);
    result := io.ParseInt("not a number");
    if (err := result.error()) {
        io.Println(err);
    }
    io.Println(count, " ", ratio);
}
```

`io.ParseInt(text string) Result<int>` parses the entire string as a signed
base-10, 64-bit integer. It accepts an optional leading `+` or `-` and one or more
ASCII decimal digits, including leading zeros. Both -9223372036854775808 and
9223372036854775807 are supported. Empty input, a sign alone, whitespace, digit
separators, base prefixes, fractions, trailing characters, and overflow produce
an error Result instead of panicking.

`io.ParseFloat(text string) Result<float>` parses a binary64 value from an
optional sign, decimal digits with an optional point, and an optional signed
`e`/`E` exponent. At least one digit is required; `.5`, `1.`, and `-1.25e2` are
valid. It also accepts case-insensitive `nan`, `inf`, and `infinity`, with an
optional sign. Whitespace, separators, hexadecimal forms, malformed exponents,
and trailing characters are rejected.

Finite decimal values round to the nearest representable float, with ties to
even. Subnormals are supported; sufficiently small magnitudes underflow to
signed zero. Finite overflow returns an error rather than infinity; explicit
`inf` is a successful value. Parsing is implemented in Ocean, independent of
libc parsing and locale. Current error messages distinguish invalid input from
out-of-range input. Only calling unwrap on an error turns that error into a
panic; unwrapOrElse and unwrapOrZero provide non-panicking fallbacks.

Use the matching updated compiler and io sources together. Result is embedded
in the compiler; ParseInt and ParseFloat are provided by the standard-library io
package. Existing compiler build/install and native library requirements remain
unchanged.

`io.Sprint` and the print/format functions support unsigned `uint`/`u64`,
`u32`, `u16`, and `u8` values as decimal strings across their full ranges,
including 18446744073709551615 for `uint`/`u64`.

### Cross-compilation and WebAssembly

By default, compilation targets the host platform. Pass `--target=<triple>`
(or `--target <triple>`) to `ocean build` or `ocean check` (accepting LLVM
triples and Ocean shorthands such as `aarch64-linux`, `x86_64-windows`,
`armv7a-none`, `armv7a-vexv5`, or `wasm-js`): Linux supports `x86_64`, `aarch64`, and
`riscv64`; macOS and Windows support `x86_64` and `aarch64`; bare-metal ARMv7-A
supports `armv7a-none` (`armv7a-none-eabihf`, hard-float VFPv3/NEON) and
`armv7a-vexv5` (`armv7a-none-eabi`, Cortex-A9 `softfp` NEON/FP16, with weak
`oc_thread_state()` per-task RTOS hook); and `wasm-js` targets `wasm32-unknown-unknown`.
`OCOS`/`OCARCH` remain as a deprecated fallback (warning; removed in v0.11). `ocean run` and
`ocean test` require the host target. `ocean target --list` lists available
targets and toolchain readiness;
`ocean target <target>...` installs managed toolchain components (stored in
`~/.ocean/targets` or `%LOCALAPPDATA%/Ocean/targets`, overridable via
`OCEAN_TARGET_DIR`), including bundled `arm-none-eabi` newlib/`libgcc` sysroots
for `armv7a-none` and `armv7a-vexv5`, and `ocean target --remove <target>...` removes them.
Set flags select groups of targets: `--all`, `--native` (all but `wasm-js`),
`--x86_64`/`--x86`, `--aarch64`/`--arm`/`--arm64`, `--armv7a`, `--riscv64`/`--riscv`,
`--linux`, `--macos`/`--darwin`, `--windows`, and `--vexv5` (`ocean target --sets` lists
them). Targets the system toolchain already builds are not installed, except
macOS targets: on a Mac with the Command Line Tools and no `OCEAN_MACOS_SDK`,
installing one records the Apple SDK for the Apple toolchain; elsewhere, or
with `OCEAN_MACOS_SDK` set (an SDK directory or tarball outside the managed
target directory), it installs the bundled cross toolchain and SDK. `--force`
installs supported targets anyway, reinstalls already-installed targets, and
uses the bundled cross toolchain and macOS SDK even when the Apple toolchain is
available.
`OCEAN_CLANG` and `OCEAN_SYSROOT` override managed toolchains. Running
`ocean build --emit-llvm` for a non-host target emits program IR without
needing the target runtime or toolchain.

Use `ocean build --target=wasm-js -o main.wasm` (or `--target=wasm32-unknown-unknown`) to emit a
`wasm32-unknown-unknown` WebAssembly module for a JavaScript host.
The same target selection applies to `ocean check`, `-c` (relocatable Wasm objects), `--emit-llvm`, library
objects, and cached package builds. Clang with WebAssembly support and
`wasm-ld` must be installed (or installed via `ocean target wasm-js`). LLVM output includes the Wasm target triple.

The module exports `main` (and every `extern func` under its name) and imports
unresolved runtime/extern functions from `env`. The JavaScript host must supply those imports, including any
required allocation, C runtime, or libffi functions; no JavaScript runtime
adapter is bundled. Ocean integers remain 64-bit while Wasm pointers are
32-bit. Native standard-library assembly blocks are skipped on this target;
the existing system-call based I/O has no JavaScript implementation.
`ocean run` requires a native target; instantiate the Wasm module in a
WebAssembly host instead. `asm wasm { nop }` selects a Wasm assembly block;
`asm wasm/js` is an error. Wasm `${variable}` assembly operands are not yet
supported. Module/package resolution and build inputs otherwise stay the same.

### Conditional compilation (`@target`)

`@target(selectors)` selects files, declarations, imports, or grouping blocks
for specific build targets. Attach it to `package` to filter an entire file, to
an individual top-level declaration or `import`, or to a grouping block
`@target(selectors) { ... }` (declarations/imports at file scope, statements
inside functions). Grouping blocks open no scope, so mutually exclusive
targets may declare the same name:

```ocean
@target(native)
package os;

@target(linux)
extern *i32 __errno_location();

@target(macos)
extern *i32 __error();

@target(linux) { O_CREAT := 64; }
@target(macos) { O_CREAT := 512; }

func f() {
    @target(windows) { sep := '\\'; }
    @target(!windows) { sep := '/'; }
    use(sep);
}
```

Selectors: `x86_64`, `aarch64`, `armv7a`, `riscv64`, `wasm`, `linux`, `macos`,
`windows`, `none`, `vexv5`, `js`, `native` (every non-Wasm target), `static`
(when building or running with `--static` / `-s`), or `arch/platform` such as
`aarch64/linux` or `armv7a/vexv5`. A comma list matches any positive selector
and no `!` selector (`@target(linux, macos, !aarch64)`, `@target(!static)`).
Non-matching code must parse (and
have valid attribute/selector syntax) and is dropped before import loading and
semantic checking, so run `ocean check --all-targets` (checker and IR
generation for every supported target, skipping targets where all files of the
package are excluded; no toolchains needed) to check them all. Legacy bare
`target ... { ... }` blocks and `*_native.oc`/`*_wasm.oc` filename-suffix
filtering were removed in v0.7.

## Native threads and synchronization

`threads.Spawn(job func()) int` starts an OS thread from a function or closure.
The worker receives an escaping copy of the closure (with deep copies of its
captures), released when the thread finishes; share state through pointers
(`countp := &count;`, `lockp := &lock;`) and Await before those pointees leave
scope.
`CurrentID() int` returns 0 for main; worker IDs are positive and never reused.
`Await(id int)` waits for completion; the native thread is joined once, and
repeated or concurrent awaits on the same worker succeed. `IsDone(id int) bool`
reports completion and keeps reporting completion for that ID until process
shutdown. Invalid IDs
panic; awaiting yourself panics. `Yield()` parks the caller until `Wake(id)`
finds it yielded. Wake on running/completed threads does nothing and saves no
wake token. Wake on an unknown ID panics.

`threads.Return()` exits only the calling thread from any function depth and
runs its defers. `Kill(id int)` requests cancellation; it returns without waiting.
Cancellation runs defers at compiler checkpoints (function entries, loop
iterations, goto jumps) or interruptible library waits. Follow with Await when
completion is required. Deferred cleanup is not interrupted by cancellation.
Arbitrary blocking native calls and long inline assembly cannot be interrupted
until control returns to a checkpoint. Return and cancellation are not panics;
recover does not stop them. An unrecovered worker panic exits the process.

`sync.Mutex` provides `Lock`, `Unlock`, `TryLock`, `Destroy`, and `Close`;
`sync.WaitGroup` provides `Add`, `Done`, `Wait`, `Destroy`, and `Close`. Zero
values work. These types use pointer receivers; never copy
them after first use. Add work before spawning it and reuse a WaitGroup only
after preceding Wait calls return. Shared mutable data and existing library
registries require caller synchronization. Spawned closures copy their
captures, so capture pointers to mutexes, wait groups, and shared data; pointer
sharing does not make access safe without synchronization. Register deferred Unlock/Done cleanup immediately after acquiring
ownership so Return and Kill cannot strand locks or unfinished work.

`os.Exit(code int)` immediately terminates the entire process and all threads;
it does not run defers or process cleanup. The code is explicitly converted to
a native C int, with the host OS's normal exit-code behavior.

The threading runtime supports POSIX pthreads on Linux/macOS and Win32 APIs on
Windows. Importing threads or sync for WebAssembly fails compilation. The native
runtime and POSIX -pthread link option are included only for programs needing
native threading/synchronization, including cached builds. C ABI bridges and
closure registry atomic operations are compiler-owned; ordinary Ocean function
values still cannot be passed directly to C callbacks. The runtime C source is
embedded in the compiler at build time and compiled with Clang into the cached
program support object. Full cache hits only relink. When manually linking saved
LLVM for a threaded program, also compile/link runtime_threads.c and add -pthread
on POSIX.

Normal main return marks ID 0 complete, then shutdown waits for workers before
closure/global cleanup. Wake yielded workers before returning from main.
Return or Kill of ID 0 completes the main thread while allowing workers to
continue. Await before leaving scopes containing borrowed pointers.

Thread IDs remain valid after completion. Unknown IDs (including negative IDs)
panic for all ID-taking APIs; CurrentID panics on unregistered native threads.
Spawn panics on an uninitialized function or native creation failure. Mutexes
are nonrecursive and have no fairness guarantee; unlocking an unlocked mutex
panics, and another thread may unlock a mutex. Native synchronization state is
initialized lazily. Call `Destroy()` or `Close()` after all threads have
finished using a `Mutex` or `WaitGroup` to release native resources explicitly;
closing an already closed object or calling any operation on it panics. Process
shutdown cleans up any objects that are still open. These APIs require the
matching `threads` and `sync` standard-library sources.


`time.Monotonic() int` returns monotonic nanoseconds, with an unspecified origin;
use only differences within one process. Windows uses millisecond GetTickCount64
precision; Linux/macOS use CLOCK_MONOTONIC. Wasm imports the host clock described
below. This clock supports HTTP's overall deadlines.

## Stackless coroutines and async I/O (`runtime`, `asyncio`, `net`)

Top-level `async func` declarations compile to explicit LLVM state machines
(stackless coroutines), returning a move-only `Future<T>` (or `Future<void>`).
Recursive and mutually recursive async cycles are boxed automatically.
Built-in async types:
- `Poll<T>`: enum with `.pending` and `.ready(T)` (`.ready` for `Poll<void>`), plus `.isPending()` and `.isReady()`.
- `Waker`: wake handle with `.wake()`. Leaf futures returning `.pending` must arrange for `cx.Waker().wake()` to be called when progress can be made (or call it immediately before returning `.pending` for a cooperative yield); otherwise the runtime parks the task.
- `Context`: passed to `poll(cx *Context) Poll<T>`, with `.Waker()`, `.IoCalls()`, and `ioCalls` (reset to 0 per poll; leaf futures check `runtime.IoBudget()`).
- `Future<T>`: built-in interface with `poll(cx *Context) Poll<T>`. Move-only; dropping an un-awaited or partially polled future runs cleanup for captured locals and inner futures.

`.await()` suspends inside `async func` and lowers to `runtime.BlockOn` in sync
functions. Swap the async runtime via `runtime <pkg>` in `ocean.mod` or
`--runtime <pkg>` on `build`/`run`/`check`/`test`; the compiler validates the
runtime contract (`BlockOn`, `Spawn`, `JoinHandle`, `YieldNow`, `IoDriver`,
`SetIoDriver`, `IoBudget`).

Standard async packages:
- **`runtime`**: default native multi-threaded worker-pool executor and Wasm runtime (`BlockOn<T>`, `Spawn<T>`, `SpawnDetached<T>`, `JoinHandle<T>`, `YieldNow()`, `IoDriver`, `SetIoDriver`, waker cleanup hooks, `IoBudget()` = 128).
- **`asyncio`**: `Yield()`, `JoinAll<T>`, `Sleep(ns)` and `Timeout<T>(ns, f)` (shared min-heap timer scheduler), `SpawnBlocking<T>`, async file I/O (`ReadFile`, `WriteFile`, `Open`, `Stdin`, `File.Readchunk`/`Readall`/`Write`/`Close`), and async process `Wait(cmd)`.
- **`net`**: async TCP (`Listen`, `Dial`, `TcpListener` with `Addr`/`Accept`/`Close`, `TcpStream` with `Read`/`ReadString`/`Write`/`WriteString`/`Close`) backed by a native OS I/O reactor integrated with `runtime.SetIoDriver` and `IoBudget`.

## HTTP, JSON, and child processes

Use the matching standard-library tree with the compiler fixes for mutable
interface arrays, owned boxed array elements, enum payload tuples, and fields
whose names match their types (for example `Header Header`). Mutable `[]any`
remains homogeneous; use `mixed []any` for JSON arrays. Interface arrays support
append/prepend/add/remove/pop and normal value-copy ownership. Value-embedding
type cycles (through structs, enums, tuples, fixed arrays, sized buffers, or
defined-type aliases) are rejected at compile time; use pointers, dynamic
arrays, maps, or interfaces for recursive structures.

### encoding/json

`json.Marshal(value any) Result<string>` encodes null, bool, string, all integer
widths, finite floats, structs, `map[string]any`, `mixed []any`, and dynamic
`[]int`, `[]string`, `[]float`, and `[]bool`. Map keys are sorted. Struct encoding
serializes a field iff `field.Exported` is true and its name begins with an
uppercase letter (`@private` excludes uppercase fields, while `@export` on a
lowercase field does not override JSON's uppercase rule); tags and custom
marshalers are not implemented. Unsupported types return errors.

`json.Unmarshal(text string) Result<any>` returns null, bool, string,
`json.Number`, `mixed []any`, or `map[string]any`; it does not fill a pointer.
Duplicate keys retain the last value. `Number { Text string }` preserves numeric
spelling and exposes `Int64() Result<int>` and `Float64() Result<float>`.
`json.Valid(text string) bool` checks an entire document. UTF-8, escapes,
surrogate pairs, number grammar, trailing data, and nesting (128 levels) are
validated. NaN/infinity and malformed Number values cannot be marshaled.
Fixed arrays, pointers, concrete maps such as map[string]int, struct decoding,
streaming, and indentation are not implemented.

```ocean
import "encoding/json";
value := json.Unmarshal("{\"count\":42}").unwrap();
object := value.(map[string]any);
count := object["count"].(json.Number).Int64().unwrap();
text := json.Marshal(value).unwrap();
```

`io.FormatFloat(value float) string` returns locale-independent round-trip float
text (including spellings for NaN/infinity); JSON rejects non-finite text.

### net/http

HTTP/1.1 and HTTPS clients and a coroutine-native async server (`async func`,
`.await()`, `runtime`, `asyncio`, and `net`) with TLS 1.2/1.3, mTLS, deadlines,
cancellation, cookies, redirects, IPv6 URL literals, Axum-inspired routing and
middleware, and confined static file serving across Linux x86-64/AArch64/RISC-V64,
macOS x86-64/AArch64, and Windows x86-64/AArch64. Native clients use libcurl 7.68+
(TLS + asynchronous DNS; `-lcurl` linked automatically, including cache hits;
static links query `pkg-config --static --libs libcurl`). Dynamic builds load
OpenSSL (`libssl`) at runtime with no extra link flags; `--static` builds bind
OpenSSL 3.0+ directly at link time via `pkg-config --static --libs openssl`.

- **Client API:** `Get(url)`, `Head(url)`, `Post(url, contentType, body)`, and
  `PostForm(url, data)` return `Result<Response>`. `NewRequest(method, url, body)`
  accepts HTTP/HTTPS URLs including bracketed IPv6 (`http://[::1]:8080/path`);
  empty method means GET. `Client` configures `MaxResponseBytes` (default 16 MiB),
  `Timeout` (nonnegative nanoseconds; zero means no deadline; errors say
  `"http: timeout exceeded"`), `TLSClientConfig`, `Transport`, `RedirectPolicy`
  (`Follow`/`NoFollow`), `MaxRedirects` (default 10), `CheckRedirect`, `Jar`
  (`CookieJar` / `NewCookieJar()`), and `ProxyURL` (ambient env proxies are
  disabled unless set). Bodies are owned strings; non-2xx statuses are normal
  responses. `Header` (`Set`/`Add`/`Get`/`Lookup`/`Values`/`Keys`/`Del`) is
  case-insensitive.
- **Request/Response & helpers:** `Request` has `Method`, `URL`, `Header`,
  `Body`, `Cancel`, `Deadline`, `ResponseLimit`, `Proto`, `Host`, `RemoteAddr`,
  `Path`, `RawQuery`, `TLS Optional<ConnectionState>`, and helpers `(*Request).PathValue` /
  `PathParam`, `Query`, `QueryValue`, `FormValue`, `Cookies`, `Cookie`, `SetBasicAuth`,
  `BasicAuth`. `Response` has `Status`, `StatusCode`, `Header`, `Trailer`,
  `Body`, `TLS`, `Cookies()`, `Cookie(name)`, plus chainable builders (`NewResponse`,
  `Ok`, `Text`, `Html`, `Json`, `Bytes`, `StaticBytes`, `Status`, `NoContent`, `RedirectResponse`,
  `ErrorResponse`, `NotFoundResponse`, `StreamResponse`, `SSEResponse`, `UpgradeResponse`,
  `WithStatus`, `WithHeader`, `AddHeader`, `WithCookie`, `WithBody`, `WithStream`, `WithUpgrade`).
  `StatusUpgradeRequired` (426) is also exported.
  URL/encoding/cookie helpers: `PercentEncode`/`PercentDecode`, `QueryParse`/`QueryEncode`,
  `Base64Encode`/`Base64Decode`, `Cookie`, `SameSite`, `ParseSetCookie`,
  `ParseCookies`, `SetCookie`, `CookieJar`/`MemoryCookieJar`.
- **Upgraded connections & standalone TLS:** `UpgradeResponse(onUpgrade)` and
  `res.WithUpgrade(onUpgrade)` hijack an HTTP/1.1 connection with `101 Switching Protocols`
  and invoke `onUpgrade(*UpgradedConn) Future<void>`. `UpgradedConn` provides async
  `Read`, `ReadWithTimeout`, `Write`, `WriteWithTimeout`, `WriteString`, `Close`,
  `Shutdown`, `Free`, `RemoteAddr`, `TLS`, and `RawTcpStream` (for plain-TCP fast paths).
  `TLSClientHandshake(stream, serverName, cfg, alpn, timeoutNs)` and
  `TLSServerHandshake(stream, cfg, alpn, timeoutNs)` perform standalone async TLS 1.2/1.3
  handshakes with ALPN negotiation on any `net.TcpStream` and return `*UpgradedConn`.
  `net.Listen` and `net.Dial` support IPv4, IPv6 literals (including `%zone` selectors),
  and asynchronous DNS resolution (`getaddrinfo` via `asyncio.SpawnBlocking`).
- **Cancellation:** `Cancellation` zero value works (`Cancel()`, `Canceled()`,
  permanent/idempotent, distinct from `threads.Kill`). Attach via
  `NewRequestWithCancel`, `request.WithCancel`, or `Request.Cancel`; keep native
  tokens at stable addresses until all requests/cancelers finish. Errors say
  `"http: request canceled"`.
- **Async Server API:** `Handler` (`Serve(req *Request) Future<Response>`),
  `HandlerFunc`, `BodyWriter` (`Write`, `WriteBytes`, `WriteEvent` for chunked/SSE
  streaming), `Middleware` (`func(*Request, Next) Future<Response>`), `Next`,
  `Wrap`, `MaxBodyBytes`, `TimeoutMiddleware`, `Router` (`NewRouter()`, fluent
  `Get`/`Post`/`Put`/`Patch`/`Delete`/`Head`/`Options`/`Any`/`Route`/`Handle`/`HandleFunc`/`Nest`/`Use`/`Fallback`,
  host prefixes, named wildcards `"/users/{id}"` and `"/files/{path...}"`, automatic
  `HEAD` fallback and `405` with `Allow`), `Server` (`NewServer`, `Addr`, `Handler`,
  `TLSConfig`, `ReadTimeout`, `WriteTimeout`, `IdleTimeout`, `MaxHeaderBytes`,
  `MaxBodyBytes`, `MaxConnections`, `ErrorLog`, `Listen`, async `Serve`, `ServeTLS`,
  `ListenAndServe`, `ListenAndServeTLS`, `Close`, async `Shutdown(timeout)`,
  `ErrServerClosed`), and static helpers (`DetectContentType`, `ServeContent`,
  async `ServeFile`, `FileServer`, `StripPrefix`, `NotFoundHandler`, `RedirectHandler`,
  `StatusText`).
- **TLS (`TLSConfig`):** Shared by client and server (direct non-blocking socket
  TLS on POSIX with OpenSSL memory-BIO fallback on Windows): `RootCAFile`,
  `ClientCAFile`/`ClientCAPEM`, `CertFile`/`KeyFile`,
  `CertPEM`/`KeyPEM`, `ServerName`, `InsecureSkipVerify` (default `false`),
  `MinVersion`/`MaxVersion` (`TLSVersion.Default`/`TLS12`/`TLS13`, default TLS 1.2+),
  and `ClientAuth` (`None`/`VerifyIfGiven`/`RequireAndVerify` for mTLS). HTTP/2,
  HTTP/3, compression, and client connection pooling are not implemented.

```ocean
import "net/http";
import "time";
client: http.Client;
client.Timeout = 5 * time.Second;
response := client.Get("https://example.com").unwrap();

async func hello(req *http.Request) http.Response {
    nameOpt := req.PathValue("name");
    name := nameOpt.hasValue() ? nameOpt.unwrap() : "world";
    return http.Text("hello " + name);
}
router := http.NewRouter().Get("/hello/{name}", hello);
http.ListenAndServe(":8080", router).await();
```

For Wasm, `@target(wasm)` excludes native libcurl/OpenSSL/sync imports. Supply
`Client.Transport` implementing `RoundTripper` (`RoundTrip(Request) Result<Response>`);
without one, requests return `"http: WebAssembly requires a host-supplied RoundTripper"`.
The Wasm host must supply Ocean's runtime plus `env.ocean_time_monotonic_ns() -> i64`
and `env.ocean_time_now_ns() -> i64` (Unix nanoseconds as JS BigInt).

### net/ws

Coroutine-native async WebSocket client and server (`net/ws`) implementing RFC 6455
core framing, RFC 7692 `permessage-deflate` compression (pure-Ocean RFC 1951 deflate/inflate),
and RFC 8441 HTTP/2 Extended CONNECT WebSockets over `ws://`, `wss://`, h2c, and TLS ALPN `"h2"`.

- **Messages & `Conn`:** Tagged `enum Message { Text(string), Binary([]i8), Ping([]i8), Pong([]i8), Close(int, string) }`.
  `*ws.Conn` provides async `ReadMessage() Future<Result<Message>>`, `WriteMessage(Message)`,
  `WriteText(string)`, `WriteBinary([]i8)`, `Ping([]i8)`, `Pong([]i8)`, `Close(code, reason)`,
  plus `CloseNow()`, `Free()`, `IsClosed()`, `Subprotocol()`, `RemoteAddr()`, `TLS()`, and
  `CompressionEnabled()`. Writes are serialized internally; Ping frames are auto-answered with
  Pong unless `DisableAutoPong` is set. Always call `Close(...)` and `Free()` on owned connections
  returned by `Dial`/`DialWith`/`Accept` (connections borrowed by `Upgrade`/`AcceptHTTP2` callbacks
  are closed and freed automatically when the callback returns).
- **Server (`Upgrade`, `Accept`, HTTP/2):** `ws.Upgrade(req, opts, onConn)` validates an HTTP/1.1
  upgrade request and returns an `http.Response` (101 Switching Protocols on success, or 4xx on
  failure) that integrates directly with `http.Router` and `http.Server`. By default, `Upgrade`
  enforces same-origin checks when `Origin` is present (absent `Origin` is allowed for non-browser
  clients); customize via `UpgradeOptions.AllowedOrigins` (supporting `"*"`) or `CheckOrigin`.
  `ws.Accept(stream, opts)` upgrades a raw `net.TcpStream`. For RFC 8441 HTTP/2 WebSockets, use
  `ws.AcceptHTTP2`, `ws.AcceptHTTP2TLS`, `ws.ListenAndServeHTTP2`, or `ws.ListenAndServeHTTP2TLS`.
- **Client (`Dial`, `DialWith`):** `ws.Dial(url)` connects with defaults (`ws://` or `wss://`);
  `ws.DialWith(url, DialOptions)` configures `Header`, `Subprotocols`, `TLSConfig`,
  `HandshakeTimeout`, `MaxMessageBytes`, `MaxFrameBytes`, `EnableCompression`, context-takeover /
  window-bits options, `DisableAutoPong`, and `HTTP2: true` (RFC 8441). Returns `Result<DialResult>`
  with `{Conn *Conn, Response http.Response}`.
- **WebAssembly:** `@target(wasm)` compiles cleanly and returns
  `"ws: WebAssembly requires a host-supplied WebSocket runtime"` from runtime entry points.

```ocean
import "net/http";
import "net/ws";

async func echoWS(c *ws.Conn) {
    for (;;) {
        r := c.ReadMessage().await();
        if (r.hasError()) break;
        match (r.unwrap()) {
            ws.Message.Text(s) => { _ = c.WriteText(s).await(); }
            ws.Message.Binary(b) => { _ = c.WriteBinary(b).await(); }
            ws.Message.Close(_, _) => { break; }
            _ => {}
        }
    }
}

async func wsHandler(req *http.Request) http.Response {
    return ws.Upgrade(req, ws.UpgradeOptions{EnableCompression: true}, echoWS);
}
```

### os/exec and os/pty

The backend uses POSIX spawn on Linux and macOS and Unicode CreateProcess on
Windows, with direct argument passing (no shell is inserted). Both packages cover
Linux, macOS, and Windows (not Wasm).

- `exec.Command(name string, args ...string) Cmd` constructs a command;
  `LookPath(name string) Result<string>` checks explicit paths or searches PATH,
  rejecting implicit relative PATH results.
- `Cmd` fields: `Path`, `Args` (excluding `argv[0]`), `Dir`, `Env`, `ExitCode`,
  `Timeout` (nanoseconds; `0` = none), `Cancel *Cancellation`, `Process Optional<Process>`,
  `ClearEnv bool` (empty child environment when `Env` is empty),
  `NewProcessGroup bool` (`setpgid(0, 0)` on POSIX; `CREATE_NEW_PROCESS_GROUP` + Job
  Object on Windows), `KillOnParentExit bool` (process-lifetime supervision on Linux
  and Windows Job Object `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`; unsupported on macOS),
  and `MaxOutputBytes int` (caps captured output; `0` = unlimited).
- Environment helpers: `c.SetEnv(key, value)` and `c.UnsetEnv(key)` start from
  `os.Environ()` unless `Env` was already set or `ClearEnv` is true.
- Stream & pipe helpers:
  - `c.SetStdin(text)` stages static input in a temporary file.
  - `c.StdinPipe()`, `c.StdoutPipe()`, `c.StderrPipe()`, and `c.CombinedPipe()`
    return `Result<os.File>` live OS pipes (composable with `os.PollFiles`,
    `io.NewScanner`, `io.Copy`/`io.ReadAll`, and `encoding/json`'s `NewDecoder`/`NewEncoder`).
  - `c.SetStdinFile(file)`, `c.SetStdout(file)`, `c.SetStderr(file)`,
    `c.NullStdin()`, `c.NullStdout()`, `c.NullStderr()`, and `c.MergeStderr()`
    configure stream redirection.
- Execution:
  - `Run() Result<int>` returns `0` on success; `Output() Result<string>` and
    `CombinedOutput() Result<string>` capture stdout (or interleaved stdout+stderr)
    and honor `Timeout`, `Cancel`, and `MaxOutputBytes`.
  - `RunCaptured() Result<OutputResult>` captures stdout and stderr separately into
    `OutputResult{Stdout, Stderr, ExitCode, Signal}` and returns it even on nonzero
    exit or signal.
  - `Start() Result<Process>` runs in the background. `Process` exposes `Pid`,
    `ExitCode`, `Signal`, `Wait() Result<int>`, `WaitTimeout(ns int) Result<int>`,
    `Poll() Result<bool>`, `IsRunning() bool`, `Kill() Result<bool>`,
    `SendSignal(sig int) Result<bool>`, `Terminate() Result<bool>`,
    `Stop(grace int) Result<int>`, `SignalGroup(sig int) Result<bool>`, and
    `KillTree() Result<bool>`. Always `Wait` to reap.
  - `Pipeline(commands ...*Cmd) Result<string>` and
    `StartPipeline(commands ...*Cmd) Result<PipelineProcess>` connect stages with
    real OS pipes and run them concurrently.
  - `Cancellation` (`Cancel()`, `Canceled()`) cancels running commands/pipelines
    from another thread.
- `os/pty`:
  - `pty.Start(cmd *exec.Cmd, rows, cols int) Result<PTY>` and
    `pty.StartCommand(name string, rows, cols int, args ...string) Result<PTY>`
    launch a child attached to a POSIX PTY (Linux/macOS) or ConPTY (Windows).
  - `pty.Open(rows, cols int) Result<Pair>` allocates a POSIX master/slave pair
    (`Pair{Master, Slave os.File}`; unsupported on Windows).
  - `PTY` implements `io.Reader` (`Readchunk`, mapping Linux `EIO` on child exit
    to EOF) and `io.Writer` (`Write`), and provides `Reader()`, `Writer()`,
    `PollRead()`, `Resize(rows, cols)`, `Wait()`, `WaitTimeout(ns)`, `Poll()`,
    `Kill()`, `Terminate()`, `SendSignal(sig)`, and `Close()`. Drain PTY output
    before or alongside `Wait`.
- Related `os` and `io` helpers:
  - `os.Pipe() Result<PipePair>` (`{Reader, Writer os.File}`), `os.PollFiles(files []os.File, timeout int) Result<[]int>`, and `os.Environ() []string`.
  - `io.Reader`, `io.Writer`, `io.Copy(dst, src)`, `io.CopyN(dst, src, limit)`,
    `io.ReadAll(src)`, and `io.ReadAllLimited(src, limit)`.

```ocean
import "os/exec";
command := exec.Command("printf", "%s", "hello world");
output := command.Output().unwrap();

server := exec.Command("ocean", "check", "--lsp");
stdin := server.StdinPipe().unwrap();
stdout := server.StdoutPipe().unwrap();
proc := server.Start().unwrap();
```

Run `ocean test encoding/json net/http net/ws os/exec os/pty io` or `ocean test ./...` from the
standard-library root. HTTP integration tests need local loopback socket access;
no external network is used. Process tests use local Unix tools.

At native C boundaries, raw pointers are non-nullable and `zero(*void)`
(address `0x0`, or `zero(*T)`) corresponds directly to C `NULL`. Compare native
pointer results with `handle == zero(*void)` or `(handle -> int) == 0`.

### Text, paths and the operating system

`strings` (Contains/Index/Split/SplitN/Fields/Lines/Cut/CutPrefix/CutSuffix/Join/Trim*/Replace/
ReplaceAll/Repeat/ToLower/ToUpper/EqualFold; byte offsets, ASCII case) and
`strings.Builder` (zero value ready; pass by pointer). `strconv`: Itoa,
FormatInt/FormatUint(n, base), Atoi/ParseInt/ParseUint(text, base) Result,
ParseBool, Quote/Unquote. `sort`: Ints/Floats/Strings(&items), stable
`Slice<T>(&items, less)`, IsSorted, Reverse, Search, SearchInts/SearchStrings.
`unicode` classifies code points (Unicode 16 categories, IsIdentStart/Continue,
simple ToUpper/ToLower); `unicode/utf8` has Decode(text, offset) (code, width),
DecodeLast, Encode, Len, Valid, Count, Runes, FromRunes, RuneError.
`path`: Join(parts...), Clean, Base, Dir, Ext, Split, IsAbs, Rel and Abs
(Result), ToSlash/FromSlash; results use `/`, and Windows drive/UNC roots and
`\` are understood. `os.OS()` (`linux`/`macos`/`windows`/`js`) and `os.Arch()`
(`x86_64`/`aarch64`/`riscv64`/`wasm`) identify the target, with `os.ExeSuffix`,
`os.PathSeparator` and `os.PathListSeparator`; `os.Windows*` functions
(KnownFolder, LookupEnv, Stat, Mkdir, ReadDir, Rename, Remove) are Windows-only.

`os` adds Getenv/LookupEnv/Setenv/Unsetenv (coordinated via an internal lock on
POSIX), Getpid, Stat/Lstat (FileInfo: Name,
Size, Mode, ModTime ns; IsDir/IsRegular/IsSymlink/Perm), Exists, IsDir, ListDir
(sorted), Mkdir, MkdirAll, Remove, RemoveAll (no link following; missing is ok),
StageRemoval(path, stagingDir) (same-filesystem rename into a unique private
slot containing `entry`, returning its absolute path or `""` if missing; clean
up with `RemoveAll(slot)`),
Rename, Chmod, Getwd, Chdir, Realpath, Executable, TempDir, MkdirTemp,
CreateTemp, ReadFile, WriteFile, returning Results such as
`os: mkdir data: File exists`; they error on Wasm. `mem` provides low-level non-allocating raw byte operations (`Copy` with overlap
support, `Compare`, `Equal`, `Set`, `Zero`, `IndexByte`, `LastIndexByte`, and
`Swap`; `bytes == 0` permits `zero(*void)` and negative counts panic). `time.Now()` is Unix
nanoseconds (Wasm imports `env.ocean_time_now_ns`). `os/signal` (Linux/macOS):
Block before starting threads, then Pending() or Wait(ns) return SIGINT/SIGTERM/
SIGHUP numbers (0 if none); Unblock, Name. `math/rand`: Go `math/rand/v2`-style
pseudo-random generation using 64-bit (`int`, `uint`, `float`) and 128-bit
(`varint(128)`, `varuint(128)`, `f128`) types (`Int`, `IntN`, `Int128`,
`Int128N`, `Uint`, `UintN`, `Uint128`, `Uint128N`, `Float`, `Float128`,
`NormFloat`, `ExpFloat`, `Perm`, `Shuffle`, plus `Source`, `Rand`/`New`,
`PCG`/`NewPCG` using Go's DXSM permutation, `ChaCha8`/`NewChaCha8` with
`Read(*[]u8) Result<int>`, and `Zipf`/`NewZipf` returning `Optional<*Zipf>`);
`Int()` and `Int128()` cover full signed ranges, and the auto-seeded global
generator is mutex-protected on native targets and single-threaded on Wasm.
Standard-library C/Win32 calls go
through the private `internal/native` bridges, generated by its `generate.py`.

## Terminal applications (`term/tui`)

Implement `Model` with `Init() Cmd`, `Update(Msg) (Model, Cmd)`, and
`View() string`. Construct a stable-address `Program` with `NewProgram` and call
`Run().unwrap()`. Model methods run serially; commands run on native workers.
`Options{AltScreen: true, Mouse: true}` enables the alternate screen and opt-in
SGR button, wheel, and drag reporting. `Headless: true` disables terminal I/O.

Handle `MouseMsg` in Update: `X`/`Y` are zero-based whole-terminal cell
coordinates (also for inline views); `Action` is `press`, `release`, `motion`,
or `scroll`. `Button` is `left`, `middle`, `right`, or `none`; scroll buttons
are directions `up`, `down`, `left`, or `right`. `Shift`, `Alt`, and `Ctrl`
are booleans. Motion reports occur while a button is held. SGR reports buffer
across reads; extra buttons and legacy X10 reports are unsupported. Mouse
reporting is disabled on normal exit, returned errors, and ordinary panic
unwinding. Windows needs a terminal supplying SGR reports through VT input;
Windows/macOS runtime behavior still needs host validation. Native threads
are required, so this package cannot target WebAssembly.

## Unit tests

Run `ocean test [location]` to compile and execute a package's tests. A location
is a directory or an Ocean file selecting its containing package; it defaults to
`.`. Test source filenames must end in `_test.oc`. Normal `build` and `run` commands ignore these files. `check`, `build --check`,
and LSP validation include same-package and external tests in the selected
package, without executing them. Dependency test files remain excluded.
Test sources are never linked into a normal executable or library object.

Tests are top-level functions in `*_test.oc` files marked with `@test` (any
valid function name except `init` and `main`, including lowercase names), with
exactly one `*testing.T` parameter and no results, type parameters, receiver,
or variadic parameters. Unannotated `Test*` functions are **not** discovered as
tests in v0.7; `@private` on `@test`, `@test` outside `*_test.oc`, and `@test`
on `extern func` are compile errors:

```ocean
// arithmetic_test.oc
package arithmetic;

import "testing";

@test
func TestAnswer(t *testing.T) {
    if (privateAnswer() != 42) t.Fatal("wrong answer");
    t.Run("positive", func(t *testing.T) {
        if (Add(2, 3) != 5) t.Errorf("Add(2, 3): wanted {}, got {}", 5, Add(2, 3));
    });
}
```

Same-package test files share private declarations with the package. Files
with `package arithmetic_test;` form a separate external test package in the
same directory. They must import the package under test and can access only its
exported declarations. Both kinds run in one temporary test executable. A
production `main` function is preserved for normal builds and replaced by the
generated test entry point only in test builds. Imported packages' tests do not
run as part of the target package's suite.

`testing.T` supports `Run(name, callback) bool`, `Parallel()`,
`Error`, `Errorf`, `Fatal`,
`Fatalf`, `Fail`, `FailNow`, `Failed`, `Log`, `Logf`, `Skip`, `Skipf`, `SkipNow`,
`Skipped`, `Name`, `Cleanup`, and `Helper`. Format methods use Ocean's `{}`
format placeholders. `Error` marks failure and continues; `Fatal` stops the
current test, runs its defers and cleanup callbacks, and lets other tests run.
`Run` waits until its subtest finishes or pauses; failures propagate to the parent. `Cleanup` callbacks run in reverse order, including after fatal errors
and panics. A panic fails the current test; subsequent tests continue. `Helper`
is accepted but does not currently alter source-location reporting. There is no
benchmark API yet. Do not call fatal/skip methods from a thread
created by the test; they terminate their calling thread.

Each package first runs its top-level `@test` functions serially. Calling
`t.Parallel()` pauses the calling test and releases its execution slot so the
next serial test can start. Once that package's serial phase finishes, its
paused tests resume, sharing the command-wide worker budget with other packages.
Packages run concurrently, rather than one after another.

The default budget is 16 active test workers across all selected packages.
`-t N` sets this shared limit; `--single-threaded` sets it to one. Parallel still
pauses and resumes with a limit of one, but does not bypass the limit. Paused
tests retain parked native threads for their stacks; only actively executing
tests occupy shared worker slots.

`t.Run(name, callback) bool` runs a subtest until it finishes or calls Parallel.
A parallel subtest resumes after its parent body returns. The parent releases
its slot while waiting for children, then runs Cleanup callbacks after all
children finish. Child failures propagate to the parent. Ordinary defers run as
the body exits; use Cleanup for resources needed by parallel children. Parallel
must be called on the test's own thread, at most once, and before cleanup.
The earlier `Parallel(name, callback)` API is removed.

```ocean
@test
func TestConcurrent(t *testing.T) {
    t.Parallel(); // pause here until this package's serial phase ends
    // This body now shares the command-wide worker pool.
}
@test
func TestCases(t *testing.T) {
    t.Run("first", func(t *testing.T) {
        t.Parallel(); // resumes after TestCases' body returns
    });
}
```

Interactive terminals show a live [tang](https://github.com/ansel1/tang)-style
TUI implemented in Ocean with `term/tui`. It updates running and completed tests,
nested subtests, live output, status counts (▶ / ⏸ / ✓ / ✗ / ∅ / ∑), and elapsed
time. Test rows show `=== RUN`, `=== PAUSE`, `=== CONT`, and `--- PASS`/`FAIL`/`SKIP`
with status styling. Completed packages fold to their package row. Subtests stay grouped under their nearest parent, including when parallel
tests emit interleaved events. The frontend handles terminal resizing; use ↑/↓ or
Page Up/Page Down to scroll, `f` or End to follow recent tests, and `q` or Ctrl+C to stop the suite.
After execution, the live view is cleared and the final report is printed.

The TUI requires terminal stdin/stdout and a TERM other than `dumb`.
`--notty` (also `-notty` or `--no-tui`) disables it. `--json` and redirected
output always use their noninteractive formats. `NO_COLOR` and `--no-color`
disable colors while retaining live progress and terminal redraw controls.
The frontend is shipped in `testing/internal/display` and uses `term/tui` from
the selected standard library. It is compiled and cached separately from the
test executable. If the frontend is unavailable, the final report still works.
While the TUI owns keyboard input, tests receive EOF on stdin; use `--notty`
for tests that need stdin. Test stdout/stderr remain captured in all modes.

The final report follows [tang](https://github.com/ansel1/tang)'s static
Messages/Summary format: nested failure and skip details, aligned package and
suite counts under ✓ / ✗ / ∅ / ∑ / ⏱ headers, and elapsed durations. Passing
details are hidden unless requested. `NO_COLOR` (including an empty value) or
`--no-color` disables automatic terminal color. Redirected output and report
files are plain text. The report counts both tests and subtests, as tang does.

```sh
ocean test .
ocean test . -v                         # include passed tests in the final report
ocean test . --notty                    # disable the live TUI
ocean test . -t 4                       # four shared test workers
ocean test . --single-threaded          # one shared test worker
ocean test . --json                     # JSON events on stdout
ocean test . --outfile results.txt      # save the plain report too
ocean test . --jsonfile results.jsonl    # save JSON events too
ocean test . --json --outfile results.txt --jsonfile results.jsonl
ocean test . --timeout 30s               # default 10m; 0 disables timeout
NO_COLOR=1 ocean test .
```

`-o` aliases `--outfile`; `-json`, `-outfile`, and `-jsonfile` spellings also
work. `--hide-skipped` omits skipped-test details while retaining their counts.
Timeout durations accept `ms`, `s`, `m`, or a number of seconds. A timed-out or
abnormally terminated test process fails the suite. The command exits zero for
success (including an empty suite), nonzero for a failed test, compilation,
report writing, timeout, or abnormal process exit. Runtime execution preserves
the caller's working directory and captures stdout/stderr. The private test
executable is removed when the command finishes.

JSON output consists of one event per line with `Time`, `Action`, `Package`,
`Elapsed` (seconds), and optional `Test` and `Output` fields. Actions include
`start`, `run`, `output`, `pass`, `fail`, and `skip`; slash-separated test names
identify nested subtests. `pause` and `cont` events mark parallel suspension and
resumption. Package completion reflects the actual process exit.
Arbitrary stdout/stderr becomes package-level `output` events, so it cannot
corrupt the JSON stream. `t.Log`/error messages are associated with their test.
The event shape can also be consumed by tang. Tests currently require a native
host target and the matching `testing`, `threads`, and `sync` library sources.
Test binaries are compiled separately without using normal package object cache
entries. Pass multiple package locations to run several suites. Use `./...` to include
all packages below the current directory, or `engine/...` to include engine and
its subpackages. The base directory is included when it contains Ocean source.
Discovery skips hidden directories, vendor, node_modules, and directory symlinks;
overlapping selections run once. Packages run concurrently and share the configured
worker budget. Multi-package JSON and TUI results use module-qualified
package paths, with functions and subtests grouped beneath each package. Report
files contain all selected suites, and any package failure makes the command fail.

```sh
ocean test engine parser
ocean test ./...
ocean test engine/... -t 4
```

Multi-package test runs print one combined Summary table with a row per package,
aggregate passed/failed/skipped/total counts, and total command wall time.
Package rows retain their individual elapsed times; failure details remain
grouped by package. Saved text reports use the same combined summary.
