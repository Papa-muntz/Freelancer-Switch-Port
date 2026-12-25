#pragma once

#include "d3d8.h"

#ifdef __cplusplus
extern "C" {
#endif

inline HRESULT D3DXGetImageInfoFromFileInMemory(
    LPCVOID pSrcData,
    UINT SrcDataSize,
    D3DXIMAGE_INFO* pSrcInfo)
{
    (void)pSrcData;
    (void)SrcDataSize;
    if (pSrcInfo) {
        std::memset(pSrcInfo, 0, sizeof(D3DXIMAGE_INFO));
    }
    return E_FAIL;
}

inline HRESULT D3DXLoadSurfaceFromFileInMemory(
    IDirect3DSurface8* pDestSurface,
    const void* pDestPalette,
    const RECT* pDestRect,
    LPCVOID pSrcData,
    UINT SrcDataSize,
    const RECT* pSrcRect,
    DWORD Filter,
    D3DCOLOR ColorKey,
    D3DXIMAGE_INFO* pSrcInfo)
{
    (void)pDestSurface; (void)pDestPalette; (void)pDestRect;
    (void)pSrcData; (void)SrcDataSize; (void)pSrcRect;
    (void)Filter; (void)ColorKey; (void)pSrcInfo;
    return E_FAIL;
}

#ifdef __cplusplus
}
#endif
