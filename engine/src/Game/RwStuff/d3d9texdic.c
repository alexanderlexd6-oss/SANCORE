#include "RenderWare/driver/d3d9/d3d9raster.h"
#include "RenderWare/driver/d3d9/d3d9rendst.h"

#include <string.h>

/* The D3D9 driver's native textures in texture dictionaries (the SDK's driver/d3d9/d3d9texdic.c). Like d3d9raster.c, the
   game's copy was changed and built with the game's own compiler, right after it (4cd360-4cdddf), so it isn't rwcore.lib's
   d3d9texdic.obj. The names are the SDK object's symbols, and the bodies come from the asm */

/* A native texture's header in the stream, after its struct chunk's header */
typedef struct _rwD3D9NativeTexture _rwD3D9NativeTexture;

struct _rwD3D9NativeTexture
{
    RwInt32 id; /* rwID_PCD3D9 */
    RwInt32 filterAndAddress; /* the filter mode in the low byte, then the U and V addressing modes, 4 bits each */
    RwChar name[rwTEXTUREBASENAMELENGTH];
    RwChar mask[rwTEXTUREBASENAMELENGTH];
};

/* Its raster's, after it */
typedef struct _rwD3D9NativeRaster _rwD3D9NativeRaster;

struct _rwD3D9NativeRaster
{
    RwInt32 format; /* RwRasterFormat */
    D3DFORMAT d3dFormat;
    RwUInt16 width;
    RwUInt16 height;
    RwUInt8 depth;
    RwUInt8 numMipLevels;
    RwUInt8 type; /* RwRasterType */
    RwUInt8 flags; /* 1: alpha, 2: a cube texture, 4: automatic mip levels, 8: compressed */
};

RwBool _rwD3D9NativeTextureGetSize(void *sizeOut, void *textureIn, RwInt32 unused3);

/* Each mip level's size in a levelSize local, as _rwD3D9NativeTextureWrite has it: written into the sums, cl gave the
   frame an 8-byte alignment (push ebp / and esp, -8) the original doesn't have. Both LockRects pass READONLY |
   NO_DIRTY_UPDATE (0x8010), and the format is read into a local (xor ecx, ecx; mov ch, [eax + 23h]) */
RwBool
_rwD3D9NativeTextureGetSize(void *sizeOut, void *textureIn, RwInt32 unused3 __RWUNUSED__)
{
    RwTexture *texture = (RwTexture *)textureIn;
    RwRaster *raster = texture->raster;
    _rwD3D9RasterExt *rasExt;
    RwUInt32 size;
    RwUInt32 levels;
    RwInt32 format;
    RwUInt32 levelSize;
    D3DSURFACE_DESC desc;
    D3DLOCKED_RECT lockedRect;

    if (raster == NULL)
    {
        *(RwUInt32 *)sizeOut = sizeof(_rwD3D9NativeTexture) + rwCHUNKHEADERSIZE;

        return TRUE;
    }

    size = sizeof(_rwD3D9NativeTexture) + sizeof(_rwD3D9NativeRaster) + rwCHUNKHEADERSIZE;

    format = RwRasterGetFormat(raster);

    if (format & rwRASTERFORMATPAL4)
    {
        size += 32 * sizeof(RwRGBA);
    }
    else if (format & rwRASTERFORMATPAL8)
    {
        size += 256 * sizeof(RwRGBA);
    }

    rasExt = RASTEREXTFROMRASTER(raster);

    if (rasExt->cube)
    {
        LPDIRECT3DCUBETEXTURE9 cubeTexture = (LPDIRECT3DCUBETEXTURE9)rasExt->texture;
        RwUInt32 faceSize = 0;

        if (rasExt->autoMipmap)
        {
            levels = 1;
        }
        else
        {
            levels = IDirect3DCubeTexture9_GetLevelCount(cubeTexture);
        }

        while (levels)
        {
            levels--;

            IDirect3DCubeTexture9_GetLevelDesc(cubeTexture, levels, &desc);

            IDirect3DCubeTexture9_LockRect(cubeTexture, D3DCUBEMAP_FACE_POSITIVE_X, levels, &lockedRect, NULL,
                                           D3DLOCK_READONLY | D3DLOCK_NO_DIRTY_UPDATE);
            IDirect3DCubeTexture9_UnlockRect(cubeTexture, D3DCUBEMAP_FACE_POSITIVE_X, levels);

            if (rasExt->compressed)
            {
                levelSize = (desc.Height >> 2) * lockedRect.Pitch;
            }
            else
            {
                levelSize = lockedRect.Pitch * desc.Height;
            }

            faceSize += sizeof(RwUInt32) + levelSize;
        }

        size += faceSize * 6;
    }
    else
    {
        if (rasExt->autoMipmap)
        {
            levels = 1;
        }
        else
        {
            levels = IDirect3DTexture9_GetLevelCount((LPDIRECT3DTEXTURE9)rasExt->texture);
        }

        while (levels)
        {
            levels--;

            IDirect3DTexture9_GetLevelDesc((LPDIRECT3DTEXTURE9)rasExt->texture, levels, &desc);

            IDirect3DTexture9_LockRect((LPDIRECT3DTEXTURE9)rasExt->texture, levels, &lockedRect, NULL,
                                       D3DLOCK_READONLY | D3DLOCK_NO_DIRTY_UPDATE);
            IDirect3DTexture9_UnlockRect((LPDIRECT3DTEXTURE9)rasExt->texture, levels);

            if (rasExt->compressed)
            {
                levelSize = (desc.Height >> 2) * lockedRect.Pitch;
            }
            else
            {
                levelSize = lockedRect.Pitch * desc.Height;
            }

            size += sizeof(RwUInt32) + levelSize;
        }
    }

    *(RwUInt32 *)sizeOut = size;

    return TRUE;
}

