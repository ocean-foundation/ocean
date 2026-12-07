# Binary128 routines from compiler-rt

LLVM lowers `fp128` arithmetic, comparisons and conversions to calls such as
`__addtf3` and `__trunctfdf2`. Apple's C runtime, and LLVM-MinGW's for
ARM64, lack them, because `long double` is `double` there. Ocean links these
copies on those targets whenever a program uses `f128`
(`compiler/driver/link.oc`, `softFloatSources`).

The `.c`, `.h` and `.inc` files other than `tf*.c` are copied unchanged from
LLVM's `compiler-rt/lib/builtins` at commit
`54b18ef5855ec6d81680136040fd63999c30b420`. They are under the Apache License
v2.0 with LLVM Exceptions (`LICENSE.TXT`).

The `tf*.c` files are Ocean's. Each one groups sources into a single
translation unit, so that no file includes a template (`fp_extend`,
`fp_trunc`, `int_to_fp`, `fp_fixint`, `fp_fixuint`) twice. The `_x86` ones
hold the `x86_fp80` and `bfloat` conversions, which only x86-64 needs.

C has no binary128 type on these targets, so the driver compiles each file to
LLVM IR for Linux on the same architecture, where C has one. It then removes
the IR's target triple and data layout, and compiles the IR for the real
target. The routines take `fp128` in IR, so they receive it the way LLVM's own
libcalls pass it on that target.

`tools/embedruntime` embeds these files in the compiler
(`runtime.SoftFloat`). Run `make runtime` after changing them.
