#include "RPSDL.h"

#include "dacom_iids.h"
#include "readfile.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#ifdef RPSDL_HAVE_SDL2
#include <SDL.h>
#endif

#ifdef RPSDL_HAVE_OPENGL
#if defined(__APPLE__)
#define GL_SILENCE_DEPRECATION
#include <OpenGL/gl3.h>
#elif defined(__SWITCH__)
#include <GLES2/gl2.h>
#else
#include <GL/gl.h>
#endif
#endif

namespace rpsdl {

namespace {

constexpr unsigned int kFvfPositionMask   = 0x00E;
constexpr unsigned int kFvfXyz            = 0x002;
constexpr unsigned int kFvfXyzRhw         = 0x004;
constexpr unsigned int kFvfXyzB1          = 0x006;
constexpr unsigned int kFvfXyzB2          = 0x008;
constexpr unsigned int kFvfXyzB3          = 0x00A;
constexpr unsigned int kFvfXyzB4          = 0x00C;
constexpr unsigned int kFvfXyzB5          = 0x00E;
constexpr unsigned int kFvfLastBetaUbyte4 = 0x1000;
constexpr unsigned int kFvfNormal         = 0x010;
constexpr unsigned int kFvfDiffuse        = 0x040;
constexpr unsigned int kFvfSpecular       = 0x080;
constexpr unsigned int kFvfTexMask        = 0xF00;

inline bool IsFvfXyzRhw(unsigned int fvf) {
    return (fvf & kFvfPositionMask) == kFvfXyzRhw;
}

inline unsigned int FvfPositionBytes(unsigned int fvf) {
    switch (fvf & kFvfPositionMask) {
    case kFvfXyz:    return 12;
    case kFvfXyzRhw: return 16;
    case kFvfXyzB1:  return 16;
    case kFvfXyzB2:  return 20;
    case kFvfXyzB3:  return 24;
    case kFvfXyzB4:  return 28;
    case kFvfXyzB5:  return 32;
    default:         return 0;
    }
}

inline unsigned int FvfBetaCount(unsigned int fvf) {
    switch (fvf & kFvfPositionMask) {
    case kFvfXyzB1: return 1;
    case kFvfXyzB2: return 2;
    case kFvfXyzB3: return 3;
    case kFvfXyzB4: return 4;
    case kFvfXyzB5: return 5;
    default:        return 0;
    }
}

unsigned int ComputeFvfStride(unsigned int fvf) {
    unsigned int stride = FvfPositionBytes(fvf);
    if (fvf & kFvfNormal) stride += 12;
    if (fvf & kFvfDiffuse) stride += 4;
    if (fvf & kFvfSpecular) stride += 4;
    unsigned int texCount = (fvf & kFvfTexMask) >> 8;
    stride += texCount * 8;
    return stride > 0 ? stride : 32;
}

void SetIdentity4x4(float* m) {
    std::memset(m, 0, sizeof(float) * 16);
    m[0] = m[5] = m[10] = m[15] = 1.0f;
}

// Freelancer passes 3x4 row-major matrices (or 4x3) in M12:
// row 0: [0,1,2, 3], row 1: [4,5,6, 7], row 2: [8,9,10, 11] or 3x3 + translation.
// In EngBase/Shading, M12 is 3 rows x 4 floats: [Xx Xy Xz Tx, Yx Yy Yz Ty, Zx Zy Zz Tz]
// or 4x3 column vectors. We store as 4x4 row-major and extract back cleanly.
void M12ToM16(const float* m12, float* m16) {
    SetIdentity4x4(m16);
    if (!m12) return;
    m16[0]  = m12[0]; m16[1]  = m12[1]; m16[2]  = m12[2];  m16[3]  = m12[9];
    m16[4]  = m12[3]; m16[5]  = m12[4]; m16[6]  = m12[5];  m16[7]  = m12[10];
    m16[8]  = m12[6]; m16[9]  = m12[7]; m16[10] = m12[8];  m16[11] = m12[11];
    m16[12] = 0.0f;   m16[13] = 0.0f;   m16[14] = 0.0f;    m16[15] = 1.0f;
}

void M16ToM12(const float* m16, float* m12) {
    if (!m12) return;
    m12[0]  = m16[0]; m12[1]  = m16[1]; m12[2]  = m16[2];
    m12[3]  = m16[4]; m12[4]  = m16[5]; m12[5]  = m16[6];
    m12[6]  = m16[8]; m12[7]  = m16[9]; m12[8]  = m16[10];
    m12[9]  = m16[3]; m12[10] = m16[7]; m12[11] = m16[11];
}

void MulMat4(const float* a, const float* b, float* out) {
    float res[16]{};
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            res[r * 4 + c] =
                a[r * 4 + 0] * b[0 * 4 + c] +
                a[r * 4 + 1] * b[1 * 4 + c] +
                a[r * 4 + 2] * b[2 * 4 + c] +
                a[r * 4 + 3] * b[3 * 4 + c];
        }
    }
    std::memcpy(out, res, sizeof(res));
}

unsigned int CountPrimitives(D3DPRIMITIVETYPE type, unsigned int count) {
    switch (type) {
    case D3DPT_POINTLIST: return count;
    case D3DPT_LINELIST: return count / 2;
    case D3DPT_LINESTRIP: return count > 1 ? count - 1 : 0;
    case D3DPT_TRIANGLELIST: return count / 3;
    case D3DPT_TRIANGLESTRIP:
    case D3DPT_TRIANGLEFAN: return count > 2 ? count - 2 : 0;
    default: return count / 3;
    }
}

void CopyStreamElement(uint8_t* dst, const FRpVertexStream& stream, unsigned int srcIndex, unsigned int defaultSize) {
    if (!stream.Base) {
        std::memset(dst, 0, defaultSize);
        return;
    }
    unsigned int idx = stream.IndexArray ? static_cast<unsigned int>(stream.IndexArray[srcIndex]) : srcIndex;
    unsigned int stride = stream.Stride ? stream.Stride : defaultSize;
    unsigned int bytes = stream.ByteSize ? std::min(stream.ByteSize, defaultSize) : defaultSize;
    std::memcpy(dst, stream.Base + static_cast<size_t>(idx) * stride, bytes);
}

bool CopyVertexDescToBuffer(uint8_t* dstBase,
                            unsigned int dstFvf,
                            unsigned int dstBaseVertex,
                            const FRpVertexSrcDesc* src,
                            unsigned int srcStart,
                            unsigned int count) {
    if (!dstBase || !src || count == 0) return false;
    unsigned int dstStride = ComputeFvfStride(dstFvf);

    // If interleaved source with matching FVF and no index remapping, fast memcpy
    if ((src->Flags & 2u) && !(src->Flags & 4u) && src->SrcFvf == dstFvf && src->Position.Base && src->Position.Stride == dstStride) {
        std::memcpy(dstBase + static_cast<size_t>(dstBaseVertex) * dstStride,
                    src->Position.Base + static_cast<size_t>(srcStart) * dstStride,
                    static_cast<size_t>(count) * dstStride);
        return true;
    }

    for (unsigned int i = 0; i < count; ++i) {
        uint8_t* v = dstBase + static_cast<size_t>(dstBaseVertex + i) * dstStride;
        unsigned int sIdx = srcStart + i;
        unsigned int off = 0;
        unsigned int posBytes = FvfPositionBytes(dstFvf);
        if (posBytes > 0) {
            CopyStreamElement(v + off, src->Position, sIdx, posBytes);
            off += posBytes;
        }
        if (dstFvf & kFvfNormal) {
            CopyStreamElement(v + off, src->Normal, sIdx, 12);
            off += 12;
        }
        if (dstFvf & kFvfDiffuse) {
            if (src->Diffuse.Base) {
                CopyStreamElement(v + off, src->Diffuse, sIdx, 4);
            } else {
                uint32_t white = 0xFFFFFFFFu;
                std::memcpy(v + off, &white, 4);
            }
            off += 4;
        }
        if (dstFvf & kFvfSpecular) {
            std::memset(v + off, 0, 4);
            off += 4;
        }
        unsigned int texCount = (dstFvf & kFvfTexMask) >> 8;
        for (unsigned int t = 0; t < texCount; ++t) {
            if (t < 2 && src->Tex[t].Base) {
                CopyStreamElement(v + off, src->Tex[t], sIdx, 8);
            } else {
                std::memset(v + off, 0, 8);
            }
            off += 8;
        }
    }
    return true;
}

#ifdef RPSDL_HAVE_OPENGL
GLenum ToGlPrimitive(D3DPRIMITIVETYPE type) {
    switch (type) {
    case D3DPT_POINTLIST: return GL_POINTS;
    case D3DPT_LINELIST: return GL_LINES;
    case D3DPT_LINESTRIP: return GL_LINE_STRIP;
    case D3DPT_TRIANGLELIST: return GL_TRIANGLES;
    case D3DPT_TRIANGLESTRIP: return GL_TRIANGLE_STRIP;
    case D3DPT_TRIANGLEFAN: return GL_TRIANGLE_FAN;
    default: return GL_TRIANGLES;
    }
}

GLuint CompileShader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char logBuf[1024]{};
        glGetShaderInfoLog(s, sizeof(logBuf), nullptr, logBuf);
        std::fprintf(stderr, "[RPSDL] Shader compile error (%s): %s\n",
                     type == GL_VERTEX_SHADER ? "VS" : "FS", logBuf);
        glDeleteShader(s);
        return 0;
    }
    return s;
}
#endif

} // namespace

FRPSDL::FRPSDL() {
    SetIdentity4x4(world_);
    SetIdentity4x4(view_);
    SetIdentity4x4(proj_);
    for (int i = 0; i < kMaxWorldPalette; ++i) {
        SetIdentity4x4(worldPalette_[i]);
    }
    for (int i = 0; i < 8; ++i) {
        SetIdentity4x4(texTransform_[i]);
        stageTextures_[i] = nullptr;
    }
    material_.Diffuse = {1.0f, 1.0f, 1.0f, 1.0f};
    material_.Ambient = {0.2f, 0.2f, 0.2f, 1.0f};
    material_.Specular = {0.0f, 0.0f, 0.0f, 1.0f};
    material_.Emissive = {0.0f, 0.0f, 0.0f, 1.0f};
    material_.Power = 0.0f;
}

FRPSDL::~FRPSDL() {
    ShutdownPipeline();
}

GENRESULT DACOM_API FRPSDL::QueryInterface(const char* InterfaceName, void** OutInterface) {
    if (!OutInterface) return GR_INVALID_PARMS;
    *OutInterface = nullptr;
    if (!InterfaceName) return GR_INVALID_PARMS;

    if (std::strcmp(InterfaceName, Iids::RenderPipeline8B) == 0 ||
        std::strcmp(InterfaceName, Iids::DAComponent) == 0) {
        *OutInterface = static_cast<IRenderPipeline*>(this);
        AddRef();
        return GR_OK;
    }
    if (std::strcmp(InterfaceName, Iids::VertexBufferManager) == 0) {
        *OutInterface = static_cast<IVertexBufferManager*>(this);
        AddRef();
        return GR_OK;
    }
    if (std::strcmp(InterfaceName, Iids::RPDraw) == 0) {
        *OutInterface = static_cast<IRPDraw*>(this);
        AddRef();
        return GR_OK;
    }
    if (std::strcmp(InterfaceName, Iids::RPIndexBuffer) == 0) {
        *OutInterface = static_cast<IRPIndexBuffer*>(this);
        AddRef();
        return GR_OK;
    }
    if (std::strcmp(InterfaceName, Iids::RPVertexBuffer) == 0) {
        *OutInterface = static_cast<IRPVertexBuffer*>(this);
        AddRef();
        return GR_OK;
    }
    if (std::strcmp(InterfaceName, Iids::GammaControl) == 0) {
        *OutInterface = static_cast<IGammaControl*>(this);
        AddRef();
        return GR_OK;
    }
    if (std::strcmp(InterfaceName, Iids::RPTexture) == 0) {
        *OutInterface = static_cast<IRPTexture*>(this);
        AddRef();
        return GR_OK;
    }
    if (std::strcmp(InterfaceName, Iids::AggregateComponent) == 0) {
        *OutInterface = static_cast<IAggregateComponent*>(this);
        AddRef();
        return GR_OK;
    }
    return GR_INTERFACE_UNSUPPORTED;
}

unsigned long DACOM_API FRPSDL::AddRef() {
    return ++refCount_;
}

unsigned long DACOM_API FRPSDL::Release() {
    if (refCount_ > 0) --refCount_;
    return refCount_;
}

