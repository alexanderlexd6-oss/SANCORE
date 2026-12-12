// TxdLoad.cpp's texture dictionary readers. Android declares these where it calls them; this is their home.
#pragma once

#include <rwcore.h>

RwTexDictionary *RwTexDictionaryGtaStreamRead(RwStream *pStream);
RwTexDictionary *RwTexDictionaryGtaStreamRead1(RwStream *pStream);
RwTexDictionary *RwTexDictionaryGtaStreamRead2(RwStream *pStream, RwTexDictionary *texDict);