RwBool
_rwD3D9NativeTextureWrite(void *streamIn, void *textureIn, RwInt32 unused3 __RWUNUSED__)
{
    RwStream *stream = (RwStream *)streamIn;
    RwTexture *texture = (RwTexture *)textureIn;
    RwRaster *raster;
    _rwD3D9RasterExt *rasExt;
    RwInt32 size;
    _rwD3D9NativeTexture nativeTexture;
    _rwD3D9NativeRaster nativeRaster;
    RwInt32 numFaces;
    RwInt32 i;
    RwUInt32 levelSize;
    D3DSURFACE_DESC desc;
    RwUInt8 *palette;

    _rwD3D9NativeTextureGetSize(&size, texture, 0);

    size -= rwCHUNKHEADERSIZE;

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, size))
    {
        return FALSE;
    }

    nativeTexture.id = rwID_PCD3D9;
    nativeTexture.filterAndAddress = ((((texture->filterAddressing >> 12) & 0x0F) << 4 |
                                       ((texture->filterAddressing >> 8) & 0x0F))
                                      << 8) |
                                     (texture->filterAddressing & rwTEXTUREFILTERMODEMASK);
    memcpy(nativeTexture.name, texture->name, rwTEXTUREBASENAMELENGTH);
    memcpy(nativeTexture.mask, texture->mask, rwTEXTUREBASENAMELENGTH);

    if (!RwStreamWrite(stream, &nativeTexture, sizeof(nativeTexture)))
    {
        return FALSE;
    }

    size -= sizeof(nativeTexture);

    raster = texture->raster;
    rasExt = RASTEREXTFROMRASTER(raster);

    nativeRaster.width = (RwUInt16)raster->width;
    nativeRaster.height = (RwUInt16)raster->height;
    nativeRaster.format = RwRasterGetFormat(raster);
    nativeRaster.depth = (RwUInt8)raster->depth;
    nativeRaster.numMipLevels = (RwUInt8)RwRasterGetNumLevels(raster);
    nativeRaster.type = raster->cType;
    nativeRaster.flags = 0;

    if (rasExt->alpha)
    {
        nativeRaster.flags = 1;
    }

    if (rasExt->cube)
    {
        nativeRaster.flags |= 2;
    }

    if (rasExt->autoMipmap)
    {
        nativeRaster.flags |= 4;
    }

    if (rasExt->compressed)
    {
        nativeRaster.flags |= 8;
    }

    nativeRaster.d3dFormat = rasExt->d3dFormat;

    if (!RwStreamWrite(stream, &nativeRaster, sizeof(nativeRaster)))
    {
        return FALSE;
    }

    size -= sizeof(nativeRaster);

    if (nativeRaster.format & rwRASTERFORMATPAL4)
    {
        palette = RwRasterLockPalette(raster, rwRASTERLOCKREAD);

        if (!RwStreamWrite(stream, palette, 32 * sizeof(RwRGBA)))
        {
            return FALSE;
        }

        RwRasterUnlockPalette(raster);

        size -= 32 * sizeof(RwRGBA);
    }
    else if (nativeRaster.format & rwRASTERFORMATPAL8)
    {
        palette = RwRasterLockPalette(raster, rwRASTERLOCKREAD);

        if (!RwStreamWrite(stream, palette, 256 * sizeof(RwRGBA)))
        {
            return FALSE;
        }

        RwRasterUnlockPalette(raster);

        size -= 256 * sizeof(RwRGBA);
    }

    numFaces = rasExt->cube ? 6 : 1;
    rasExt->face = 0;

    do
    {
        for (i = 0; i < nativeRaster.numMipLevels; i++)
        {
            RwUInt8 *pixels;
            RwUInt32 numBlocks;

            pixels = RwRasterLock(raster, (RwUInt8)i, rwRASTERLOCKREAD);
            if (pixels == NULL)
            {
                return FALSE;
            }

            if (rasExt->cube)
            {
                IDirect3DCubeTexture9_GetLevelDesc((LPDIRECT3DCUBETEXTURE9)rasExt->texture, i, &desc);
            }
            else
            {
                IDirect3DTexture9_GetLevelDesc((LPDIRECT3DTEXTURE9)rasExt->texture, i, &desc);
            }

            if (rasExt->compressed)
            {
                levelSize = (desc.Height >> 2) * rasExt->lockedRect.Pitch;
            }
            else
            {
                levelSize = rasExt->lockedRect.Pitch * desc.Height;
            }

            if (!RwStreamWrite(stream, &levelSize, sizeof(levelSize)))
            {
                return FALSE;
            }

            size -= sizeof(levelSize);

            /* In blocks of 1KB */
            numBlocks = levelSize >> 10;
            while (numBlocks)
            {
                numBlocks--;

                if (!RwStreamWrite(stream, pixels, 1024))
                {
                    return FALSE;
                }

                pixels += 1024;
                levelSize -= 1024;
                size -= 1024;
            }

            if (levelSize)
            {
                if (!RwStreamWrite(stream, pixels, levelSize))
                {
                    return FALSE;
                }

                size -= levelSize;
            }

            RwRasterUnlock(raster);

            if (rasExt->autoMipmap)
            {
                break;
            }
        }

        if (rasExt->cube)
        {
            rasExt->face++;
        }
    }
    while (--numFaces);

    return TRUE;
}