GENRESULT DACOM_API FRPSDL::Initialize() {
    initialized_ = true;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::Startup(const char* SectionName) {
    (void)SectionName;
    initialized_ = true;
    ResetRenderStatesToDefaults();
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::ShutdownPipeline() {
    DestroyGpuResources();
    for (auto& kv : vertexBuffers_) delete kv.second;
    vertexBuffers_.clear();
    for (auto& kv : indexBuffers_) delete kv.second;
    indexBuffers_.clear();
    for (auto& kv : textures_) delete kv.second;
    textures_.clear();
    transientLocks_.clear();
    transientLockCursor_ = 0;
    scratchIb_.data.clear();
    scratchIb_.capacity = 0;
    scratchVb_.data.clear();
    scratchVb_.capacity = 0;
    selectedVb_ = nullptr;
    lastLockedVb_ = nullptr;
    selectedIb_ = nullptr;
    initialized_ = false;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetPipelineState(int Id, int Value) {
    pipelineStates_[Id] = Value;
    if (Id == 8) {
        const uint32_t packed = static_cast<uint32_t>(Value);
        clearColor_[3] = static_cast<float>((packed >> 24) & 0xFFu) / 255.0f;
        clearColor_[0] = static_cast<float>((packed >> 16) & 0xFFu) / 255.0f;
        clearColor_[1] = static_cast<float>((packed >> 8) & 0xFFu) / 255.0f;
        clearColor_[2] = static_cast<float>(packed & 0xFFu) / 255.0f;
    }
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetPipelineState(int Id, int* Out) {
    if (!Out) return GR_INVALID_PARMS;
    auto it = pipelineStates_.find(Id);
    if (it != pipelineStates_.end()) {
        *Out = it->second;
    } else if (Id == 7) {
        // VIEWSPACE_LIGHTS defaults to 1 in retail RP8
        *Out = 1;
    } else {
        *Out = 0;
    }
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetDeviceInfo(void* Out520) {
    if (Out520) std::memset(Out520, 0, 520);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::QueryDeviceAbility(unsigned int Index, unsigned long* Out) {
    if (!Out || Index > 0x14u) return GR_INVALID_PARMS;
    // Exact RP8 Ability_[0..19] semantics (see src/RP8/RP8.cpp ApplyDeviceCaps):
    switch (Index) {
    case 0:  *Out = 0; break;
    case 1:  *Out = 1; break;                         // range fog
    case 2:  *Out = 1; break;                         // w-fog
    case 3:  *Out = 256ul * 1024ul * 1024ul; break;   // video memory in bytes (256 MB)
    case 4:  *Out = 1; break;                         // hardware T&L
    case 5:  *Out = 0; break;                         // TextureSquareOnly (0 = NPOT/rect supported)
    case 6:  *Out = 2048; break;                      // TextureMaxWidth
    case 7:  *Out = 2048; break;                      // TextureMaxHeight
    case 8:  *Out = 1; break;                         // cubemap / envmap
    case 9:
    case 10:
    case 11:
    case 12:
    case 13:
    case 14: *Out = 1; break;                         // raster capabilities
    case 15: *Out = 0; break;                         // MGS hardware warning level (0 = supported, no warning)
    case 16: *Out = 1; break;                         // trilinear filtering
    case 17: *Out = 0; break;                         // max resolution cap (0 = uncapped)
    case 18: *Out = 0; break;                         // Bad4444 (0 = 4444 textures supported)
    case 19: *Out = 0; break;                         // NoParallelism (0 = normal)
    default: *Out = 0; break;
    }
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetDisplayModeCount(unsigned int* Out) {
    if (!Out) return GR_INVALID_PARMS;
    *Out = 2;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetDisplayModeEnum(unsigned int Index, void* Out) {
    if (!Out) return GR_INVALID_PARMS;
    int* dwords = static_cast<int*>(Out);
    std::memset(dwords, 0, 24);
    dwords[0] = static_cast<int>(Index);
    if (Index == 0) {
        dwords[1] = 1280;
        dwords[2] = 720;
    } else {
        dwords[1] = 800;
        dwords[2] = 600;
    }
    dwords[3] = 60;
    dwords[4] = 8; // X8R8G8B8 (32 bpp in G_PixelFormatDescs)
    dwords[5] = 0;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SelectMode(int* Mode, unsigned int* OutIndex) {
    if (OutIndex) *OutIndex = 0;
    if (Mode) {
        if (Mode[0] > 0) winW_ = Mode[0];
        if (Mode[1] > 0) winH_ = Mode[1];
    }
    return GR_OK;
}

bool FRPSDL::InitGlResources() {
#if defined(RPSDL_HAVE_SDL2) && defined(RPSDL_HAVE_OPENGL)
    if (!glContext_) return false;

#if defined(__APPLE__)
    const char* vsSrc =
        "#version 330 core\n"
        "layout(location=0) in vec3 aPos;\n"
        "layout(location=1) in vec4 aColor;\n"
        "layout(location=2) in vec2 aUv;\n"
        "layout(location=3) in vec3 aNormal;\n"
        "uniform mat4 uMVP;\n"
        "uniform mat4 uMV;\n"
        "uniform mat4 uTexTransform;\n"
        "uniform vec4 uDiffuse;\n"
        "uniform float uLightingEnable;\n"
        "uniform float uUseVertexDiffuse;\n"
        "uniform vec4 uMatDiffuse;\n"
        "uniform vec3 uMatAmbient;\n"
        "uniform vec3 uMatEmissive;\n"
        "uniform vec3 uGlobalAmbient;\n"
        "uniform vec4 uLightPosType[8];\n"
        "uniform vec4 uLightDirRange[8];\n"
        "uniform vec3 uLightDiffuse[8];\n"
        "uniform vec3 uLightAmbient[8];\n"
        "uniform vec3 uLightAtten[8];\n"
        "out vec4 vColor;\n"
        "out vec2 vUv;\n"
        "out float vFogDepth;\n"
        "void main() {\n"
        "    gl_Position = uMVP * vec4(aPos, 1.0);\n"
        "    if (uLightingEnable > 0.5) {\n"
        "        vec3 matDiff = (uUseVertexDiffuse > 0.5) ? aColor.bgr : uMatDiffuse.rgb;\n"
        "        float matAlpha = (uUseVertexDiffuse > 0.5) ? aColor.a : uMatDiffuse.a;\n"
        "        vec3 posCam = (uMV * vec4(aPos, 1.0)).xyz;\n"
        "        vec3 nCam = (uMV * vec4(aNormal, 0.0)).xyz;\n"
        "        float nLen = length(nCam);\n"
        "        if (nLen > 0.0001) nCam /= nLen;\n"
        "        vec3 lit = uMatEmissive + uGlobalAmbient * uMatAmbient;\n"
        "        for (int i = 0; i < 8; ++i) {\n"
        "            float lType = uLightPosType[i].w;\n"
        "            if (lType > 0.5) {\n"
        "                vec3 L = vec3(0.0, 0.0, 1.0);\n"
        "                float atten = 1.0;\n"
        "                if (lType > 2.5) {\n"
        "                    L = -uLightDirRange[i].xyz;\n"
        "                    float lLen = length(L);\n"
        "                    if (lLen > 0.0001) L /= lLen;\n"
        "                } else {\n"
        "                    vec3 toLight = uLightPosType[i].xyz - posCam;\n"
        "                    float dist = length(toLight);\n"
        "                    float range = uLightDirRange[i].w;\n"
        "                    if (range > 0.0 && dist > range) {\n"
        "                        atten = 0.0;\n"
        "                    } else {\n"
        "                        L = (dist > 0.0001) ? (toLight / dist) : vec3(0.0, 0.0, 1.0);\n"
        "                        float denom = uLightAtten[i].x + uLightAtten[i].y * dist + uLightAtten[i].z * dist * dist;\n"
        "                        atten = (denom > 0.0001) ? clamp(1.0 / denom, 0.0, 1.0) : 1.0;\n"
        "                    }\n"
        "                }\n"
        "                float ndotl = max(dot(nCam, L), 0.0);\n"
        "                lit += atten * (uLightAmbient[i] * uMatAmbient + uLightDiffuse[i] * matDiff * ndotl);\n"
        "            }\n"
        "        }\n"
        "        vColor = vec4(clamp(lit, 0.0, 1.0), matAlpha);\n"
        "    } else {\n"
        "        vColor = aColor.bgra * uDiffuse;\n"
        "    }\n"
        "    vUv = (uTexTransform * vec4(aUv, 0.0, 1.0)).xy;\n"
        "    vFogDepth = gl_Position.w;\n"
        "}\n";
    const char* fsSrc =
        "#version 330 core\n"
        "in vec4 vColor;\n"
        "in vec2 vUv;\n"
        "in float vFogDepth;\n"
        "uniform sampler2D uTex;\n"
        "uniform float uAlphaTest;\n"
        "uniform float uAlphaRef;\n"
        "uniform float uFogEnable;\n"
        "uniform vec3 uFogColor;\n"
        "uniform float uFogStart;\n"
        "uniform float uFogEnd;\n"
        "out vec4 FragColor;\n"
        "void main() {\n"
        "    vec4 col = texture(uTex, vUv) * vColor;\n"
        "    if (uAlphaTest > 0.5 && col.a < uAlphaRef) discard;\n"
        "    if (uFogEnable > 0.5) {\n"
        "        float f = clamp((uFogEnd - vFogDepth) / max(uFogEnd - uFogStart, 0.001), 0.0, 1.0);\n"
        "        col.rgb = mix(uFogColor, col.rgb, f);\n"
        "    }\n"
        "    FragColor = col;\n"
        "}\n";
#else
    const char* vsSrc =
        "attribute vec3 aPos;\n"
        "attribute vec4 aColor;\n"
        "attribute vec2 aUv;\n"
        "attribute vec3 aNormal;\n"
        "uniform mat4 uMVP;\n"
        "uniform mat4 uMV;\n"
        "uniform mat4 uTexTransform;\n"
        "uniform vec4 uDiffuse;\n"
        "uniform float uLightingEnable;\n"
        "uniform float uUseVertexDiffuse;\n"
        "uniform vec4 uMatDiffuse;\n"
        "uniform vec3 uMatAmbient;\n"
        "uniform vec3 uMatEmissive;\n"
        "uniform vec3 uGlobalAmbient;\n"
        "uniform vec4 uLightPosType[8];\n"
        "uniform vec4 uLightDirRange[8];\n"
        "uniform vec3 uLightDiffuse[8];\n"
        "uniform vec3 uLightAmbient[8];\n"
        "uniform vec3 uLightAtten[8];\n"
        "varying vec4 vColor;\n"
        "varying vec2 vUv;\n"
        "varying vec3 vRefl;\n"
        "varying float vFogDepth;\n"
        "void main() {\n"
        "    gl_Position = uMVP * vec4(aPos, 1.0);\n"
        "    vec3 posCam = (uMV * vec4(aPos, 1.0)).xyz;\n"
        "    vec3 nCam = (uMV * vec4(aNormal, 0.0)).xyz;\n"
        "    float nLen = length(nCam);\n"
        "    if (nLen > 0.0001) nCam /= nLen;\n"
        "    float pLen = length(posCam);\n"
        "    vec3 viewDir = (pLen > 0.0001) ? (posCam / pLen) : vec3(0.0, 0.0, -1.0);\n"
        "    vec3 rCam = reflect(viewDir, nCam);\n"
        "    vRefl = vec3(rCam.x, rCam.y, -rCam.z);\n"
        "    if (uLightingEnable > 0.5) {\n"
        "        vec3 matDiff = (uUseVertexDiffuse > 0.5) ? aColor.bgr : uMatDiffuse.rgb;\n"
        "        float matAlpha = (uUseVertexDiffuse > 0.5) ? aColor.a : uMatDiffuse.a;\n"
        "        vec3 lit = uMatEmissive + uGlobalAmbient * uMatAmbient;\n"
        "        for (int i = 0; i < 8; ++i) {\n"
        "            float lType = uLightPosType[i].w;\n"
        "            if (lType > 0.5) {\n"
        "                vec3 L = vec3(0.0, 0.0, 1.0);\n"
        "                float atten = 1.0;\n"
        "                if (lType > 2.5) {\n"
        "                    L = -uLightDirRange[i].xyz;\n"
        "                    float lLen = length(L);\n"
        "                    if (lLen > 0.0001) L /= lLen;\n"
        "                } else {\n"
        "                    vec3 toLight = uLightPosType[i].xyz - posCam;\n"
        "                    float dist = length(toLight);\n"
        "                    float range = uLightDirRange[i].w;\n"
        "                    if (range > 0.0 && dist > range) {\n"
        "                        atten = 0.0;\n"
        "                    } else {\n"
        "                        L = (dist > 0.0001) ? (toLight / dist) : vec3(0.0, 0.0, 1.0);\n"
        "                        float denom = uLightAtten[i].x + uLightAtten[i].y * dist + uLightAtten[i].z * dist * dist;\n"
        "                        atten = (denom > 0.0001) ? clamp(1.0 / denom, 0.0, 1.0) : 1.0;\n"
        "                    }\n"
        "                }\n"
        "                float ndotl = max(dot(nCam, L), 0.0);\n"
        "                lit += atten * (uLightAmbient[i] * uMatAmbient + uLightDiffuse[i] * matDiff * ndotl);\n"
        "            }\n"
        "        }\n"
        "        vColor = vec4(clamp(lit, 0.0, 1.0), matAlpha);\n"
        "    } else {\n"
        "        vColor = aColor.bgra * uDiffuse;\n"
        "    }\n"
        "    vUv = (uTexTransform * vec4(aUv, 0.0, 1.0)).xy;\n"
        "    vFogDepth = gl_Position.w;\n"
        "}\n";
    const char* fsSrc =
        "precision mediump float;\n"
        "varying vec4 vColor;\n"
        "varying vec2 vUv;\n"
        "varying vec3 vRefl;\n"
        "varying float vFogDepth;\n"
        "uniform sampler2D uTex;\n"
        "uniform samplerCube uCube0;\n"
        "uniform int uStage0IsCube;\n"
        "uniform sampler2D uTex1;\n"
        "uniform samplerCube uCube1;\n"
        "uniform int uStage1Mode;\n"
        "uniform float uAlphaTest;\n"
        "uniform float uAlphaRef;\n"
        "uniform int uAlphaFunc;\n"
        "uniform int uColorOp;\n"
        "uniform int uColorArg1;\n"
        "uniform int uColorArg2;\n"
        "uniform int uAlphaOp;\n"
        "uniform int uAlphaArg1;\n"
        "uniform int uAlphaArg2;\n"
        "uniform int uColorOp1;\n"
        "uniform int uColorArg1_1;\n"
        "uniform int uColorArg2_1;\n"
        "uniform int uAlphaOp1;\n"
        "uniform int uAlphaArg1_1;\n"
        "uniform int uAlphaArg2_1;\n"
        "uniform vec4 uTextureFactor;\n"
        "uniform float uFogEnable;\n"
        "uniform vec3 uFogColor;\n"
        "uniform float uFogStart;\n"
        "uniform float uFogEnd;\n"
        "vec4 evalStageArg(int arg, vec4 tex, vec4 cur, vec4 diff, vec4 tfac) {\n"
        "    bool alphaRep = false;\n"
        "    bool comp = false;\n"
        "    int a = arg;\n"
        "    if (a >= 32) { alphaRep = true; a -= 32; }\n"
        "    if (a >= 16) { comp = true; a -= 16; }\n"
        "    vec4 v = diff;\n"
        "    if (a == 1) v = cur;\n"
        "    else if (a == 2) v = tex;\n"
        "    else if (a == 3) v = tfac;\n"
        "    if (comp) v = vec4(1.0) - v;\n"
        "    if (alphaRep) v = vec4(v.a);\n"
        "    return v;\n"
        "}\n"
        "vec3 evalColorOp(int op, vec3 a1, vec3 a2, float texA, float diffA, float facA) {\n"
        "    if (op == 1) return a2;\n"
        "    if (op == 2) return a1;\n"
        "    if (op == 3) return a2;\n"
        "    if (op == 5) return clamp(a1 * a2 * 2.0, 0.0, 1.0);\n"
        "    if (op == 6) return clamp(a1 * a2 * 4.0, 0.0, 1.0);\n"
        "    if (op == 7) return clamp(a1 + a2, 0.0, 1.0);\n"
        "    if (op == 8) return clamp(a1 + a2 - vec3(0.5), 0.0, 1.0);\n"
        "    if (op == 10) return clamp(a1 - a2, 0.0, 1.0);\n"
        "    if (op == 12) return mix(a2, a1, diffA);\n"
        "    if (op == 13) return mix(a2, a1, texA);\n"
        "    if (op == 14) return mix(a2, a1, facA);\n"
        "    return a1 * a2;\n"
        "}\n"
        "float evalAlphaOp(int op, float a1, float a2, float texA, float diffA, float facA) {\n"
        "    if (op == 1) return a2;\n"
        "    if (op == 2) return a1;\n"
        "    if (op == 3) return a2;\n"
        "    if (op == 5) return clamp(a1 * a2 * 2.0, 0.0, 1.0);\n"
        "    if (op == 6) return clamp(a1 * a2 * 4.0, 0.0, 1.0);\n"
        "    if (op == 7) return clamp(a1 + a2, 0.0, 1.0);\n"
        "    if (op == 8) return clamp(a1 + a2 - 0.5, 0.0, 1.0);\n"
        "    if (op == 10) return clamp(a1 - a2, 0.0, 1.0);\n"
        "    if (op == 12) return mix(a2, a1, diffA);\n"
        "    if (op == 13) return mix(a2, a1, texA);\n"
        "    if (op == 14) return mix(a2, a1, facA);\n"
        "    return a1 * a2;\n"
        "}\n"
        "void main() {\n"
        "    vec4 tex = (uStage0IsCube != 0) ? textureCube(uCube0, vRefl) : texture2D(uTex, vUv);\n"
        "    vec4 c1 = evalStageArg(uColorArg1, tex, vColor, vColor, uTextureFactor);\n"
        "    vec4 c2 = evalStageArg(uColorArg2, tex, vColor, vColor, uTextureFactor);\n"
        "    vec4 a1 = evalStageArg(uAlphaArg1, tex, vColor, vColor, uTextureFactor);\n"
        "    vec4 a2 = evalStageArg(uAlphaArg2, tex, vColor, vColor, uTextureFactor);\n"
        "    vec4 col = vec4(evalColorOp(uColorOp, c1.rgb, c2.rgb, tex.a, vColor.a, uTextureFactor.a),\n"
        "                    evalAlphaOp(uAlphaOp, a1.a, a2.a, tex.a, vColor.a, uTextureFactor.a));\n"
        "    if (uStage1Mode != 0) {\n"
        "        vec4 tex1 = (uStage1Mode == 2) ? textureCube(uCube1, vRefl) : texture2D(uTex1, vUv);\n"
        "        vec4 s1c1 = evalStageArg(uColorArg1_1, tex1, col, vColor, uTextureFactor);\n"
        "        vec4 s1c2 = evalStageArg(uColorArg2_1, tex1, col, vColor, uTextureFactor);\n"
        "        vec4 s1a1 = evalStageArg(uAlphaArg1_1, tex1, col, vColor, uTextureFactor);\n"
        "        vec4 s1a2 = evalStageArg(uAlphaArg2_1, tex1, col, vColor, uTextureFactor);\n"
        "        col = vec4(evalColorOp(uColorOp1, s1c1.rgb, s1c2.rgb, tex1.a, col.a, uTextureFactor.a),\n"
        "                   evalAlphaOp(uAlphaOp1, s1a1.a, s1a2.a, tex1.a, col.a, uTextureFactor.a));\n"
        "    }\n"
        "    if (uAlphaTest > 0.5) {\n"
        "        bool pass = true;\n"
        "        if (uAlphaFunc == 1) pass = false;\n"
        "        else if (uAlphaFunc == 2) pass = (col.a < uAlphaRef);\n"
        "        else if (uAlphaFunc == 3) pass = (abs(col.a - uAlphaRef) < 0.002);\n"
        "        else if (uAlphaFunc == 4) pass = (col.a <= uAlphaRef);\n"
        "        else if (uAlphaFunc == 5) pass = (col.a > uAlphaRef);\n"
        "        else if (uAlphaFunc == 6) pass = (abs(col.a - uAlphaRef) >= 0.002);\n"
        "        else if (uAlphaFunc == 7) pass = (col.a >= uAlphaRef);\n"
        "        if (!pass) discard;\n"
        "    }\n"
        "    if (uFogEnable > 0.5) {\n"
        "        float f = clamp((uFogEnd - vFogDepth) / max(uFogEnd - uFogStart, 0.001), 0.0, 1.0);\n"
        "        col.rgb = mix(uFogColor, col.rgb, f);\n"
        "    }\n"
        "    gl_FragColor = col;\n"
        "}\n";
#endif

    GLuint vs = CompileShader(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = CompileShader(GL_FRAGMENT_SHADER, fsSrc);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return false;
    }

    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glBindAttribLocation(prog, 0, "aPos");
    glBindAttribLocation(prog, 1, "aColor");
    glBindAttribLocation(prog, 2, "aUv");
    glBindAttribLocation(prog, 3, "aNormal");
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint linked = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) {
        char logBuf[1024]{};
        glGetProgramInfoLog(prog, sizeof(logBuf), nullptr, logBuf);
        std::fprintf(stderr, "[RPSDL] Program link error: %s\n", logBuf);
        glDeleteProgram(prog);
        return false;
    }
    shaderProg_ = prog;
    uMvpLoc_ = glGetUniformLocation(prog, "uMVP");
    uMvLoc_ = glGetUniformLocation(prog, "uMV");
    uTexLoc_ = glGetUniformLocation(prog, "uTex");
    uCube0Loc_ = glGetUniformLocation(prog, "uCube0");
    uStage0IsCubeLoc_ = glGetUniformLocation(prog, "uStage0IsCube");
    uTex1Loc_ = glGetUniformLocation(prog, "uTex1");
    uCube1Loc_ = glGetUniformLocation(prog, "uCube1");
    uStage1ModeLoc_ = glGetUniformLocation(prog, "uStage1Mode");
    uColorOp1Loc_ = glGetUniformLocation(prog, "uColorOp1");
    uColorArg1_1Loc_ = glGetUniformLocation(prog, "uColorArg1_1");
    uColorArg2_1Loc_ = glGetUniformLocation(prog, "uColorArg2_1");
    uAlphaOp1Loc_ = glGetUniformLocation(prog, "uAlphaOp1");
    uAlphaArg1_1Loc_ = glGetUniformLocation(prog, "uAlphaArg1_1");
    uAlphaArg2_1Loc_ = glGetUniformLocation(prog, "uAlphaArg2_1");
    uDiffuseLoc_ = glGetUniformLocation(prog, "uDiffuse");
    uAlphaTestLoc_ = glGetUniformLocation(prog, "uAlphaTest");
    uAlphaRefLoc_ = glGetUniformLocation(prog, "uAlphaRef");
    uAlphaFuncLoc_ = glGetUniformLocation(prog, "uAlphaFunc");
    uColorOpLoc_ = glGetUniformLocation(prog, "uColorOp");
    uColorArg1Loc_ = glGetUniformLocation(prog, "uColorArg1");
    uColorArg2Loc_ = glGetUniformLocation(prog, "uColorArg2");
    uAlphaOpLoc_ = glGetUniformLocation(prog, "uAlphaOp");
    uAlphaArg1Loc_ = glGetUniformLocation(prog, "uAlphaArg1");
    uAlphaArg2Loc_ = glGetUniformLocation(prog, "uAlphaArg2");
    uTextureFactorLoc_ = glGetUniformLocation(prog, "uTextureFactor");
    uFogEnableLoc_ = glGetUniformLocation(prog, "uFogEnable");
    uFogColorLoc_ = glGetUniformLocation(prog, "uFogColor");
    uFogStartLoc_ = glGetUniformLocation(prog, "uFogStart");
    uFogEndLoc_ = glGetUniformLocation(prog, "uFogEnd");
    uTexTransformLoc_ = glGetUniformLocation(prog, "uTexTransform");
    uLightingEnableLoc_ = glGetUniformLocation(prog, "uLightingEnable");
    uUseVertexDiffuseLoc_ = glGetUniformLocation(prog, "uUseVertexDiffuse");
    uMatDiffuseLoc_ = glGetUniformLocation(prog, "uMatDiffuse");
    uMatAmbientLoc_ = glGetUniformLocation(prog, "uMatAmbient");
    uMatEmissiveLoc_ = glGetUniformLocation(prog, "uMatEmissive");
    uGlobalAmbientLoc_ = glGetUniformLocation(prog, "uGlobalAmbient");
    uLightPosTypeLoc_ = glGetUniformLocation(prog, "uLightPosType");
    uLightDirRangeLoc_ = glGetUniformLocation(prog, "uLightDirRange");
    uLightDiffuseLoc_ = glGetUniformLocation(prog, "uLightDiffuse");
    uLightAmbientLoc_ = glGetUniformLocation(prog, "uLightAmbient");
    uLightAttenLoc_ = glGetUniformLocation(prog, "uLightAtten");

    const char* exts = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    hasS3tc_ = (exts != nullptr) &&
               (std::strstr(exts, "GL_EXT_texture_compression_s3tc") != nullptr ||
                std::strstr(exts, "GL_EXT_texture_compression_dxt1") != nullptr);
    dynamicVboCapacity_ = 0;
    dynamicIboCapacity_ = 0;
    renderStateDirty_ = true;

#if defined(__APPLE__)
    glGenVertexArrays(1, &vao_);
    glBindVertexArray(vao_);
#endif
    glGenBuffers(1, &dynamicVbo_);
    glGenBuffers(1, &dynamicIbo_);

    uint32_t whitePixel = 0xFFFFFFFFu;
    glGenTextures(1, &whiteTex_);
    glBindTexture(GL_TEXTURE_2D, whiteTex_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, &whitePixel);

    glGenTextures(1, &whiteCubeTex_);
    glBindTexture(GL_TEXTURE_CUBE_MAP, whiteCubeTex_);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    for (int f = 0; f < 6; ++f) {
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, 0, GL_RGBA, 1, 1, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, &whitePixel);
    }
    return true;
#else
    return false;
#endif
}

void FRPSDL::ShutdownGlResources() {
#if defined(RPSDL_HAVE_SDL2) && defined(RPSDL_HAVE_OPENGL)
    if (glContext_) {
        for (auto& kv : vertexBuffers_) {
            if (kv.second->glVbo) {
                glDeleteBuffers(1, &kv.second->glVbo);
                kv.second->glVbo = 0;
            }
        }
        for (auto& kv : indexBuffers_) {
            if (kv.second->glIbo) {
                glDeleteBuffers(1, &kv.second->glIbo);
                kv.second->glIbo = 0;
            }
        }
        if (scratchIb_.glIbo) {
            glDeleteBuffers(1, &scratchIb_.glIbo);
            scratchIb_.glIbo = 0;
        }
        if (scratchVb_.glVbo) {
            glDeleteBuffers(1, &scratchVb_.glVbo);
            scratchVb_.glVbo = 0;
        }
        for (auto& kv : textures_) {
            if (kv.second->glTex) {
                glDeleteTextures(1, &kv.second->glTex);
                kv.second->glTex = 0;
            }
        }
        if (whiteTex_) { glDeleteTextures(1, &whiteTex_); whiteTex_ = 0; }
        if (whiteCubeTex_) { glDeleteTextures(1, &whiteCubeTex_); whiteCubeTex_ = 0; }
        if (dynamicVbo_) { glDeleteBuffers(1, &dynamicVbo_); dynamicVbo_ = 0; }
        if (dynamicIbo_) { glDeleteBuffers(1, &dynamicIbo_); dynamicIbo_ = 0; }
#if defined(__APPLE__)
        if (vao_) { glDeleteVertexArrays(1, &vao_); vao_ = 0; }
#endif
        if (shaderProg_) { glDeleteProgram(shaderProg_); shaderProg_ = 0; }
        SDL_GL_DeleteContext(static_cast<SDL_GLContext>(glContext_));
        glContext_ = nullptr;
    }
    if (ownsWindow_ && window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
        ownsWindow_ = false;
    }
#endif
}

GENRESULT DACOM_API FRPSDL::CreateBuffers(HWND Hwnd, int* Mode, int* OutMode) {
    hwnd_ = Hwnd;
    bool isRp8Mode = (Mode != nullptr && Mode[0] < 100);
    if (Mode) {
        if (isRp8Mode) {
            if (Mode[2] >= 320) winW_ = Mode[2];
            if (Mode[3] >= 240) winH_ = Mode[3];
        } else {
            if (Mode[0] >= 320) winW_ = Mode[0];
            if (Mode[1] >= 240) winH_ = Mode[1];
        }
    }
    vpX_ = 0;
    vpY_ = 0;
    vpW_ = winW_;
    vpH_ = winH_;
    if (OutMode) {
        if (isRp8Mode) {
            std::memset(OutMode, 0, 40);
            OutMode[0] = 0;
            OutMode[1] = 60;
            OutMode[2] = winW_;
            OutMode[3] = winH_;
            OutMode[4] = 32;
            OutMode[5] = 24;
            OutMode[7] = 1;
            OutMode[8] = 2;
            if (Mode) OutMode[9] = Mode[9];
        } else {
            std::memset(OutMode, 0, 40);
            OutMode[0] = winW_;
            OutMode[1] = winH_;
            OutMode[2] = 32;
            OutMode[3] = 60;
        }
    }

#if defined(RPSDL_HAVE_SDL2) && defined(RPSDL_HAVE_OPENGL)
    if (Hwnd != nullptr) {
        if (SDL_WasInit(SDL_INIT_VIDEO) == 0) {
            if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
                std::fprintf(stderr, "[RPSDL] SDL_InitSubSystem(VIDEO) failed: %s\n", SDL_GetError());
                return GR_GENERIC;
            }
        }
        if (!glContext_) {
#if defined(__APPLE__)
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
#else
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#endif
            SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
            SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
        }

        if (!window_) {
            if (Hwnd == reinterpret_cast<HWND>(1)) {
                Uint32 winFlags = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN;
#ifdef __SWITCH__
                winFlags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
#endif
                window_ = SDL_CreateWindow("Freelancer (RPSDL)",
                                           SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                           winW_, winH_,
                                           winFlags);
                ownsWindow_ = (window_ != nullptr);
                if (window_) {
                    int actualW = winW_, actualH = winH_;
                    SDL_GetWindowSize(window_, &actualW, &actualH);
                    if (actualW > 0 && actualH > 0) {
                        winW_ = actualW;
                        winH_ = actualH;
                        vpW_ = winW_;
                        vpH_ = winH_;
                        if (OutMode) {
                            if (isRp8Mode) {
                                OutMode[2] = winW_;
                                OutMode[3] = winH_;
                            } else {
                                OutMode[0] = winW_;
                                OutMode[1] = winH_;
                            }
                        }
                    }
                }
            } else {
                window_ = reinterpret_cast<SDL_Window*>(Hwnd);
                ownsWindow_ = false;
            }
        } else if (ownsWindow_) {
            SDL_SetWindowSize(window_, winW_, winH_);
        }

        if (!window_) {
            std::fprintf(stderr, "[RPSDL] SDL_CreateWindow failed: %s\n", SDL_GetError());
            return GR_GENERIC;
        }

        if (!glContext_) {
            glContext_ = SDL_GL_CreateContext(window_);
            if (!glContext_) {
                std::fprintf(stderr, "[RPSDL] SDL_GL_CreateContext failed: %s\n", SDL_GetError());
                return GR_GENERIC;
            }
            SDL_GL_MakeCurrent(window_, static_cast<SDL_GLContext>(glContext_));
            SDL_GL_SetSwapInterval(1);
            if (!InitGlResources()) {
                std::fprintf(stderr, "[RPSDL] InitGlResources failed\n");
                return GR_GENERIC;
            }
        }
    }
#endif
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetModeBlob(void* OutAdapter, void* OutMode10Dwords) {
    if (OutAdapter) std::memset(OutAdapter, 0, 520);
    if (OutMode10Dwords) {
        int* d = static_cast<int*>(OutMode10Dwords);
        std::memset(d, 0, 40);
        d[0] = winW_;
        d[1] = winH_;
        d[2] = 32;
        d[3] = 60;
    }
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::DestroyGpuResources() {
    ShutdownGlResources();
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::ClearBuffers(unsigned long Flags, const void* Rects) {
#if defined(RPSDL_HAVE_OPENGL)
    if (glContext_) {
        GLbitfield mask = 0;
        if (Flags & 1u) mask |= GL_COLOR_BUFFER_BIT;
        if (Flags & 2u) {
            mask |= GL_DEPTH_BUFFER_BIT;
            glDepthMask(GL_TRUE);
        }
        if (Flags & 4u) mask |= GL_STENCIL_BUFFER_BIT;
        if (mask == 0) {
            mask = GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT;
            glDepthMask(GL_TRUE);
        }
        const bool useScissor = (Rects != nullptr);
        if (useScissor) {
            const int* r = static_cast<const int*>(Rects);
            const int x = r[0];
            const int y = r[1];
            const int w = r[2] - r[0] + 1;
            const int h = r[3] - r[1] + 1;
            glEnable(GL_SCISSOR_TEST);
            glScissor(x, winH_ - (y + (h > 0 ? h : 0)), w > 0 ? w : 0, h > 0 ? h : 0);
        }
        glClearColor(clearColor_[0], clearColor_[1], clearColor_[2], clearColor_[3]);
        glClear(mask);
        if (useScissor) {
            glDisable(GL_SCISSOR_TEST);
        }
        auto it = renderStates_.find(D3DRS_ZWRITEENABLE);
        if (it != renderStates_.end()) {
            glDepthMask(it->second ? GL_TRUE : GL_FALSE);
        }
    }
#else
    (void)Flags;
    (void)Rects;
#endif
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SwapBuffers() {
    stats_.framesSwapped++;
    transientLockCursor_ = 0;
#if defined(RPSDL_HAVE_SDL2) && defined(RPSDL_HAVE_OPENGL)
    if (window_ && glContext_) {
        SDL_GL_SwapWindow(window_);
    }
#endif
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::LockBuffer(void* Out) {
    if (Out) std::memset(Out, 0, 16);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::UnlockBuffer() { return GR_OK; }

GENRESULT DACOM_API FRPSDL::GetBufferInterface(void* Out, void* Unused) {
    (void)Unused;
    if (Out) *static_cast<void**>(Out) = nullptr;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetDeviceStats(void* Out) {
    if (Out) std::memcpy(Out, &stats_, sizeof(stats_));
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetViewportRect(int X, int Y, int W, int H) {
    vpX_ = X;
    vpY_ = Y;
    vpW_ = W;
    vpH_ = H;
#if defined(RPSDL_HAVE_OPENGL)
    if (glContext_) {
        glViewport(X, winH_ - (Y + H), W, H);
    }
#endif
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetViewportRect(int* OutX, int* OutY, int* OutW, int* OutH) {
    if (OutX) *OutX = vpX_;
    if (OutY) *OutY = vpY_;
    if (OutW) *OutW = vpW_;
    if (OutH) *OutH = vpH_;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetDepthRange(float MinZ, float MaxZ) {
    minZ_ = MinZ;
    maxZ_ = MaxZ;
#if defined(RPSDL_HAVE_OPENGL)
    if (glContext_) {
#if defined(__APPLE__)
        glDepthRange(MinZ, MaxZ);
#else
        glDepthRangef(MinZ, MaxZ);
#endif
    }
#endif
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetDepthRange(float* OutMinZ, float* OutMaxZ) {
    if (OutMinZ) *OutMinZ = minZ_;
    if (OutMaxZ) *OutMaxZ = maxZ_;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetWindow(HWND Hwnd, int X, int Y, int W, int H) {
    hwnd_ = Hwnd;
    winX_ = X;
    winY_ = Y;
    winW_ = W;
    winH_ = H;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetWindow(HWND* OutHwnd, int* OutLeft, int* OutRight, int* OutW, int* OutH) {
    if (OutHwnd) *OutHwnd = hwnd_;
    if (OutLeft) *OutLeft = winX_;
    if (OutRight) *OutRight = winY_;
    if (OutW) *OutW = winW_;
    if (OutH) *OutH = winH_;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetWorld(const float* M12) {
    M12ToM16(M12, world_);
    std::memcpy(worldPalette_[0], world_, sizeof(world_));
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetWorld(float* Out12) {
    M16ToM12(world_, Out12);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetView(const float* M12) {
    M12ToM16(M12, view_);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetView(float* Out12) {
    M16ToM12(view_, Out12);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetModelview(const float* M12) {
    M12ToM16(M12, world_);
    std::memcpy(worldPalette_[0], world_, sizeof(world_));
    SetIdentity4x4(view_);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetModelview(float* Out12) {
    float mv[16]{};
    MulMat4(view_, world_, mv);
    M16ToM12(mv, Out12);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetProjection(const float* M16) {
    if (M16) std::memcpy(proj_, M16, sizeof(proj_));
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetProjection(float* Out16) {
    if (Out16) std::memcpy(Out16, proj_, sizeof(proj_));
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetLookat(float EyeX, float EyeY, float EyeZ,
                                      float AtX, float AtY, float AtZ,
                                      float UpX, float UpY, float UpZ) {
    float fx = AtX - EyeX, fy = AtY - EyeY, fz = AtZ - EyeZ;
    float flen = std::sqrt(fx * fx + fy * fy + fz * fz);
    if (flen > 1e-6f) { fx /= flen; fy /= flen; fz /= flen; }

    float sx = fy * UpZ - fz * UpY;
    float sy = fz * UpX - fx * UpZ;
    float sz = fx * UpY - fy * UpX;
    float slen = std::sqrt(sx * sx + sy * sy + sz * sz);
    if (slen > 1e-6f) { sx /= slen; sy /= slen; sz /= slen; }

    float ux = sy * fz - sz * fy;
    float uy = sz * fx - sx * fz;
    float uz = sx * fy - sy * fx;

    SetIdentity4x4(view_);
    view_[0] = sx;  view_[1] = sy;  view_[2] = sz;   view_[3]  = -(sx * EyeX + sy * EyeY + sz * EyeZ);
    view_[4] = ux;  view_[5] = uy;  view_[6] = uz;   view_[7]  = -(ux * EyeX + uy * EyeY + uz * EyeZ);
    view_[8] = -fx; view_[9] = -fy; view_[10] = -fz; view_[11] =  (fx * EyeX + fy * EyeY + fz * EyeZ);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetOrtho(float Left, float Right, float Bottom, float Top,
                                     float NearPlane, float FarPlane) {
    std::memset(proj_, 0, sizeof(proj_));
    proj_[0] = 2.0f / (Right - Left);
    proj_[3] = -(Right + Left) / (Right - Left);
    proj_[5] = 2.0f / (Top - Bottom);
    proj_[7] = -(Top + Bottom) / (Top - Bottom);
    proj_[10] = -2.0f / (FarPlane - NearPlane);
    proj_[11] = -(FarPlane + NearPlane) / (FarPlane - NearPlane);
    proj_[15] = 1.0f;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetPerspective(float FovDeg, float Aspect, float NearPlane, float FarPlane) {
    float rad = FovDeg * 3.1415926535f / 180.0f;
    float f = 1.0f / std::tan(rad);
    std::memset(proj_, 0, sizeof(proj_));
    proj_[0] = f / (Aspect > 0.0f ? Aspect : 1.0f);
    proj_[5] = f;
    proj_[10] = (FarPlane + NearPlane) / (NearPlane - FarPlane);
    proj_[11] = (2.0f * FarPlane * NearPlane) / (NearPlane - FarPlane);
    proj_[14] = -1.0f;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetLight(void* Handle, const D3DLIGHT8* Light) {
    if (Light) lights_[Handle] = *Light;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::DestroyLight(void* Handle) {
    lights_.erase(Handle);
    lightEnabled_.erase(Handle);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetLight(void* Handle, D3DLIGHT8* OutLight) {
    if (!OutLight) return GR_INVALID_PARMS;
    auto it = lights_.find(Handle);
    if (it == lights_.end()) return GR_GENERIC;
    *OutLight = it->second;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetLightEnable(void* Handle, int Enable) {
    lightEnabled_[Handle] = Enable;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetLightEnable(void* Handle, int* OutEnable) {
    if (!OutEnable) return GR_INVALID_PARMS;
    auto it = lightEnabled_.find(Handle);
    *OutEnable = (it != lightEnabled_.end()) ? it->second : 0;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetMaterial(const D3DMATERIAL8* Material) {
    if (Material) material_ = *Material;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetMaterial(D3DMATERIAL8* Material) {
    if (!Material) return GR_INVALID_PARMS;
    *Material = material_;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::CreateTexture(int Width, int Height, unsigned int* Format, unsigned int Levels,
                                          unsigned int Flags, void** OutHandle) {
    (void)Flags;
    if (!OutHandle || Width <= 0 || Height <= 0) return GR_INVALID_PARMS;
    auto* tex = new FTextureObj();
    tex->width = Width;
    tex->height = Height;
    tex->format = Format ? *Format : 21u;
    tex->mipCount = Levels > 0 ? static_cast<int>(Levels) : 1;
    tex->rgba.assign(static_cast<size_t>(Width) * Height * 4, 255);
    tex->dirty = true;
    void* handle = reinterpret_cast<void*>(static_cast<uintptr_t>(nextTexId_++));
    if (nextTexId_ == 0) nextTexId_ = 1;
    textures_[handle] = tex;
    *OutHandle = handle;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::DestroyTexture(void* Handle) {
    auto it = textures_.find(Handle);
    if (it == textures_.end()) return GR_GENERIC;
#if defined(RPSDL_HAVE_OPENGL)
    if (glContext_ && it->second->glTex) {
        glDeleteTextures(1, &it->second->glTex);
    }
#endif
    delete it->second;
    textures_.erase(it);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::IsTexture(void* Handle) {
    return (textures_.find(Handle) != textures_.end()) ? GR_OK : GR_GENERIC;
}

GENRESULT DACOM_API FRPSDL::LockTexture(void* Handle, int Level, void* Out) {
    (void)Level;
    auto it = textures_.find(Handle);
    if (it == textures_.end() || !Out) return GR_GENERIC;
    FTextureObj* tex = it->second;
    tex->lockBpp = BytesPerPixelForFormat(tex->format);
    const size_t lockBytes = static_cast<size_t>(tex->width) * static_cast<size_t>(tex->height) * tex->lockBpp;
    if (tex->lockBuf.size() != lockBytes) {
        tex->lockBuf.assign(lockBytes, 0);
    }
    tex->lockActive = true;

    // RP8 LockTexture writes 5 unsigned long slots: [0]=Width, [1]=Height, [2]=Pitch, [3]=pBits, [4]=Format
    auto* outWords = static_cast<unsigned long*>(Out);
    outWords[0] = static_cast<unsigned long>(tex->width);
    outWords[1] = static_cast<unsigned long>(tex->height);
    outWords[2] = static_cast<unsigned long>(tex->width) * tex->lockBpp;
    outWords[3] = static_cast<unsigned long>(reinterpret_cast<uintptr_t>(tex->lockBuf.data()));
    outWords[4] = static_cast<unsigned long>(tex->format);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::UnlockTexture(void* Handle, int Level) {
    (void)Level;
    auto it = textures_.find(Handle);
    if (it == textures_.end()) return GR_GENERIC;
    FTextureObj* tex = it->second;
    if (tex->lockActive && !tex->lockBuf.empty()) {
        ConvertPixelsToRgba8(tex->format,
                             static_cast<uint32_t>(tex->width),
                             static_cast<uint32_t>(tex->height),
                             static_cast<uint32_t>(tex->width) * tex->lockBpp,
                             tex->lockBuf.data(),
                             &tex->rgba);
        tex->lockActive = false;
    }
    tex->dirty = true;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetTextureFormat(void* Handle, int* OutFormat) {
    auto it = textures_.find(Handle);
    if (it == textures_.end() || !OutFormat) return GR_GENERIC;
    unsigned int fmt = it->second->format;
    if (fmt <= 14u) {
        *OutFormat = static_cast<int>(fmt);
    } else {
        switch (fmt) {
        case 20u: *OutFormat = 2; break;         // D3DFMT_R8G8B8
        case 21u: *OutFormat = 7; break;         // D3DFMT_A8R8G8B8
        case 22u: *OutFormat = 8; break;         // D3DFMT_X8R8G8B8
        case 23u: *OutFormat = 3; break;         // D3DFMT_R5G6B5
        case 24u: *OutFormat = 4; break;         // D3DFMT_X1R5G5B5
        case 25u: *OutFormat = 6; break;         // D3DFMT_A1R5G5B5
        case 26u: *OutFormat = 5; break;         // D3DFMT_A4R4G4B4
        case 41u: *OutFormat = 1; break;         // D3DFMT_P8
        case 0x31545844u: *OutFormat = 10; break; // DXT1
        case 0x32545844u: *OutFormat = 11; break; // DXT2
        case 0x33545844u: *OutFormat = 12; break; // DXT3
        case 0x34545844u: *OutFormat = 13; break; // DXT4
        case 0x35545844u: *OutFormat = 14; break; // DXT5
        default: *OutFormat = 7; break;          // A8R8G8B8
        }
    }
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetTextureDim(void* Handle, unsigned int* OutW, unsigned int* OutH,
                                          int* OutLevels) {
    auto it = textures_.find(Handle);
    if (it == textures_.end()) return GR_GENERIC;
    if (OutW) *OutW = static_cast<unsigned int>(it->second->width);
    if (OutH) *OutH = static_cast<unsigned int>(it->second->height);
    if (OutLevels) *OutLevels = it->second->mipCount;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetTextureInterface(void* Handle, void* UnusedA, void* UnusedB) {
    (void)Handle; (void)UnusedA; (void)UnusedB;
    return GR_INTERFACE_UNSUPPORTED;
}

GENRESULT DACOM_API FRPSDL::SetTextureLevelData(void* Handle, int Level, int SrcW, int SrcH,
                                                unsigned int Pitch, unsigned int* SrcFormat,
                                                const void* Pixels, void* A, void* Palette) {
    (void)A;
    auto it = textures_.find(Handle);
    if (it == textures_.end() || !Pixels || SrcW <= 0 || SrcH <= 0) return GR_GENERIC;
    if (Level != 0) return GR_OK;

    FTextureObj* tex = it->second;
    unsigned int fmt = SrcFormat ? *SrcFormat : tex->format;
    if (!ConvertPixelsToRgba8(fmt, static_cast<uint32_t>(SrcW), static_cast<uint32_t>(SrcH),
                              Pitch, Pixels, &tex->rgba, Palette)) {
        std::fprintf(stderr, "[RPSDL] ConvertPixelsToRgba8 FAILED fmt=%u (%dx%d pitch=%u)\n",
                     fmt, SrcW, SrcH, Pitch);
        return GR_GENERIC;
    }
    tex->width = SrcW;
    tex->height = SrcH;
    tex->dirty = true;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::BlitTexture(void* DstHandle, int DstLevel, void* SrcHandle, int SrcLevel) {
    (void)DstHandle; (void)DstLevel; (void)SrcHandle; (void)SrcLevel;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetRenderTarget(void* Handle, void* UnusedA, void* UnusedB) {
    (void)UnusedA; (void)UnusedB;
    renderTarget_ = Handle;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetRenderTarget(void* Handle) {
    if (Handle) *static_cast<void**>(Handle) = renderTarget_;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::BeginScene() {
    inScene_ = true;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::EndScene() {
    inScene_ = false;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::ResetRenderStatesToDefaults() {
    renderStates_.clear();
    renderStates_[D3DRS_ZENABLE] = 1;
    renderStates_[D3DRS_ZFUNC] = 4; // D3DCMP_LESSEQUAL
    renderStates_[D3DRS_ZWRITEENABLE] = 1;
    renderStates_[D3DRS_CULLMODE] = 3; // D3DCULL_CCW
    renderStates_[D3DRS_ALPHABLENDENABLE] = 0;
    renderStates_[D3DRS_ALPHATESTENABLE] = 0;
    renderStates_[D3DRS_ALPHAREF] = 0;
    renderStates_[D3DRS_FOGENABLE] = 0;
    renderStates_[D3DRS_SRCBLEND] = 5; // SRCALPHA
    renderStates_[D3DRS_DESTBLEND] = 6; // INVSRCALPHA
    renderStates_[D3DRS_LIGHTING] = 1;
    renderStates_[D3DRS_AMBIENT] = 0;
    renderStates_[D3DRS_COLORVERTEX] = 1;
    renderStates_[D3DRS_DIFFUSEMATERIALSOURCE] = 1;
    for (int i = 0; i < 8; ++i) {
        texStageStates_[i].clear();
        stageTextures_[i] = nullptr;
        SetIdentity4x4(texTransform_[i]);
    }
    renderStateDirty_ = true;
    ApplyGlRenderStates();
    return GR_OK;
}

void FRPSDL::ApplyGlRenderStates() {
#if defined(RPSDL_HAVE_OPENGL)
    if (!glContext_) return;

    auto getRs = [this](unsigned int key, unsigned int defVal) -> unsigned int {
        auto it = renderStates_.find(key);
        return (it != renderStates_.end()) ? it->second : defVal;
    };

    if (getRs(D3DRS_ZENABLE, 1) != 0) {
        glEnable(GL_DEPTH_TEST);
    } else {
        glDisable(GL_DEPTH_TEST);
    }
    glDepthMask(getRs(D3DRS_ZWRITEENABLE, 1) ? GL_TRUE : GL_FALSE);

    GLenum zfunc = GL_LEQUAL;
    switch (getRs(D3DRS_ZFUNC, 4)) {
    case 1: zfunc = GL_NEVER; break;
    case 2: zfunc = GL_LESS; break;
    case 3: zfunc = GL_EQUAL; break;
    case 4: zfunc = GL_LEQUAL; break;
    case 5: zfunc = GL_GREATER; break;
    case 6: zfunc = GL_NOTEQUAL; break;
    case 7: zfunc = GL_GEQUAL; break;
    case 8: zfunc = GL_ALWAYS; break;
    default: zfunc = GL_LEQUAL; break;
    }
    glDepthFunc(zfunc);

    if (getRs(D3DRS_ALPHABLENDENABLE, 0) != 0) {
        auto mapBlend = [](unsigned int b, GLenum fallback) -> GLenum {
            switch (b) {
            case 1:  return GL_ZERO;
            case 2:  return GL_ONE;
            case 3:  return GL_SRC_COLOR;
            case 4:  return GL_ONE_MINUS_SRC_COLOR;
            case 5:  return GL_SRC_ALPHA;
            case 6:  return GL_ONE_MINUS_SRC_ALPHA;
            case 7:  return GL_DST_ALPHA;
            case 8:  return GL_ONE_MINUS_DST_ALPHA;
            case 9:  return GL_DST_COLOR;
            case 10: return GL_ONE_MINUS_DST_COLOR;
            case 11: return GL_SRC_ALPHA_SATURATE;
            default: return fallback;
            }
        };
        glEnable(GL_BLEND);
        GLenum blendEq = GL_FUNC_ADD;
        switch (getRs(171u /*D3DRS_BLENDOP*/, 1u)) {
        case 2: blendEq = GL_FUNC_SUBTRACT; break;
        case 3: blendEq = GL_FUNC_REVERSE_SUBTRACT; break;
        default: blendEq = GL_FUNC_ADD; break;
        }
        glBlendEquation(blendEq);
        glBlendFunc(mapBlend(getRs(D3DRS_SRCBLEND, 5), GL_SRC_ALPHA),
                    mapBlend(getRs(D3DRS_DESTBLEND, 6), GL_ONE_MINUS_SRC_ALPHA));
    } else {
        glDisable(GL_BLEND);
    }

    switch (getRs(D3DRS_CULLMODE, 3)) {
    case 1: // D3DCULL_NONE
        glDisable(GL_CULL_FACE);
        break;
    case 2: // D3DCULL_CW (back-facing under GL's default CCW front face)
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        break;
    case 3: // D3DCULL_CCW (front-facing under GL's default CCW front face)
    default:
        glEnable(GL_CULL_FACE);
        glCullFace(GL_FRONT);
        break;
    }
    renderStateDirty_ = false;
#endif
}

GENRESULT DACOM_API FRPSDL::SetRenderState(D3DRENDERSTATETYPE State, int Value) {
    auto it = renderStates_.find(State);
    const unsigned int uv = static_cast<unsigned int>(Value);
    if (it == renderStates_.end() || it->second != uv) {
        renderStates_[State] = uv;
        renderStateDirty_ = true;
    }
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetRenderState(D3DRENDERSTATETYPE State, int* Out) {
    if (!Out) return GR_INVALID_PARMS;
    auto it = renderStates_.find(State);
    if (it != renderStates_.end()) {
        *Out = static_cast<int>(it->second);
        return GR_OK;
    }
    switch (State) {
    case D3DRS_ZENABLE:      *Out = 1; break;
    case D3DRS_ZWRITEENABLE: *Out = 1; break;
    case D3DRS_ZFUNC:        *Out = 4; break; // D3DCMP_LESSEQUAL
    case D3DRS_CULLMODE:     *Out = 3; break; // D3DCULL_CCW
    case D3DRS_LIGHTING:     *Out = 1; break;
    case D3DRS_SRCBLEND:     *Out = 2; break; // D3DBLEND_ONE
    case D3DRS_DESTBLEND:    *Out = 1; break; // D3DBLEND_ZERO
    default:                 *Out = 0; break;
    }
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetTextureStageState(int Stage, int Type, int Value) {
    if (Stage >= 0 && Stage < 8) texStageStates_[Stage][static_cast<unsigned int>(Type)] = static_cast<unsigned int>(Value);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetTextureStageState(int Stage, int Type, int* Out) {
    if (!Out || Stage < 0 || Stage >= 8) return GR_INVALID_PARMS;
    auto it = texStageStates_[Stage].find(static_cast<unsigned int>(Type));
    *Out = (it != texStageStates_[Stage].end()) ? static_cast<int>(it->second) : 0;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetTextureStageTransform(int Stage, const float* Matrix16) {
    if (Stage >= 0 && Stage < 8 && Matrix16) std::memcpy(texTransform_[Stage], Matrix16, sizeof(float) * 16);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetTextureStageTransform(int Stage, float* OutMatrix16) {
    if (Stage >= 0 && Stage < 8 && OutMatrix16) std::memcpy(OutMatrix16, texTransform_[Stage], sizeof(float) * 16);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetTextureStageTexture(int Stage, void* Handle) {
    if (Stage >= 0 && Stage < 8) stageTextures_[Stage] = Handle;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetTextureStageTexture(int Stage, void** OutHandle) {
    if (!OutHandle || Stage < 0 || Stage >= 8) return GR_INVALID_PARMS;
    *OutHandle = stageTextures_[Stage];
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::VerifyState() { return GR_OK; }

void FRPSDL::DrawGl(D3DPRIMITIVETYPE type,
                    unsigned int fvf,
                    const uint8_t* vbPtr,
                    uint32_t vbGlHandle,
                    unsigned int vbCount,
                    unsigned int startVertex,
                    const uint16_t* ibPtr,
                    uint32_t ibGlHandle,
                    unsigned int indexCount,
                    unsigned int startIndex) {
    stats_.drawCalls++;
    stats_.vertices += vbCount;
    stats_.primitives += CountPrimitives(type, ibPtr || ibGlHandle ? indexCount : vbCount);

#if defined(RPSDL_HAVE_OPENGL)
    if (!glContext_ || !shaderProg_) return;
    if (renderStateDirty_) {
        ApplyGlRenderStates();
    }
    glUseProgram(shaderProg_);

    auto getRsDraw = [this](unsigned int key, unsigned int defVal) -> unsigned int {
        auto it = renderStates_.find(key);
        return (it != renderStates_.end()) ? it->second : defVal;
    };
    const unsigned int betaCount = FvfBetaCount(fvf);
    const unsigned int vertexBlend = getRsDraw(151u /*D3DRS_VERTEXBLEND*/, 0u);
    const bool indexedBlend = (getRsDraw(167u /*D3DRS_INDEXEDVERTEXBLENDENABLE*/, 0u) != 0u);
    const bool doCpuSkinning = indexedBlend && (vertexBlend > 0u) && (betaCount >= 2u) &&
                               ((fvf & kFvfLastBetaUbyte4) != 0u) && (vbPtr != nullptr);

    float mv[16]{};
    SetIdentity4x4(mv);
    float mvp[16]{};
    if (IsFvfXyzRhw(fvf)) {
        const float w = (vpW_ > 0) ? static_cast<float>(vpW_) : 1.0f;
        const float h = (vpH_ > 0) ? static_cast<float>(vpH_) : 1.0f;
        const float l = static_cast<float>(vpX_);
        const float t = static_cast<float>(vpY_);
        mvp[0]  =  2.0f / w;
        mvp[3]  = -(2.0f * l + w) / w;
        mvp[5]  = -2.0f / h;
        mvp[7]  =  (2.0f * t + h) / h;
        mvp[10] =  2.0f;
        mvp[11] = -1.0f;
        mvp[15] =  1.0f;
    } else if (doCpuSkinning) {
        std::memcpy(mv, view_, sizeof(mv));
        MulMat4(proj_, mv, mvp);
    } else {
        MulMat4(view_, world_, mv);
        MulMat4(proj_, mv, mvp);
    }
    float mvpT[16]{};
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            mvpT[c * 4 + r] = mvp[r * 4 + c];
        }
    }
    if (uMvpLoc_ >= 0) glUniformMatrix4fv(uMvpLoc_, 1, GL_FALSE, mvpT);
    const bool isLit = (getRsDraw(D3DRS_LIGHTING, 1) != 0);
    const bool useLighting = isLit && !IsFvfXyzRhw(fvf) && ((fvf & kFvfNormal) != 0);
    if (uLightingEnableLoc_ >= 0) {
        glUniform1f(uLightingEnableLoc_, useLighting ? 1.0f : 0.0f);
    }
    if (useLighting) {
        if (uMvLoc_ >= 0) {
            float mvT[16]{};
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 4; ++c)
                    mvT[c * 4 + r] = mv[r * 4 + c];
            glUniformMatrix4fv(uMvLoc_, 1, GL_FALSE, mvT);
        }
        const bool colorVertex = (getRsDraw(D3DRS_COLORVERTEX, 1) != 0);
        const bool useVtxDiff = ((fvf & kFvfDiffuse) != 0) && colorVertex &&
                                (getRsDraw(D3DRS_DIFFUSEMATERIALSOURCE, 1) == 1u);
        if (uUseVertexDiffuseLoc_ >= 0) glUniform1f(uUseVertexDiffuseLoc_, useVtxDiff ? 1.0f : 0.0f);
        if (uMatDiffuseLoc_ >= 0) {
            glUniform4f(uMatDiffuseLoc_, material_.Diffuse.r, material_.Diffuse.g,
                        material_.Diffuse.b, material_.Diffuse.a);
        }
        if (uMatAmbientLoc_ >= 0) {
            glUniform3f(uMatAmbientLoc_, material_.Ambient.r, material_.Ambient.g, material_.Ambient.b);
        }
        if (uMatEmissiveLoc_ >= 0) {
            glUniform3f(uMatEmissiveLoc_, material_.Emissive.r, material_.Emissive.g, material_.Emissive.b);
        }
        if (uGlobalAmbientLoc_ >= 0) {
            const uint32_t amb = getRsDraw(D3DRS_AMBIENT, 0);
            glUniform3f(uGlobalAmbientLoc_,
                        static_cast<float>((amb >> 16) & 0xFFu) / 255.0f,
                        static_cast<float>((amb >> 8) & 0xFFu) / 255.0f,
                        static_cast<float>(amb & 0xFFu) / 255.0f);
        }
        float posType[8 * 4]{};
        float dirRange[8 * 4]{};
        float lDiff[8 * 3]{};
        float lAmb[8 * 3]{};
        float lAtten[8 * 3]{};
        int activeLights = 0;
        for (const auto& kv : lightEnabled_) {
            if (kv.second == 0 || activeLights >= 8) continue;
            auto litIt = lights_.find(kv.first);
            if (litIt == lights_.end()) continue;
            const D3DLIGHT8& L = litIt->second;
            const int i = activeLights++;
            posType[i * 4 + 0] = L.Position.x;
            posType[i * 4 + 1] = L.Position.y;
            posType[i * 4 + 2] = -L.Position.z;
            posType[i * 4 + 3] = static_cast<float>(L.Type);
            dirRange[i * 4 + 0] = L.Direction.x;
            dirRange[i * 4 + 1] = L.Direction.y;
            dirRange[i * 4 + 2] = -L.Direction.z;
            dirRange[i * 4 + 3] = L.Range;
            lDiff[i * 3 + 0] = L.Diffuse.r;
            lDiff[i * 3 + 1] = L.Diffuse.g;
            lDiff[i * 3 + 2] = L.Diffuse.b;
            lAmb[i * 3 + 0] = L.Ambient.r;
            lAmb[i * 3 + 1] = L.Ambient.g;
            lAmb[i * 3 + 2] = L.Ambient.b;
            lAtten[i * 3 + 0] = L.Attenuation0;
            lAtten[i * 3 + 1] = L.Attenuation1;
            lAtten[i * 3 + 2] = L.Attenuation2;
        }
        if (uLightPosTypeLoc_ >= 0) glUniform4fv(uLightPosTypeLoc_, 8, posType);
        if (uLightDirRangeLoc_ >= 0) glUniform4fv(uLightDirRangeLoc_, 8, dirRange);
        if (uLightDiffuseLoc_ >= 0) glUniform3fv(uLightDiffuseLoc_, 8, lDiff);
        if (uLightAmbientLoc_ >= 0) glUniform3fv(uLightAmbientLoc_, 8, lAmb);
        if (uLightAttenLoc_ >= 0) glUniform3fv(uLightAttenLoc_, 8, lAtten);
    } else if (uDiffuseLoc_ >= 0) {
        if (!isLit || (fvf & kFvfDiffuse) != 0) {
            glUniform4f(uDiffuseLoc_, 1.0f, 1.0f, 1.0f, 1.0f);
        } else {
            glUniform4f(uDiffuseLoc_, material_.Diffuse.r, material_.Diffuse.g,
                        material_.Diffuse.b, material_.Diffuse.a);
        }
    }
    if (uAlphaTestLoc_ >= 0) {
        const bool alphaTest = (getRsDraw(D3DRS_ALPHATESTENABLE, 0) != 0);
        glUniform1f(uAlphaTestLoc_, alphaTest ? 1.0f : 0.0f);
        if (uAlphaRefLoc_ >= 0) {
            const float ref = static_cast<float>(getRsDraw(D3DRS_ALPHAREF, 0) & 0xFFu) / 255.0f;
            glUniform1f(uAlphaRefLoc_, ref);
        }
        if (uAlphaFuncLoc_ >= 0) {
            glUniform1i(uAlphaFuncLoc_, static_cast<int>(getRsDraw(25u /*D3DRS_ALPHAFUNC*/, 7u)));
        }
    }
    if (uFogEnableLoc_ >= 0) {
        const bool fogOn = (getRsDraw(D3DRS_FOGENABLE, 0) != 0);
        glUniform1f(uFogEnableLoc_, fogOn ? 1.0f : 0.0f);
        if (fogOn) {
            const uint32_t fc = getRsDraw(D3DRS_FOGCOLOR, 0);
            if (uFogColorLoc_ >= 0) {
                glUniform3f(uFogColorLoc_,
                            static_cast<float>((fc >> 16) & 0xFFu) / 255.0f,
                            static_cast<float>((fc >> 8) & 0xFFu) / 255.0f,
                            static_cast<float>(fc & 0xFFu) / 255.0f);
            }
            const uint32_t fsBits = getRsDraw(D3DRS_FOGSTART, 0);
            const uint32_t feBits = getRsDraw(D3DRS_FOGEND, 0x3f800000u);
            float fStart = 0.0f, fEnd = 1.0f;
            std::memcpy(&fStart, &fsBits, sizeof(float));
            std::memcpy(&fEnd, &feBits, sizeof(float));
            if (uFogStartLoc_ >= 0) glUniform1f(uFogStartLoc_, fStart);
            if (uFogEndLoc_ >= 0) glUniform1f(uFogEndLoc_, fEnd);
        }
    }
    if (uTexTransformLoc_ >= 0) {
        auto ttf = texStageStates_[0].find(24u /*D3DTSS_TEXTURETRANSFORMFLAGS*/);
        const bool ttEnabled = (ttf != texStageStates_[0].end() && (ttf->second & 0xFFu) != 0u);
        float tt[16]{};
        if (ttEnabled) {
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 4; ++c)
                    tt[c * 4 + r] = texTransform_[0][r * 4 + c];
        } else {
            SetIdentity4x4(tt);
        }
        glUniformMatrix4fv(uTexTransformLoc_, 1, GL_FALSE, tt);
    }

    auto getTss = [&](int stage, unsigned int state, unsigned int defVal) -> unsigned int {
        auto it = texStageStates_[stage].find(state);
        return (it != texStageStates_[stage].end()) ? it->second : defVal;
    };
    auto uploadTex2D = [&](FTextureObj* t, int stage) -> GLuint {
        if (!t->glTex) glGenTextures(1, &t->glTex);
        glBindTexture(GL_TEXTURE_2D, t->glTex);
        const bool isNpot = ((t->width & (t->width - 1)) != 0) || ((t->height & (t->height - 1)) != 0);
        auto addrU = texStageStates_[stage].find(D3DTSS_ADDRESSU);
        auto addrV = texStageStates_[stage].find(D3DTSS_ADDRESSV);
        const GLint wrapS = (isNpot || (addrU != texStageStates_[stage].end() && addrU->second == 3u))
                                ? GL_CLAMP_TO_EDGE
                                : GL_REPEAT;
        const GLint wrapT = (isNpot || (addrV != texStageStates_[stage].end() && addrV->second == 3u))
                                ? GL_CLAMP_TO_EDGE
                                : GL_REPEAT;
        if (t->cachedWrapS != wrapS) {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapS);
            t->cachedWrapS = wrapS;
        }
        if (t->cachedWrapT != wrapT) {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapT);
            t->cachedWrapT = wrapT;
        }
        if (t->dirty && !t->rgba.empty()) {
            if (!t->filterSet) {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                t->filterSet = true;
            }
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t->width, t->height, 0,
                         GL_RGBA, GL_UNSIGNED_BYTE, t->rgba.data());
            std::vector<uint8_t>().swap(t->rgba);
            t->dirty = false;
        }
        return t->glTex;
    };
    auto uploadCubemap = [&](FTextureObj* t) -> GLuint {
        if (!t->glTex) glGenTextures(1, &t->glTex);
        glBindTexture(GL_TEXTURE_CUBE_MAP, t->glTex);
        if (!t->filterSet) {
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            t->filterSet = true;
        }
        if (t->dirty) {
            for (int f = 0; f < 6; ++f) {
                if (!t->cubeFaces[f].empty()) {
                    glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, 0, GL_RGBA,
                                 t->width, t->height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                                 t->cubeFaces[f].data());
                    std::vector<uint8_t>().swap(t->cubeFaces[f]);
                }
            }
            t->dirty = false;
        }
        return t->glTex;
    };

    const unsigned int texCount = (fvf & kFvfTexMask) >> 8;
    const unsigned int rawColorOp = getTss(0, 1u /*D3DTSS_COLOROP*/, 4u /*MODULATE*/);
    const unsigned int rawColorArg1 = getTss(0, 2u /*D3DTSS_COLORARG1*/, 2u /*TEXTURE*/) & 0x3Fu;
    const unsigned int rawColorArg2 = getTss(0, 3u /*D3DTSS_COLORARG2*/, 1u /*CURRENT*/) & 0x3Fu;
    const unsigned int rawAlphaOp = getTss(0, 4u /*D3DTSS_ALPHAOP*/, 2u /*SELECTARG1*/);
    const unsigned int rawAlphaArg1 = getTss(0, 5u /*D3DTSS_ALPHAARG1*/, 2u /*TEXTURE*/) & 0x3Fu;
    const unsigned int rawAlphaArg2 = getTss(0, 6u /*D3DTSS_ALPHAARG2*/, 1u /*CURRENT*/) & 0x3Fu;
    const bool stage0Disabled = (rawColorOp == 1u /*D3DTOP_DISABLE*/);

    FTextureObj* tex0Obj = nullptr;
    if (stageTextures_[0] != nullptr) {
        auto tit = textures_.find(stageTextures_[0]);
        if (tit != textures_.end()) tex0Obj = tit->second;
    }
    const bool stage0IsCube = (!stage0Disabled && tex0Obj != nullptr && tex0Obj->isCubemap);
    const bool hasStage0Tex = (!stage0Disabled && !stage0IsCube && texCount > 0 && tex0Obj != nullptr);

    GLuint texId = whiteTex_;
    GLuint cube0Id = whiteCubeTex_;
    if (stage0IsCube) {
        glActiveTexture(GL_TEXTURE2);
        cube0Id = uploadCubemap(tex0Obj);
    } else if (hasStage0Tex) {
        glActiveTexture(GL_TEXTURE0);
        texId = uploadTex2D(tex0Obj, 0);
    }
    const bool boundRealTex = stage0IsCube || (texId != whiteTex_);
    unsigned int effColorOp = rawColorOp;
    unsigned int effColorArg1 = rawColorArg1;
    unsigned int effAlphaOp = rawAlphaOp;
    unsigned int effAlphaArg1 = rawAlphaArg1;
    if (!boundRealTex) {
        if (effColorOp == 2u /*SELECTARG1*/ && (effColorArg1 & 0x0Fu) == 2u /*TEXTURE*/) {
            effColorArg1 = (effColorArg1 & 0x30u) | 0u /*DIFFUSE*/;
        }
        if (effAlphaOp == 2u /*SELECTARG1*/ && (effAlphaArg1 & 0x0Fu) == 2u /*TEXTURE*/) {
            effAlphaArg1 = (effAlphaArg1 & 0x30u) | 0u /*DIFFUSE*/;
        }
    }
    if (uColorOpLoc_ >= 0) glUniform1i(uColorOpLoc_, static_cast<int>(effColorOp));
    if (uColorArg1Loc_ >= 0) glUniform1i(uColorArg1Loc_, static_cast<int>(effColorArg1));
    if (uColorArg2Loc_ >= 0) glUniform1i(uColorArg2Loc_, static_cast<int>(rawColorArg2));
    if (uAlphaOpLoc_ >= 0) glUniform1i(uAlphaOpLoc_, static_cast<int>(effAlphaOp));
    if (uAlphaArg1Loc_ >= 0) glUniform1i(uAlphaArg1Loc_, static_cast<int>(effAlphaArg1));
    if (uAlphaArg2Loc_ >= 0) glUniform1i(uAlphaArg2Loc_, static_cast<int>(rawAlphaArg2));
    if (uTextureFactorLoc_ >= 0) {
        const uint32_t tf = getRsDraw(60u /*D3DRS_TEXTUREFACTOR*/, 0xFFFFFFFFu);
        glUniform4f(uTextureFactorLoc_,
                    static_cast<float>((tf >> 16) & 0xFFu) / 255.0f,
                    static_cast<float>((tf >> 8) & 0xFFu) / 255.0f,
                    static_cast<float>(tf & 0xFFu) / 255.0f,
                    static_cast<float>((tf >> 24) & 0xFFu) / 255.0f);
    }

    // Stage 1 (e.g. envmapglass / envmapbasic reflection over textured base pass)
    const unsigned int rawColorOp1 = getTss(1, 1u /*D3DTSS_COLOROP*/, 1u /*DISABLE*/);
    const unsigned int rawColorArg1_1 = getTss(1, 2u, 2u /*TEXTURE*/) & 0x3Fu;
    const unsigned int rawColorArg2_1 = getTss(1, 3u, 1u /*CURRENT*/) & 0x3Fu;
    const unsigned int rawAlphaOp1 = getTss(1, 4u /*D3DTSS_ALPHAOP*/, 2u /*SELECTARG1*/);
    const unsigned int rawAlphaArg1_1 = getTss(1, 5u, 2u /*TEXTURE*/) & 0x3Fu;
    const unsigned int rawAlphaArg2_1 = getTss(1, 6u, 1u /*CURRENT*/) & 0x3Fu;
    FTextureObj* tex1Obj = nullptr;
    if (stageTextures_[1] != nullptr) {
        auto tit = textures_.find(stageTextures_[1]);
        if (tit != textures_.end()) tex1Obj = tit->second;
    }
    int stage1Mode = 0;
    GLuint tex1Id = whiteTex_;
    GLuint cube1Id = whiteCubeTex_;
    if (rawColorOp1 != 1u /*D3DTOP_DISABLE*/ && tex1Obj != nullptr) {
        if (tex1Obj->isCubemap) {
            glActiveTexture(GL_TEXTURE3);
            cube1Id = uploadCubemap(tex1Obj);
            stage1Mode = 2;
        } else if (texCount > 0) {
            glActiveTexture(GL_TEXTURE1);
            tex1Id = uploadTex2D(tex1Obj, 1);
            stage1Mode = 1;
        }
    }
    if (uStage0IsCubeLoc_ >= 0) glUniform1i(uStage0IsCubeLoc_, stage0IsCube ? 1 : 0);
    if (uStage1ModeLoc_ >= 0) glUniform1i(uStage1ModeLoc_, stage1Mode);
    if (stage1Mode != 0) {
        if (uColorOp1Loc_ >= 0) glUniform1i(uColorOp1Loc_, static_cast<int>(rawColorOp1));
        if (uColorArg1_1Loc_ >= 0) glUniform1i(uColorArg1_1Loc_, static_cast<int>(rawColorArg1_1));
        if (uColorArg2_1Loc_ >= 0) glUniform1i(uColorArg2_1Loc_, static_cast<int>(rawColorArg2_1));
        if (uAlphaOp1Loc_ >= 0) glUniform1i(uAlphaOp1Loc_, static_cast<int>(rawAlphaOp1));
        if (uAlphaArg1_1Loc_ >= 0) glUniform1i(uAlphaArg1_1Loc_, static_cast<int>(rawAlphaArg1_1));
        if (uAlphaArg2_1Loc_ >= 0) glUniform1i(uAlphaArg2_1Loc_, static_cast<int>(rawAlphaArg2_1));
    }

    // Bind dedicated texture units (never share sampler2D and samplerCube on one unit in GLES2)
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, tex1Id);
    if (uTex1Loc_ >= 0) glUniform1i(uTex1Loc_, 1);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_CUBE_MAP, cube0Id);
    if (uCube0Loc_ >= 0) glUniform1i(uCube0Loc_, 2);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_CUBE_MAP, cube1Id);
    if (uCube1Loc_ >= 0) glUniform1i(uCube1Loc_, 3);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texId);
    if (uTexLoc_ >= 0) glUniform1i(uTexLoc_, 0);

    unsigned int stride = ComputeFvfStride(fvf);
    const unsigned int posBytes = FvfPositionBytes(fvf);
    GLuint vboToBind = vbGlHandle ? vbGlHandle : dynamicVbo_;
    size_t baseOffset = static_cast<size_t>(startVertex) * stride;
    if (doCpuSkinning) {
        unsigned int minIdx = 0;
        unsigned int maxIdx = 0;
        bool validRange = false;
        if (ibPtr && indexCount > 0) {
            minIdx = ibPtr[startIndex];
            maxIdx = minIdx;
            for (unsigned int i = 1; i < indexCount; ++i) {
                const unsigned int ix = ibPtr[startIndex + i];
                if (ix < minIdx) minIdx = ix;
                if (ix > maxIdx) maxIdx = ix;
            }
            validRange = true;
        } else if (vbCount > 0) {
            minIdx = 0;
            maxIdx = vbCount - 1;
            validRange = true;
        }
        if (validRange) {
            const size_t outVerts = static_cast<size_t>(maxIdx) + 1;
            const size_t needBytes = outVerts * stride;
            if (skinnedScratch_.size() < needBytes) {
                skinnedScratch_.resize(needBytes);
            }
            const unsigned int numExplicitWeights = std::min(betaCount - 1u, vertexBlend);
            const unsigned int numWeights = std::min(numExplicitWeights + 1u, 4u);
            const unsigned int idxOff = 12u + (betaCount - 1u) * 4u;
            for (unsigned int v = minIdx; v <= maxIdx; ++v) {
                const uint8_t* srcV = vbPtr + static_cast<size_t>(startVertex + v) * stride;
                uint8_t* dstV = skinnedScratch_.data() + static_cast<size_t>(v) * stride;
                std::memcpy(dstV, srcV, stride);
                float p[3];
                std::memcpy(p, srcV, sizeof(p));
                float w[4]{0.0f, 0.0f, 0.0f, 0.0f};
                float sumW = 0.0f;
                for (unsigned int k = 0; k < numExplicitWeights; ++k) {
                    std::memcpy(&w[k], srcV + 12u + k * 4u, sizeof(float));
                    sumW += w[k];
                }
                w[numExplicitWeights] = 1.0f - sumW;
                uint8_t bIdx[4]{0, 0, 0, 0};
                std::memcpy(bIdx, srcV + idxOff, 4);

                float outP[3]{0.0f, 0.0f, 0.0f};
                for (unsigned int k = 0; k < numWeights; ++k) {
                    const float wk = w[k];
                    if (wk == 0.0f) continue;
                    const int pal = (bIdx[k] < kMaxWorldPalette) ? static_cast<int>(bIdx[k]) : 0;
                    const float* m = worldPalette_[pal];
                    outP[0] += wk * (m[0] * p[0] + m[1] * p[1] + m[2] * p[2] + m[3]);
                    outP[1] += wk * (m[4] * p[0] + m[5] * p[1] + m[6] * p[2] + m[7]);
                    outP[2] += wk * (m[8] * p[0] + m[9] * p[1] + m[10] * p[2] + m[11]);
                }
                std::memcpy(dstV, outP, sizeof(outP));

                if (fvf & kFvfNormal) {
                    float n[3];
                    std::memcpy(n, srcV + posBytes, sizeof(n));
                    float outN[3]{0.0f, 0.0f, 0.0f};
                    for (unsigned int k = 0; k < numWeights; ++k) {
                        const float wk = w[k];
                        if (wk == 0.0f) continue;
                        const int pal = (bIdx[k] < kMaxWorldPalette) ? static_cast<int>(bIdx[k]) : 0;
                        const float* m = worldPalette_[pal];
                        outN[0] += wk * (m[0] * n[0] + m[1] * n[1] + m[2] * n[2]);
                        outN[1] += wk * (m[4] * n[0] + m[5] * n[1] + m[6] * n[2]);
                        outN[2] += wk * (m[8] * n[0] + m[9] * n[1] + m[10] * n[2]);
                    }
                    const float len = std::sqrt(outN[0] * outN[0] + outN[1] * outN[1] + outN[2] * outN[2]);
                    if (len > 1.0e-6f) {
                        const float inv = 1.0f / len;
                        outN[0] *= inv; outN[1] *= inv; outN[2] *= inv;
                    }
                    std::memcpy(dstV + posBytes, outN, sizeof(outN));
                }
            }
            glBindBuffer(GL_ARRAY_BUFFER, dynamicVbo_);
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(needBytes), skinnedScratch_.data(), GL_STREAM_DRAW);
            baseOffset = 0;
        } else {
            glBindBuffer(GL_ARRAY_BUFFER, vboToBind);
        }
    } else {
        glBindBuffer(GL_ARRAY_BUFFER, vboToBind);
        if (!vbGlHandle && vbPtr && vbCount > 0) {
            const size_t needBytes = static_cast<size_t>(startVertex + vbCount) * stride;
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(needBytes), vbPtr, GL_STREAM_DRAW);
        }
    }

    unsigned int off = 0;
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(stride),
                          reinterpret_cast<const void*>(baseOffset + off));
    off += posBytes;
    if (fvf & kFvfNormal) {
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(stride),
                              reinterpret_cast<const void*>(baseOffset + off));
        off += 12;
    } else {
        glDisableVertexAttribArray(3);
        glVertexAttrib3f(3, 0.0f, 0.0f, 1.0f);
    }
    if (fvf & kFvfDiffuse) {
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, static_cast<GLsizei>(stride),
                              reinterpret_cast<const void*>(baseOffset + off));
        off += 4;
    } else {
        glDisableVertexAttribArray(1);
        glVertexAttrib4f(1, 1.0f, 1.0f, 1.0f, 1.0f);
    }
    if (fvf & kFvfSpecular) off += 4;
    if ((fvf & kFvfTexMask) != 0) {
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(stride),
                              reinterpret_cast<const void*>(baseOffset + off));
    } else {
        glDisableVertexAttribArray(2);
        glVertexAttrib2f(2, 0.0f, 0.0f);
    }

    GLenum mode = ToGlPrimitive(type);
    if (ibPtr || ibGlHandle) {
        GLuint iboToBind = ibGlHandle ? ibGlHandle : dynamicIbo_;
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, iboToBind);
        if (!ibGlHandle && ibPtr && indexCount > 0) {
            const size_t needBytes = static_cast<size_t>(startIndex + indexCount) * sizeof(uint16_t);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(needBytes), ibPtr, GL_STREAM_DRAW);
        }
        glDrawElements(mode, static_cast<GLsizei>(indexCount), GL_UNSIGNED_SHORT,
                       reinterpret_cast<const void*>(static_cast<size_t>(startIndex) * sizeof(uint16_t)));
    } else {
        glDrawArrays(mode, 0, static_cast<GLsizei>(vbCount));
    }
#else
    (void)fvf; (void)vbPtr; (void)vbGlHandle; (void)startVertex;
    (void)ibGlHandle; (void)startIndex;
#endif
}

GENRESULT DACOM_API FRPSDL::DrawPrimitive(unsigned long Prim, unsigned int Fvf, const void* Verts,
                                          unsigned int Count, void* Unused) {
    (void)Unused;
    DrawGl(static_cast<D3DPRIMITIVETYPE>(Prim), Fvf, static_cast<const uint8_t*>(Verts), 0, Count, 0, nullptr, 0, 0, 0);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::DrawIndexedPrimitiveUp(unsigned long Prim, unsigned int Fvf, const void* Verts,
                                                   unsigned int VertCount, const void* Indices,
                                                   unsigned int IndexCount, unsigned long Unused) {
    (void)Unused;
    DrawGl(static_cast<D3DPRIMITIVETYPE>(Prim), Fvf, static_cast<const uint8_t*>(Verts), 0, VertCount, 0,
           static_cast<const uint16_t*>(Indices), 0, IndexCount, 0);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::DrawPrimitiveVb(unsigned long Prim, void* Vb, unsigned int StartVertex,
                                            unsigned int Count, void* Unused) {
    (void)Unused;
    auto it = vertexBuffers_.find(Vb);
    if (it == vertexBuffers_.end()) return GR_GENERIC;
    FVertexBufferObj* vbo = it->second;
#if defined(RPSDL_HAVE_OPENGL)
    if (glContext_ && vbo->dirty && !vbo->data.empty()) {
        if (!vbo->glVbo) glGenBuffers(1, &vbo->glVbo);
        glBindBuffer(GL_ARRAY_BUFFER, vbo->glVbo);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vbo->data.size()), vbo->data.data(), GL_STATIC_DRAW);
        vbo->dirty = false;
    }
#endif
    DrawGl(static_cast<D3DPRIMITIVETYPE>(Prim), vbo->fvf, vbo->data.data(), vbo->glVbo, Count, StartVertex, nullptr, 0, 0, 0);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::DrawIndexedPrimitiveVb(unsigned long Prim, void* Vb, unsigned int BaseVertex,
                                                   unsigned int NumVerts, const void* Indices,
                                                   unsigned int IndexCount, unsigned long Unused) {
    (void)Unused;
    auto it = vertexBuffers_.find(Vb);
    if (it == vertexBuffers_.end()) return GR_GENERIC;
    FVertexBufferObj* vbo = it->second;
#if defined(RPSDL_HAVE_OPENGL)
    if (glContext_ && vbo->dirty && !vbo->data.empty()) {
        if (!vbo->glVbo) glGenBuffers(1, &vbo->glVbo);
        glBindBuffer(GL_ARRAY_BUFFER, vbo->glVbo);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vbo->data.size()), vbo->data.data(), GL_STATIC_DRAW);
        vbo->dirty = false;
    }
#endif
    DrawGl(static_cast<D3DPRIMITIVETYPE>(Prim), vbo->fvf, vbo->data.data(), vbo->glVbo, NumVerts, BaseVertex,
           static_cast<const uint16_t*>(Indices), 0, IndexCount, 0);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::AddLight(void* Handle) {
    if (Handle) {
        lights_[Handle] = *static_cast<const D3DLIGHT8*>(Handle);
        lightEnabled_[Handle] = 1;
    }
    return GR_OK;
}
GENRESULT DACOM_API FRPSDL::RemoveLight(void* Handle) { lightEnabled_.erase(Handle); return GR_OK; }
GENRESULT DACOM_API FRPSDL::UpdateLight(void* Handle) {
    if (Handle) {
        lights_[Handle] = *static_cast<const D3DLIGHT8*>(Handle);
    }
    return GR_OK;
}
GENRESULT DACOM_API FRPSDL::SetWorldN(int Index, const float* M12) {
    if (Index == 0) return SetWorld(M12);
    if (Index > 0 && Index < kMaxWorldPalette && M12) {
        M12ToM16(M12, worldPalette_[Index]);
    }
    return GR_OK;
}

// IVertexBufferManager
GENRESULT DACOM_API FRPSDL::VbMgrInit(void* A, void* B, void* C, void* D) {
    (void)A; (void)B; (void)C; (void)D;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::VbMgrReleaseAll() {
    for (auto* vb : transientLocks_) {
        vertexBuffers_.erase(vb);
#if defined(RPSDL_HAVE_OPENGL)
        if (glContext_ && vb->glVbo) glDeleteBuffers(1, &vb->glVbo);
#endif
        delete vb;
    }
    transientLocks_.clear();
    transientLockCursor_ = 0;
    lastLockedVb_ = nullptr;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::LockVertexMemory(unsigned int Fvf, unsigned int Count, FVertexMemoryLock* Out) {
    if (!Out) return GR_INVALID_PARMS;
    FVertexBufferObj* vb = nullptr;
    if (transientLockCursor_ < transientLocks_.size()) {
        vb = transientLocks_[transientLockCursor_++];
    } else {
        vb = new FVertexBufferObj();
        vertexBuffers_[vb] = vb;
        transientLocks_.push_back(vb);
        transientLockCursor_ = transientLocks_.size();
    }
    vb->fvf = Fvf;
    vb->capacity = Count;
    vb->stride = ComputeFvfStride(Fvf);
    const size_t needed = static_cast<size_t>(Count) * vb->stride;
    if (vb->data.size() < needed) {
        vb->data.resize(needed, 0);
    }
    vb->dirty = true;
    lastLockedVb_ = vb;
    selectedVb_ = vb;

    Out->Listing.VertexBuffer = vb;
    Out->Listing.Fvf = Fvf;
    Out->Listing.BaseVertex = 0;
    Out->Vertices = vb->data.data();
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::UnlockVertexMemory(FVertexMemoryLock* Out) {
    if (Out && Out->Listing.VertexBuffer) {
        auto it = vertexBuffers_.find(Out->Listing.VertexBuffer);
        if (it != vertexBuffers_.end()) it->second->dirty = true;
    }
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::UnsupportedManagerOperation() { return static_cast<GENRESULT>(0xFFFFFFF9); }

GENRESULT DACOM_API FRPSDL::CopyVertexData(void* Dest, unsigned int Fvf, const FRpVertexSrcDesc* Source,
                                           unsigned int StartVertex, unsigned int Count) {
    if (!Dest || !Source) return GR_INVALID_PARMS;
    return CopyVertexDescToBuffer(static_cast<uint8_t*>(Dest), Fvf, StartVertex, Source, StartVertex, Count)
        ? GR_OK : GR_GENERIC;
}

FIndexBufferObj* FRPSDL::ResolveIb(void* Handle) {
    if (Handle == reinterpret_cast<void*>(static_cast<intptr_t>(-1)) ||
        Handle == reinterpret_cast<void*>(static_cast<uintptr_t>(0xFFFFFFFFu))) {
        return &scratchIb_;
    }
    auto it = indexBuffers_.find(Handle);
    return (it != indexBuffers_.end()) ? it->second : nullptr;
}

FVertexBufferObj* FRPSDL::ResolveVb(void* Handle) {
    if (Handle == reinterpret_cast<void*>(static_cast<intptr_t>(-1)) ||
        Handle == reinterpret_cast<void*>(static_cast<uintptr_t>(0xFFFFFFFFu))) {
        return &scratchVb_;
    }
    auto it = vertexBuffers_.find(Handle);
    return (it != vertexBuffers_.end()) ? it->second : nullptr;
}

// IRPDraw
GENRESULT DACOM_API FRPSDL::DrawIndexedPrimitive(unsigned long Prim, unsigned int MinIndex,
                                                 unsigned int NumVertices, unsigned int StartIndex,
                                                 unsigned int Count) {
    void* activeVbHandle = selectedVb_ ? selectedVb_ : lastLockedVb_;
    FVertexBufferObj* vbo = ResolveVb(activeVbHandle);
    FIndexBufferObj* ibo = ResolveIb(selectedIb_);
    if (!vbo || !ibo) {
        stats_.drawCalls++;
        stats_.vertices += NumVertices;
        stats_.primitives += CountPrimitives(static_cast<D3DPRIMITIVETYPE>(Prim), Count);
        return GR_OK;
    }
#if defined(RPSDL_HAVE_OPENGL)
    if (glContext_) {
        if (vbo->dirty && !vbo->data.empty()) {
            if (!vbo->glVbo) glGenBuffers(1, &vbo->glVbo);
            glBindBuffer(GL_ARRAY_BUFFER, vbo->glVbo);
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vbo->data.size()), vbo->data.data(),
                         (vbo == lastLockedVb_ || vbo == &scratchVb_) ? GL_STREAM_DRAW : GL_STATIC_DRAW);
            vbo->dirty = false;
        }
        if (ibo->dirty && !ibo->data.empty()) {
            if (!ibo->glIbo) glGenBuffers(1, &ibo->glIbo);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo->glIbo);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                         static_cast<GLsizeiptr>(ibo->data.size() * sizeof(uint16_t)),
                         ibo->data.data(),
                         (ibo == &scratchIb_) ? GL_STREAM_DRAW : GL_STATIC_DRAW);
            ibo->dirty = false;
        }
    }
#endif
    (void)MinIndex;
    DrawGl(static_cast<D3DPRIMITIVETYPE>(Prim), vbo->fvf, vbo->data.data(), vbo->glVbo,
           NumVertices, selectedIbBaseVertex_, ibo->data.data(), ibo->glIbo, Count, StartIndex);
    return GR_OK;
}

// IRPIndexBuffer
GENRESULT DACOM_API FRPSDL::CreateIb(unsigned int Count, unsigned int** Out, unsigned int Flags) {
    (void)Flags;
    if (!Out) return GR_INVALID_PARMS;
    auto* ibo = new FIndexBufferObj();
    ibo->capacity = Count;
    ibo->data.resize(Count, 0);
    indexBuffers_[ibo] = ibo;
    *Out = reinterpret_cast<unsigned int*>(ibo);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::DestroyIb(void** Handle) {
    if (!Handle || !*Handle) return GR_OK;
    auto it = indexBuffers_.find(*Handle);
    if (it != indexBuffers_.end()) {
#if defined(RPSDL_HAVE_OPENGL)
        if (glContext_ && it->second->glIbo) glDeleteBuffers(1, &it->second->glIbo);
#endif
        delete it->second;
        indexBuffers_.erase(it);
    }
    *Handle = nullptr;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::ResizeIb(void* Handle, unsigned int Count) {
    FIndexBufferObj* ibo = ResolveIb(Handle);
    if (!ibo) return GR_GENERIC;
    ibo->capacity = Count;
    ibo->data.resize(Count, 0);
    ibo->dirty = true;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::CopyIndices(void* Handle, unsigned int* OutOffset,
                                        const unsigned short* SrcData, unsigned int Count) {
    FIndexBufferObj* ibo = ResolveIb(Handle);
    if (!ibo || !SrcData) return GR_GENERIC;
    unsigned int base = (ibo == &scratchIb_) ? 0u : (OutOffset ? *OutOffset : 0u);
    if (ibo == &scratchIb_ && OutOffset) *OutOffset = 0u;
    if (base + Count > ibo->capacity || ibo->data.size() < base + Count) {
        ibo->capacity = base + Count;
        ibo->data.resize(ibo->capacity, 0);
    }
    std::memcpy(&ibo->data[base], SrcData, static_cast<size_t>(Count) * sizeof(uint16_t));
    ibo->dirty = true;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::LockIb(void* Handle, unsigned int* Offset, void** Out, unsigned int Count) {
    FIndexBufferObj* ibo = ResolveIb(Handle);
    if (!ibo || !Out) return GR_GENERIC;
    if (Count > ibo->capacity || ibo->data.size() < Count) {
        ibo->capacity = Count;
        ibo->data.resize(Count, 0);
    }
    if (Offset) *Offset = 0;
    *Out = ibo->data.data();
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::UnlockIb(void* Handle) {
    FIndexBufferObj* ibo = ResolveIb(Handle);
    if (ibo) ibo->dirty = true;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SelectIb(void* Handle, unsigned int BaseVertexIndex,
                                     unsigned int Unused3, unsigned int Unused4) {
    (void)Unused3; (void)Unused4;
    if (!ResolveIb(Handle)) return GR_GENERIC;
    selectedIb_ = Handle;
    selectedIbBaseVertex_ = BaseVertexIndex;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetIbCapacity(void* Handle, unsigned int* OutCapacity) {
    FIndexBufferObj* ibo = ResolveIb(Handle);
    if (!ibo || !OutCapacity) return GR_GENERIC;
    *OutCapacity = ibo->capacity;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::IsIbValid(void* Handle) {
    // Retail RP8 FDirectX8::IsIbValid returns 1 when valid, GR_OK (0) when invalid.
    return ResolveIb(Handle) ? static_cast<GENRESULT>(1) : GR_OK;
}

// IRPVertexBuffer
GENRESULT DACOM_API FRPSDL::CreateVb(unsigned int Fvf, unsigned int Count, unsigned int** Out,
                                     unsigned int Flags) {
    (void)Flags;
    if (!Out) return GR_INVALID_PARMS;
    auto* vbo = new FVertexBufferObj();
    vbo->fvf = Fvf;
    vbo->capacity = Count;
    vbo->stride = ComputeFvfStride(Fvf);
    vbo->data.resize(static_cast<size_t>(Count) * vbo->stride, 0);
    vertexBuffers_[vbo] = vbo;
    *Out = reinterpret_cast<unsigned int*>(vbo);
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::DestroyVb(void** Handle) {
    if (!Handle || !*Handle) return GR_OK;
    auto it = vertexBuffers_.find(*Handle);
    if (it != vertexBuffers_.end()) {
#if defined(RPSDL_HAVE_OPENGL)
        if (glContext_ && it->second->glVbo) glDeleteBuffers(1, &it->second->glVbo);
#endif
        delete it->second;
        vertexBuffers_.erase(it);
    }
    *Handle = nullptr;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::ResizeVb(void* Handle, unsigned int Fvf, unsigned int Count) {
    FVertexBufferObj* vbo = ResolveVb(Handle);
    if (!vbo) return GR_GENERIC;
    vbo->fvf = Fvf;
    vbo->capacity = Count;
    vbo->stride = ComputeFvfStride(Fvf);
    vbo->data.resize(static_cast<size_t>(Count) * vbo->stride, 0);
    vbo->dirty = true;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::CopyVertices(void* Handle, unsigned int* OutOffset,
                                         const FRpVertexSrcDesc* SrcData,
                                         unsigned int StartVertex, unsigned int Count) {
    FVertexBufferObj* vbo = ResolveVb(Handle);
    if (!vbo || !SrcData) return GR_GENERIC;
    unsigned int base = OutOffset ? *OutOffset : 0;
    if (vbo == &scratchVb_) {
        vbo->fvf = SrcData->SrcFvf;
        vbo->stride = ComputeFvfStride(vbo->fvf);
        base = 0;
        if (OutOffset) *OutOffset = 0;
    }
    const size_t needBytes = static_cast<size_t>(base + Count) * vbo->stride;
    if (base + Count > vbo->capacity || vbo->data.size() < needBytes) {
        if (base + Count > vbo->capacity) vbo->capacity = base + Count;
        if (vbo->data.size() < needBytes) vbo->data.resize(needBytes, 0);
    }
    if (!CopyVertexDescToBuffer(vbo->data.data(), vbo->fvf, base, SrcData, StartVertex, Count)) {
        return GR_GENERIC;
    }
    vbo->dirty = true;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::LockVb(void* Handle, unsigned int* Offset, void** Out, unsigned int Count) {
    FVertexBufferObj* vbo = ResolveVb(Handle);
    if (!vbo || !Out) return GR_GENERIC;
    if (Count > vbo->capacity) {
        vbo->capacity = Count;
        vbo->data.resize(static_cast<size_t>(Count) * vbo->stride, 0);
    }
    if (Offset) *Offset = 0;
    *Out = vbo->data.data();
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::UnlockVb(void* Handle) {
    FVertexBufferObj* vbo = ResolveVb(Handle);
    if (vbo) vbo->dirty = true;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::UnsupportedVertexBufferOperation(void* Handle) {
    (void)Handle;
    return static_cast<GENRESULT>(0xFFFFFFF9);
}

GENRESULT DACOM_API FRPSDL::SelectVb(void* Handle) {
    if (!ResolveVb(Handle)) return GR_GENERIC;
    selectedVb_ = Handle;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetVbInfo(void* Handle, unsigned int* OutFvf, unsigned int* OutCount) {
    FVertexBufferObj* vbo = ResolveVb(Handle);
    if (!vbo) return GR_GENERIC;
    if (OutFvf) *OutFvf = vbo->fvf;
    if (OutCount) *OutCount = vbo->capacity;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::IsVbValid(void* Handle) {
    // Retail RP8 FDirectX8::IsVbValid returns 1 when valid, GR_OK (0) when invalid.
    return ResolveVb(Handle) ? static_cast<GENRESULT>(1) : GR_OK;
}

// IGammaControl
GENRESULT DACOM_API FRPSDL::SetGammaFunction(unsigned int Channel, float Gamma, float Offset,
                                             float Contrast, float Bias) {
    (void)Channel; (void)Gamma; (void)Offset; (void)Contrast; (void)Bias;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetGammaRamp(unsigned int Flags, const unsigned short* Ramp) {
    (void)Flags;
    if (Ramp) std::memcpy(gammaRamp_, Ramp, sizeof(gammaRamp_));
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetGammaRamp(unsigned int Flags, unsigned short* OutRamp) {
    (void)Flags;
    if (OutRamp) std::memcpy(OutRamp, gammaRamp_, sizeof(gammaRamp_));
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::SetGammaEnable(unsigned char Enable) {
    gammaEnable_ = Enable;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetGammaEnable() {
    return static_cast<GENRESULT>(gammaEnable_);
}

// IRPTexture
GENRESULT DACOM_API FRPSDL::PrintScreen(void* FileSystem, const char* Path) {
    (void)FileSystem; (void)Path;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::LoadTexture(IFileSystem* FileSystem, const char* Path, void** OutHandle) {
    if (!FileSystem || !Path || !OutHandle) return GR_INVALID_PARMS;
    *OutHandle = nullptr;

    FFileSystemDesc desc{};
    desc.Size = 0x34;
    desc.ComponentName = "FileSystem";
    desc.Path = Path;
    desc.Access = 0x80000000u;
    desc.ShareMode = 1;
    desc.Creation = 3;
    desc.Flags = 0x08000080u;
    desc.Field30 = static_cast<unsigned long>(-1);

    intptr_t file = FileSystem->OpenByDesc(&desc);
    if (file == -1) return static_cast<GENRESULT>(-7);

    unsigned long fileSize = FileSystem->GetSize(static_cast<unsigned long>(file), nullptr);
    if (fileSize == 0 || fileSize == static_cast<unsigned long>(-1)) {
        FileSystem->CloseFile(static_cast<unsigned long>(file));
        return GR_GENERIC;
    }

    std::vector<uint8_t> bytes(fileSize);
    unsigned long bytesRead = 0;
    int ok = FileSystem->Read(static_cast<unsigned long>(file), bytes.data(), fileSize, &bytesRead, 0);
    FileSystem->CloseFile(static_cast<unsigned long>(file));
    if (!ok || bytesRead == 0) return GR_GENERIC;

    DecodedImage decoded;
    D3DXIMAGE_INFO info{};
    if (!DecodeImageFromMemory(bytes.data(), bytesRead, &decoded, &info)) {
        return GR_GENERIC;
    }

    unsigned int fmt = info.Format;
    void* handle = nullptr;
    if (CreateTexture(static_cast<int>(decoded.width), static_cast<int>(decoded.height),
                      &fmt, static_cast<unsigned int>(info.MipLevels), 0, &handle) < 0) {
        return GR_GENERIC;
    }
    auto tit = textures_.find(handle);
    if (tit == textures_.end()) return GR_GENERIC;
    FTextureObj* tex = tit->second;
    tex->rgba = std::move(decoded.rgba);
    tex->dirty = true;
    *OutHandle = handle;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::LoadSurfaceData(void* Handle, int Level, unsigned int Format, const void* Pixels) {
    auto it = textures_.find(Handle);
    if (it == textures_.end() || !Pixels) return GR_GENERIC;
    if (Level != 0) return GR_OK;
    FTextureObj* tex = it->second;
    if (!ConvertPixelsToRgba8(Format, static_cast<uint32_t>(tex->width), static_cast<uint32_t>(tex->height),
                              0, Pixels, &tex->rgba)) {
        return GR_GENERIC;
    }
    tex->dirty = true;
    return GR_OK;
}

GENRESULT DACOM_API FRPSDL::GetImageInfo(_D3DXIMAGE_INFO* OutInfo, unsigned int Size, const void* Bytes) {
    if (!OutInfo || !Bytes || Size == 0) return GR_INVALID_PARMS;
    return InspectImageFromMemory(Bytes, Size, OutInfo) ? GR_OK : GR_GENERIC;
}

GENRESULT DACOM_API FRPSDL::LoadCubemap(IFileSystem* FileSystem, const char* Path, void** OutHandle) {
    if (!FileSystem || !Path || !OutHandle) return GR_INVALID_PARMS;
    *OutHandle = nullptr;

    FFileSystemDesc desc{};
    desc.Size = 0x34;
    desc.ComponentName = "FileSystem";
    desc.Path = Path;
    desc.Access = 0x80000000u;
    desc.ShareMode = 1;
    desc.Creation = 3;
    desc.Flags = 0x08000080u;
    desc.Field30 = static_cast<unsigned long>(-1);

    intptr_t file = FileSystem->OpenByDesc(&desc);
    if (file == -1) return static_cast<GENRESULT>(-7);

    unsigned long fileSize = FileSystem->GetSize(static_cast<unsigned long>(file), nullptr);
    if (fileSize == 0 || fileSize == static_cast<unsigned long>(-1)) {
        FileSystem->CloseFile(static_cast<unsigned long>(file));
        return GR_GENERIC;
    }

    std::vector<uint8_t> bytes(fileSize);
    unsigned long bytesRead = 0;
    int ok = FileSystem->Read(static_cast<unsigned long>(file), bytes.data(), fileSize, &bytesRead, 0);
    FileSystem->CloseFile(static_cast<unsigned long>(file));
    if (!ok || bytesRead == 0) return GR_GENERIC;

    DecodedCubemap cube;
    D3DXIMAGE_INFO info{};
    if (DecodeDdsCubemap(bytes.data(), bytesRead, &cube, &info)) {
        unsigned int fmt = info.Format;
        void* handle = nullptr;
        if (CreateTexture(static_cast<int>(cube.size), static_cast<int>(cube.size),
                          &fmt, static_cast<unsigned int>(info.MipLevels), 0, &handle) < 0) {
            return GR_GENERIC;
        }
        auto tit = textures_.find(handle);
        if (tit == textures_.end()) return GR_GENERIC;
        FTextureObj* tex = tit->second;
        tex->isCubemap = true;
        for (int f = 0; f < 6; ++f) {
            tex->cubeFaces[f] = std::move(cube.faces[f]);
        }
        tex->dirty = true;
        *OutHandle = handle;
        return GR_OK;
    }

    return LoadTexture(FileSystem, Path, OutHandle);
}

// DACOM Factory registration for "DirectX8"
namespace {

class FRpsdlFactory final : public IComponentFactory {
public:
    unsigned long RefCount = 1;

    GENRESULT DACOM_API QueryInterface(const char* InterfaceName, void** OutInterface) override {
        if (!OutInterface) return GR_INVALID_PARMS;
        *OutInterface = nullptr;
        if (std::strcmp(InterfaceName, Iids::ComponentFactory) == 0 ||
            std::strcmp(InterfaceName, Iids::DAComponent) == 0) {
            *OutInterface = static_cast<IComponentFactory*>(this);
            AddRef();
            return GR_OK;
        }
        return GR_INTERFACE_UNSUPPORTED;
    }

    unsigned long DACOM_API AddRef() override { return ++RefCount; }
    unsigned long DACOM_API Release() override { return --RefCount; }

    GENRESULT DACOM_API CreateInstance(AGGDESC* Desc, void** Instance) override {
        if (!Desc || !Instance) return GR_INVALID_PARMS;
        *Instance = nullptr;
        if (Desc->interface_name && std::strcmp(Desc->interface_name, kRp8ComponentName) != 0) {
            return GR_INTERFACE_UNSUPPORTED;
        }
        struct FSystemAgg {
            unsigned long Size;
            const char* Name;
            IDAComponent* Outer;
            IDAComponent** InnerOut;
        };
        auto* agg = reinterpret_cast<FSystemAgg*>(Desc);
        auto* pipeline = new FRPSDL();
        if (agg->Outer && agg->InnerOut) {
            *agg->InnerOut = static_cast<IAggregateComponent*>(pipeline);
            pipeline->AddRef();
        }
        *Instance = static_cast<IRenderPipeline*>(pipeline);
        return GR_OK;
    }
};

FRpsdlFactory G_RpsdlFactory;
bool G_RpsdlRegistered = false;

} // namespace

} // namespace rpsdl

extern "C" void Init_rpsdl() {
    if (rpsdl::G_RpsdlRegistered) return;
    ICOManager* dacom = DACOM_Acquire();
    if (dacom) {
        dacom->RegisterComponent(&rpsdl::G_RpsdlFactory, kRp8ComponentName, 0);
        rpsdl::G_RpsdlRegistered = true;
    }
}

namespace rpsdl {
bool FRPSDL::ReadFramebufferCenterPixel(uint8_t outRgba[4]) const {
#if defined(RPSDL_HAVE_OPENGL)
    if (!glContext_ || !outRgba) return false;
    glReadPixels(vpW_ / 2, vpH_ / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, outRgba);
    return true;
#else
    (void)outRgba;
    return false;
#endif
}
} // namespace rpsdl
