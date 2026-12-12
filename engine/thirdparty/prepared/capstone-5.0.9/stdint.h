/* cl 13 has no <stdint.h>, which capstone's tms320c64x.h, tricore.h and riscv.h include: capstone/platform.h gives
 * its types for MSVC before 2010 (with platform.h.patch's __int64 for cl 13, which has no long long). Ours, not
 * capstone's: tools/libsource.py puts it at the top of thirdparty/prepared/capstone-5.0.9/, which the SecuROM pass's
 * build has in its include path (tools/postlink.py's SECUROM_CL_FLAGS). */
#include "capstone/platform.h"
