#pragma once

#include "windows.h"

#ifndef D3DCOLOR_DEFINED
typedef DWORD D3DCOLOR;
#define D3DCOLOR_DEFINED
#endif

typedef struct _D3DVECTOR {
    float x;
    float y;
    float z;
} D3DVECTOR;

typedef struct _D3DCOLORVALUE {
    float r;
    float g;
    float b;
    float a;
} D3DCOLORVALUE;

typedef struct _D3DMATRIX {
    union {
        struct {
            float _11, _12, _13, _14;
            float _21, _22, _23, _24;
            float _31, _32, _33, _34;
            float _41, _42, _43, _44;
        };
        float m[4][4];
    };
} D3DMATRIX;

typedef struct _D3DMATERIAL8 {
    D3DCOLORVALUE Diffuse;
    D3DCOLORVALUE Ambient;
    D3DCOLORVALUE Specular;
    D3DCOLORVALUE Emissive;
    float Power;
} D3DMATERIAL8;

typedef enum _D3DLIGHTTYPE {
    D3DLIGHT_POINT = 1,
    D3DLIGHT_SPOT = 2,
    D3DLIGHT_DIRECTIONAL = 3,
    D3DLIGHT_FORCE_DWORD = 0x7fffffff
} D3DLIGHTTYPE;

typedef struct _D3DLIGHT8 {
    D3DLIGHTTYPE Type;
    D3DCOLORVALUE Diffuse;
    D3DCOLORVALUE Specular;
    D3DCOLORVALUE Ambient;
    D3DVECTOR Position;
    D3DVECTOR Direction;
    float Range;
    float Falloff;
    float Attenuation0;
    float Attenuation1;
    float Attenuation2;
    float Theta;
    float Phi;
} D3DLIGHT8;

typedef struct _D3DVIEWPORT8 {
    DWORD X;
    DWORD Y;
    DWORD Width;
    DWORD Height;
    float MinZ;
    float MaxZ;
} D3DVIEWPORT8;

typedef DWORD D3DFORMAT;
typedef DWORD D3DRENDERSTATETYPE;
typedef DWORD D3DTEXTURESTAGESTATETYPE;
typedef DWORD D3DPRIMITIVETYPE;
typedef DWORD D3DTRANSFORMSTATETYPE;
typedef DWORD D3DSWAPEFFECT;
typedef DWORD D3DMULTISAMPLE_TYPE;

#define D3DFMT_UNKNOWN               0

#define D3DPT_POINTLIST              1
#define D3DPT_LINELIST               2
#define D3DPT_LINESTRIP              3
#define D3DPT_TRIANGLELIST           4
#define D3DPT_TRIANGLESTRIP          5
#define D3DPT_TRIANGLEFAN            6

#define D3DRS_ZENABLE                7
#define D3DRS_FILLMODE               8
#define D3DRS_ZWRITEENABLE           14
#define D3DRS_ALPHATESTENABLE        15
#define D3DRS_SRCBLEND               19
#define D3DRS_DESTBLEND              20
#define D3DRS_CULLMODE               22
#define D3DRS_ZFUNC                  23
#define D3DRS_ALPHAREF               24
#define D3DRS_ALPHAFUNC              25
#define D3DRS_DITHERENABLE           26
#define D3DRS_ALPHABLENDENABLE       27
#define D3DRS_FOGENABLE              28
#define D3DRS_SPECULARENABLE         29
#define D3DRS_FOGCOLOR               34
#define D3DRS_FOGTABLEMODE           35
#define D3DRS_FOGSTART               36
#define D3DRS_FOGEND                 37
#define D3DRS_FOGDENSITY             38
#define D3DRS_ZBIAS                  47
#define D3DRS_RANGEFOGENABLE         48
#define D3DRS_CLIPPING               136
#define D3DRS_LIGHTING               137
#define D3DRS_AMBIENT                139
#define D3DRS_FOGVERTEXMODE          140
#define D3DRS_COLORVERTEX            141
#define D3DRS_LOCALVIEWER            142
#define D3DRS_NORMALIZENORMALS       143
#define D3DRS_DIFFUSEMATERIALSOURCE  145
#define D3DRS_VERTEXBLEND            151
#define D3DRS_SOFTWAREVERTEXPROCESSING 153
#define D3DRS_INDEXEDVERTEXBLENDENABLE 167

