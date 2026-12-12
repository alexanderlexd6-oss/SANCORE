#pragma once

#include <rwcore.h>

/* functions (defined in x86matml.asm) that other files use, not in the SDK's headers */
void _rwIntelx86AsmMatrixMultiply(RwMatrix *dstMat, const RwMatrix *matA, const RwMatrix *matB);
