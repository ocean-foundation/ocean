// Groups compiler-rt sources into one translation unit; no file includes a
// template (fp_extend, fp_trunc, int_to_fp, fp_fix*int) twice.
#include "multf3.c"
#include "fixtfdi.c"
#include "fixunstfdi.c"
#include "floatditf.c"
#include "floatuntitf.c"
