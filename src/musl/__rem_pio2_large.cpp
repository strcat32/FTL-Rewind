// musl's __rem_pio2_large.c, compiled as C++ (the build compiles C++ only; see README.md).
#define _USE_MATH_DEFINES   // M_PI_2 and friends, which MinGW hides in strict C++
#include <float.h>
#include <math.h>
#include <stdint.h>
extern "C" {
#include "__rem_pio2_large.c"
}
