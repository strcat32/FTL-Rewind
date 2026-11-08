# musl's math, vendored

The math functions FTL: Rewind uses in place of FTL's own, so that they give the same results on every CPU: FTL's are
x87 code, whose transcendental instructions (`fsin`, `fpatan`, ...) may round differently on Intel and AMD processors.

- **Source:** [musl](https://musl.libc.org/) 1.2.6, `musl-1.2.6.tar.gz` from musl.libc.org, its signature checked
  against musl's release key (fingerprint `8364 8929 0BB6 B70F 99FF DA05 56BC DB59 3020 450F`). Only the files these
  functions need are here: `src/math/*.c` and their data headers, `src/internal/libm.h`, `arch/generic/fp_arch.h`.
- **License:** MIT, see [COPYRIGHT](COPYRIGHT). Most of the code comes from FreeBSD's msun (Sun Microsystems'
  notice, kept in each file) and from ARM's optimized-routines (MIT).
- **Local changes:** in `libm.h` only, marked "FTL: Rewind":
  - no `<endian.h>` (MinGW has none);
  - an empty `hidden` (PE has no symbol visibility);
  - a check that stops the build unless the code is compiled for SSE2 arithmetic without FMA;
  - the bit casts (`asuint`, `asdouble`, ...) as inline functions for C++, which has no compound literals.

  And in the five `*_data.h` headers: `#include "libm.h"` in place of musl's internal `<features.h>`, for `hidden`.
- **Why the `.cpp` files:** the build compiles C++ only. Each `.cpp` compiles one musl file as C++, with C linkage, on
  its own (some files share names of static helpers).

What uses them: `src/RewindMath.cpp`. Inside FTL: Rewind's DLL these definitions take the place of the C runtime's
(`sin`, `sinf`, `pow`, ...). FTLGame.exe's own routines are redirected to them at start-up.
