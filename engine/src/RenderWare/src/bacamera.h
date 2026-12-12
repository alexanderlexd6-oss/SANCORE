#pragma once

#include <rwcore.h>

/* a camera's frustum: its planes (RwCamera's frustumPlanes) and corners (frustumCorners, the near plane's four
   first) */
#define rwCAMERANUMFRUSTUMPLANES 6  /* real name unknown */
#define rwCAMERANUMFRUSTUMCORNERS 8  /* real name unknown */

typedef struct rwCameraGlobals rwCameraGlobals;

struct rwCameraGlobals
{
    RwFreeList *cameraFreeList;
};

/* functions (defined in bacamera.c) */
void *_rwCameraClose(void *instance, RwInt32 offset, RwInt32 size);

void *_rwCameraOpen(void *instance, RwInt32 offset, RwInt32 size);

/* defined in bacamera.c (only declared there, as the asm's copy is the one linked) */
extern RwPluginRegistry cameraTKList;
