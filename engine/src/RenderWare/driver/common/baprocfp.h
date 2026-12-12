#pragma once

#include <rwcore.h>

/* functions (defined in baprocfp.asm) that other files use, not in the SDK's headers */
void _rwProcessorRelease(void);
void _rwProcessorInitialize(void);
void _rwProcessorForceSinglePrecision(void);
