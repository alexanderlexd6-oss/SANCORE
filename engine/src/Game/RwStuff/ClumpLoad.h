#pragma once

#include <rwcore.h>
#include <rpworld.h>

typedef RpAtomic *(*LoadAtomicCallback)(RpAtomic *);

bool RpClumpStreamReadAtomics(RwStream *pStream, LoadAtomicCallback atomCB);
RpClump *RpClumpGtaStreamRead(RwStream *pStream);
bool RpClumpGtaStreamRead1(RwStream *pStream);
RpClump *RpClumpGtaStreamRead2(RwStream *pStream);
void RpClumpGtaCancelStream();
