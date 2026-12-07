// Groups compiler-rt sources into one translation unit; no file includes a
// template (fp_extend, fp_trunc, int_to_fp, fp_fix*int) twice.
#include "divtf3.c"
#include "fixtfti.c"
#include "fixunstfti.c"
#include "floatunsitf.c"
#include "floatunditf.c"
#include "extendhftf2.c"
