#pragma once

#include <rwcore.h>

/* functions (defined in x86matvc.asm) that other files use, not in the SDK's headers */
RwV3d *_rwIntelx86AsmV3dTransformPoint(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix);
RwV3d *_rwIntelx86AsmV3dTransformPoints(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints,
                                        const RwMatrix *matrix);
RwV3d *_rwIntelx86AsmV3dTransformVector(RwV3d *vectorOut, const RwV3d *vectorIn, const RwMatrix *matrix);
RwV3d *_rwIntelx86AsmV3dTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, RwInt32 numPoints,
                                         const RwMatrix *matrix);