/* The game's textures (TexturePool.cpp) */
#include "TexturePool.h"

/* Unlike rwcore.lib's, a compressed texture that isn't a cube is made with gtaD3D9CreateTexture, not
   IDirect3DDevice9_CreateTexture, and the addressing modes aren't masked to 4 bits before they're set.
   The compressed branch's last two stores are written in both of its arms: cl cross-jumps the two copies and keeps the
   cube arm's, so the non-cube arm jumps back into it, as the original has, and the allocator gets the original's
   registers (stream in ebp, D3D format in ebp in that branch). Written once after the arms, the alpha stores were
   sunk into the tail instead (1280 bytes differ). rasExt is taken before the level count in both branches that have
   one (free5) */
RwBool
_rwD3D9NativeTextureRead(void *streamIn, void *textureIn, RwInt32 unused3 __RWUNUSED__)
{
    RwStream *stream = (RwStream *)streamIn;
    RwRaster *raster;
    RwTexture *texture;
    _rwD3D9RasterExt *rasExt;
    RwUInt32 length;
    RwUInt32 version;
    _rwD3D9NativeTexture nativeTexture;
    _rwD3D9NativeRaster nativeRaster;
    RwUInt32 levels;
    RwUInt32 numLevels;
    RwInt32 numFaces;
    RwUInt32 autoMipmap;
    RwUInt32 size;
    RwUInt32 i;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
    {
        return FALSE;
    }

    if (version < rwLIBRARYBASEVERSION || version > rwLIBRARYCURRENTVERSION)
    {
        return FALSE;
    }

    if (RwStreamRead(stream, &nativeTexture, sizeof(nativeTexture)) != sizeof(nativeTexture))
    {
        return FALSE;
    }

    if (nativeTexture.id != rwID_PCD3D9)
    {
        return FALSE;
    }

    if (RwStreamRead(stream, &nativeRaster, sizeof(nativeRaster)) != sizeof(nativeRaster))
    {
        return FALSE;
    }

    if (nativeRaster.flags & 8)
    {
        D3DFORMAT d3dFormat = nativeRaster.d3dFormat;

        if (!_rwD3D9CheckValidTextureFormat(d3dFormat))
        {
            return FALSE;
        }

        raster = RwRasterCreate(nativeRaster.width, nativeRaster.height, nativeRaster.depth,
                                nativeRaster.type | rwRASTERDONTALLOCATE | nativeRaster.format);
        if (raster == NULL)
        {
            return FALSE;
        }

        rasExt = RASTEREXTFROMRASTER(raster);

        levels = (RwRasterGetFormat(raster) & rwRASTERFORMATMIPMAP) ? nativeRaster.numMipLevels : 1;

        if (nativeRaster.flags & 2)
        {
            if (!(_RwD3D9DeviceCaps.CubeTextureFilterCaps & (D3DPTFILTERCAPS_MIPFPOINT | D3DPTFILTERCAPS_MIPFLINEAR)) &&
                levels > 1)
            {
                RwRasterDestroy(raster);

                return FALSE;
            }

            rasExt->cube = TRUE;

            if ((nativeRaster.format & (rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP)) ==
                    (rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP) &&
                _rwD3D9CheckAutoMipmapGenCubeTextureFormat(d3dFormat))
            {
                rasExt->autoMipmap = TRUE;
            }

            if (FAILED(IDirect3DDevice9_CreateCubeTexture(_RwD3DDevice, raster->width, levels,
                                                          rasExt->autoMipmap ? D3DUSAGE_AUTOGENMIPMAP : 0,
                                                          d3dFormat, D3DPOOL_MANAGED,
                                                          (LPDIRECT3DCUBETEXTURE9 *)&rasExt->texture, NULL)))
            {
                RwRasterDestroy(raster);

                return FALSE;
            }

            raster->cFlags &= ~rwRASTERDONTALLOCATE;

            rasExt->alpha = nativeRaster.flags & 1;
            rasExt->cube = TRUE;
            rasExt->compressed = TRUE;
            rasExt->d3dFormat = d3dFormat;
        }
        else
        {
            if ((nativeRaster.format & (rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP)) ==
                    (rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP) &&
                _rwD3D9CheckAutoMipmapGenTextureFormat(d3dFormat))
            {
                rasExt->autoMipmap = TRUE;
            }

            if (FAILED(gtaD3D9CreateTexture(raster->width, raster->height, levels, d3dFormat,
                                            (IDirect3DTexture9 **)&rasExt->texture)))
            {
                RwRasterDestroy(raster);

                return FALSE;
            }

            raster->cFlags &= ~rwRASTERDONTALLOCATE;

            rasExt->alpha = nativeRaster.flags & 1;
            rasExt->compressed = TRUE;
            rasExt->d3dFormat = d3dFormat;
        }
    }
    else if (nativeRaster.flags & 2)
    {
        raster = RwRasterCreate(nativeRaster.width, nativeRaster.height, nativeRaster.depth,
                                nativeRaster.type | rwRASTERDONTALLOCATE | nativeRaster.format);
        if (raster == NULL)
        {
            return FALSE;
        }

        rasExt = RASTEREXTFROMRASTER(raster);

        levels = (RwRasterGetFormat(raster) & rwRASTERFORMATMIPMAP) ? nativeRaster.numMipLevels : 1;

        if (!(_RwD3D9DeviceCaps.CubeTextureFilterCaps & (D3DPTFILTERCAPS_MIPFPOINT | D3DPTFILTERCAPS_MIPFLINEAR)) &&
            levels > 1)
        {
            RwRasterDestroy(raster);

            return FALSE;
        }

        rasExt->cube = TRUE;

        if ((nativeRaster.format & (rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP)) ==
                (rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP) &&
            _rwD3D9CheckAutoMipmapGenCubeTextureFormat(nativeRaster.d3dFormat))
        {
            rasExt->autoMipmap = TRUE;
        }

        if (FAILED(IDirect3DDevice9_CreateCubeTexture(_RwD3DDevice, raster->width, levels,
                                                      rasExt->autoMipmap ? D3DUSAGE_AUTOGENMIPMAP : 0,
                                                      nativeRaster.d3dFormat, D3DPOOL_MANAGED,
                                                      (LPDIRECT3DCUBETEXTURE9 *)&rasExt->texture, NULL)))
        {
            RwRasterDestroy(raster);

            return FALSE;
        }

        raster->cFlags &= ~rwRASTERDONTALLOCATE;

        rasExt->alpha = nativeRaster.flags & 1;
    }
    else if (nativeRaster.format & ~(rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP))
    {
        raster = RwRasterCreate(nativeRaster.width, nativeRaster.height, nativeRaster.depth,
                                nativeRaster.type | nativeRaster.format);
        if (raster == NULL)
        {
            return FALSE;
        }

        rasExt = RASTEREXTFROMRASTER(raster);
        rasExt->compressed = FALSE;
    }
    else
    {
        raster = RwD3D9RasterCreate(nativeRaster.width, nativeRaster.height, nativeRaster.d3dFormat,
                                    nativeRaster.type |
                                        (nativeRaster.format & (rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP)));
        if (raster == NULL)
        {
            return FALSE;
        }

        rasExt = RASTEREXTFROMRASTER(raster);
    }

    if ((nativeRaster.flags & 4) && !rasExt->autoMipmap)
    {
        RwRasterDestroy(raster);

        return FALSE;
    }

    if (nativeRaster.format != RwRasterGetFormat(raster) || nativeRaster.d3dFormat != rasExt->d3dFormat ||
        nativeRaster.width != raster->width || nativeRaster.height != raster->height)
    {
        RwRasterDestroy(raster);

        return FALSE;
    }

    if (nativeRaster.format & rwRASTERFORMATPAL4)
    {
        RwUInt8 *palette = RwRasterLockPalette(raster, rwRASTERLOCKWRITE);

        if (RwStreamRead(stream, palette, 32 * sizeof(RwRGBA)) != 32 * sizeof(RwRGBA))
        {
            RwRasterUnlockPalette(raster);
            RwRasterDestroy(raster);

            return FALSE;
        }

        RwRasterUnlockPalette(raster);
    }
    else if (nativeRaster.format & rwRASTERFORMATPAL8)
    {
        RwUInt8 *palette = RwRasterLockPalette(raster, rwRASTERLOCKWRITE);

        if (RwStreamRead(stream, palette, 256 * sizeof(RwRGBA)) != 256 * sizeof(RwRGBA))
        {
            RwRasterUnlockPalette(raster);
            RwRasterDestroy(raster);

            return FALSE;
        }

        RwRasterUnlockPalette(raster);
    }

    /* The raster's automatic mip levels are off while its levels are read */
    autoMipmap = raster->cFormat & (rwRASTERFORMATAUTOMIPMAP >> 8);
    raster->cFormat &= ~autoMipmap;

    numFaces = rasExt->cube ? 6 : 1;

    if (rasExt->autoMipmap)
    {
        numLevels = 1;
    }
    else
    {
        numLevels = nativeRaster.numMipLevels;
    }

    rasExt->face = 0;

    do
    {
        for (i = 0; i < numLevels; i++)
        {
            RwUInt8 *pixels = RwRasterLock(raster, (RwUInt8)i, rwRASTERLOCKWRITE);

            if (RwStreamRead(stream, &size, sizeof(size)) != sizeof(size))
            {
                RwRasterUnlock(raster);
                RwRasterDestroy(raster);

                return FALSE;
            }

            if (RwStreamRead(stream, pixels, size) != size)
            {
                RwRasterUnlock(raster);
                RwRasterDestroy(raster);

                return FALSE;
            }

            RwRasterUnlock(raster);
        }

        if (rasExt->cube)
        {
            rasExt->face++;
        }
    }
    while (--numFaces);

    raster->cFormat |= autoMipmap;

    texture = RwTextureCreate(raster);
    if (texture == NULL)
    {
        RwRasterDestroy(raster);

        return FALSE;
    }

    RwTextureSetFilterMode(texture, nativeTexture.filterAndAddress & rwTEXTUREFILTERMODEMASK);
    RwTextureSetAddressingU(texture, nativeTexture.filterAndAddress >> 8);
    RwTextureSetAddressingV(texture, nativeTexture.filterAndAddress >> 12);
    RwTextureSetName(texture, nativeTexture.name);
    RwTextureSetMaskName(texture, nativeTexture.mask);

    *(RwTexture **)textureIn = texture;

    return TRUE;
}
