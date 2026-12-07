// Groups compiler-rt sources into one translation unit; no file includes a
// template (fp_extend, fp_trunc, int_to_fp, fp_fix*int) twice.
#include "fp_mode.c"
#include "addtf3.c"
#include "subtf3.c"
#include "fixtfsi.c"
#include "fixunstfsi.c"
#include "floatsitf.c"
#include "floattitf.c"
#include "clzti2.c"
