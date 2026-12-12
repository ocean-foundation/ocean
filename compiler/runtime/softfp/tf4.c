// Groups compiler-rt sources into one translation unit; no file includes a
// template (fp_extend, fp_trunc, int_to_fp, fp_fix*int) twice.
#include "comparetf2.c"
#include "extendsftf2.c"