#define D3DVBF_DISABLE               0
#define D3DVBF_1WEIGHTS              1
#define D3DVBF_2WEIGHTS              2
#define D3DVBF_3WEIGHTS              3

#define D3DTSS_COLOROP               1
#define D3DTSS_COLORARG1             2
#define D3DTSS_COLORARG2             3
#define D3DTSS_ALPHAOP               4
#define D3DTSS_ALPHAARG1             5
#define D3DTSS_ALPHAARG2             6
#define D3DTSS_TEXCOORDINDEX         11
#define D3DTSS_ADDRESSU              13
#define D3DTSS_ADDRESSV              14
#define D3DTSS_TEXTURETRANSFORMFLAGS 24

#define D3DXIFF_DDS                  4

typedef struct _D3DXIMAGE_INFO {
    UINT Width;
    UINT Height;
    UINT Depth;
    UINT MipLevels;
    D3DFORMAT Format;
    DWORD ResourceType;
    DWORD ImageFileFormat;
} D3DXIMAGE_INFO;

typedef struct _D3DPRESENT_PARAMETERS_ {
    UINT BackBufferWidth;
    UINT BackBufferHeight;
    D3DFORMAT BackBufferFormat;
    UINT BackBufferCount;
    D3DMULTISAMPLE_TYPE MultiSampleType;
    D3DSWAPEFFECT SwapEffect;
    HWND hDeviceWindow;
    BOOL Windowed;
    BOOL EnableAutoDepthStencil;
    D3DFORMAT AutoDepthStencilFormat;
    DWORD Flags;
    UINT FullScreen_RefreshRateInHz;
    UINT FullScreen_PresentationInterval;
} D3DPRESENT_PARAMETERS;

typedef struct _D3DCAPS8 {
    DWORD DeviceType;
    UINT AdapterOrdinal;
    DWORD Caps;
    DWORD Caps2;
    DWORD Caps3;
    DWORD PresentationIntervals;
    DWORD CursorCaps;
    DWORD DevCaps;
    DWORD PrimitiveMiscCaps;
    DWORD RasterCaps;
    DWORD ZCmpCaps;
    DWORD SrcBlendCaps;
    DWORD DestBlendCaps;
    DWORD AlphaCmpCaps;
    DWORD ShadeCaps;
    DWORD TextureCaps;
    DWORD TextureFilterCaps;
    DWORD CubeTextureFilterCaps;
    DWORD VolumeTextureFilterCaps;
    DWORD TextureAddressCaps;
    DWORD VolumeTextureAddressCaps;
    DWORD LineCaps;
    DWORD MaxTextureWidth;
    DWORD MaxTextureHeight;
    DWORD MaxVolumeExtent;
    DWORD MaxTextureRepeat;
    DWORD MaxTextureAspectRatio;
    DWORD MaxAnisotropy;
    float MaxVertexW;
    float GuardBandLeft;
    float GuardBandTop;
    float GuardBandRight;
    float GuardBandBottom;
    float ExtentsAdjust;
    DWORD StencilCaps;
    DWORD FVFCaps;
    DWORD TextureOpCaps;
    DWORD MaxTextureBlendStages;
    DWORD MaxSimultaneousTextures;
    DWORD VertexProcessingCaps;
    DWORD MaxActiveLights;
    DWORD MaxUserClipPlanes;
    DWORD MaxVertexBlendMatrices;
    DWORD MaxVertexBlendMatrixIndex;
    float MaxPointSize;
    DWORD MaxPrimitiveCount;
    DWORD MaxVertexIndex;
    DWORD MaxStreams;
    DWORD MaxStreamStride;
    DWORD VertexShaderVersion;
    DWORD MaxVertexShaderConst;
    DWORD PixelShaderVersion;
    float MaxPixelShaderValue;
} D3DCAPS8;

struct IDirect3D8;
struct IDirect3DDevice8;
struct IDirect3DTexture8;
struct IDirect3DBaseTexture8;
struct IDirect3DCubeTexture8;
struct IDirect3DSurface8;
struct IDirect3DVertexBuffer8;
struct IDirect3DIndexBuffer8;
struct IDirectSound;
