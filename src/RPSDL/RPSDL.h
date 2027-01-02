#pragma once

#include "render/IRenderPipeline.h"
#include "TexDecode.h"

#include <cstdint>
#include <unordered_map>
#include <vector>

struct SDL_Window;

namespace rpsdl {

struct FVertexBufferObj {
    unsigned int fvf = 0;
    unsigned int capacity = 0;
    unsigned int stride = 0;
    std::vector<uint8_t> data;
    uint32_t glVbo = 0;
    bool dirty = false;
    bool valid = true;
};

struct FIndexBufferObj {
    unsigned int capacity = 0;
    std::vector<uint16_t> data;
    uint32_t glIbo = 0;
    bool dirty = false;
    bool valid = true;
};

struct FTextureObj {
    int width = 0;
    int height = 0;
    unsigned int format = 0;
    int mipCount = 1;
    std::vector<uint8_t> rgba;
    std::vector<uint8_t> lockBuf;
    uint32_t lockBpp = 4;
    bool lockActive = false;
    uint32_t glTex = 0;
    int cachedWrapS = -1;
    int cachedWrapT = -1;
    bool filterSet = false;
    bool isCubemap = false;
    std::vector<uint8_t> cubeFaces[6];
    bool dirty = false;
    bool valid = true;
};

struct FRenderStats {
    uint32_t drawCalls = 0;
    uint32_t primitives = 0;
    uint32_t vertices = 0;
    uint32_t framesSwapped = 0;
};

class FRPSDL : public IRenderPipeline,
               public IVertexBufferManager,
               public IRPDraw,
               public IRPIndexBuffer,
               public IRPVertexBuffer,
               public IGammaControl,
               public IRPTexture,
               public IAggregateComponent {
public:
    FRPSDL();
    ~FRPSDL();

    // IDAComponent
    GENRESULT DACOM_API QueryInterface(const char* InterfaceName, void** OutInterface) override;
    unsigned long DACOM_API AddRef() override;
    unsigned long DACOM_API Release() override;

    // IAggregateComponent
    GENRESULT DACOM_API Initialize() override;

    // IRenderPipeline
    GENRESULT DACOM_API Startup(const char* SectionName) override;
    GENRESULT DACOM_API ShutdownPipeline() override;
    GENRESULT DACOM_API SetPipelineState(int Id, int Value) override;
    GENRESULT DACOM_API GetPipelineState(int Id, int* Out) override;
    GENRESULT DACOM_API GetDeviceInfo(void* Out520) override;
    GENRESULT DACOM_API QueryDeviceAbility(unsigned int Index, unsigned long* Out) override;
    GENRESULT DACOM_API GetDisplayModeCount(unsigned int* Out) override;
    GENRESULT DACOM_API GetDisplayModeEnum(unsigned int Index, void* Out) override;
    GENRESULT DACOM_API SelectMode(int* Mode, unsigned int* OutIndex) override;
    GENRESULT DACOM_API CreateBuffers(HWND Hwnd, int* Mode, int* OutMode) override;
    GENRESULT DACOM_API GetModeBlob(void* OutAdapter, void* OutMode10Dwords) override;
    GENRESULT DACOM_API DestroyGpuResources() override;
    GENRESULT DACOM_API ClearBuffers(unsigned long Flags, const void* Rects) override;
    GENRESULT DACOM_API SwapBuffers() override;
    GENRESULT DACOM_API LockBuffer(void* Out) override;
    GENRESULT DACOM_API UnlockBuffer() override;
    GENRESULT DACOM_API GetBufferInterface(void* Out, void* Unused) override;
    GENRESULT DACOM_API GetDeviceStats(void* Out) override;
    GENRESULT DACOM_API SetViewportRect(int X, int Y, int W, int H) override;
    GENRESULT DACOM_API GetViewportRect(int* OutX, int* OutY, int* OutW, int* OutH) override;
    GENRESULT DACOM_API SetDepthRange(float MinZ, float MaxZ) override;
    GENRESULT DACOM_API GetDepthRange(float* OutMinZ, float* OutMaxZ) override;
    GENRESULT DACOM_API SetWindow(HWND Hwnd, int X, int Y, int W, int H) override;
    GENRESULT DACOM_API GetWindow(HWND* OutHwnd, int* OutLeft, int* OutRight, int* OutW, int* OutH) override;
    GENRESULT DACOM_API SetWorld(const float* M12) override;
    GENRESULT DACOM_API GetWorld(float* Out12) override;
    GENRESULT DACOM_API SetView(const float* M12) override;
    GENRESULT DACOM_API GetView(float* Out12) override;
    GENRESULT DACOM_API SetModelview(const float* M12) override;
    GENRESULT DACOM_API GetModelview(float* Out12) override;
    GENRESULT DACOM_API SetProjection(const float* M16) override;
    GENRESULT DACOM_API GetProjection(float* Out16) override;
    GENRESULT DACOM_API SetLookat(float EyeX, float EyeY, float EyeZ, float AtX, float AtY, float AtZ,
                                  float UpX, float UpY, float UpZ) override;
    GENRESULT DACOM_API SetOrtho(float Left, float Right, float Bottom, float Top, float NearPlane,
                                 float FarPlane) override;
    GENRESULT DACOM_API SetPerspective(float FovDeg, float Aspect, float NearPlane, float FarPlane) override;
    GENRESULT DACOM_API SetLight(void* Handle, const D3DLIGHT8* Light) override;
    GENRESULT DACOM_API DestroyLight(void* Handle) override;
    GENRESULT DACOM_API GetLight(void* Handle, D3DLIGHT8* OutLight) override;
    GENRESULT DACOM_API SetLightEnable(void* Handle, int Enable) override;
    GENRESULT DACOM_API GetLightEnable(void* Handle, int* OutEnable) override;
    GENRESULT DACOM_API SetMaterial(const D3DMATERIAL8* Material) override;
    GENRESULT DACOM_API GetMaterial(D3DMATERIAL8* Material) override;
    GENRESULT DACOM_API CreateTexture(int Width, int Height, unsigned int* Format, unsigned int Levels,
                                      unsigned int Flags, void** OutHandle) override;
    GENRESULT DACOM_API DestroyTexture(void* Handle) override;
    GENRESULT DACOM_API IsTexture(void* Handle) override;
    GENRESULT DACOM_API LockTexture(void* Handle, int Level, void* Out) override;
    GENRESULT DACOM_API UnlockTexture(void* Handle, int Level) override;
    GENRESULT DACOM_API GetTextureFormat(void* Handle, int* OutFormat) override;
    GENRESULT DACOM_API GetTextureDim(void* Handle, unsigned int* OutW, unsigned int* OutH,
                                      int* OutLevels) override;
    GENRESULT DACOM_API GetTextureInterface(void* Handle, void* UnusedA, void* UnusedB) override;
    GENRESULT DACOM_API SetTextureLevelData(void* Handle, int Level, int SrcW, int SrcH,
                                            unsigned int Pitch, unsigned int* SrcFormat,
                                            const void* Pixels, void* A, void* B) override;
    GENRESULT DACOM_API BlitTexture(void* DstHandle, int DstLevel, void* SrcHandle, int SrcLevel) override;
    GENRESULT DACOM_API SetRenderTarget(void* Handle, void* UnusedA, void* UnusedB) override;
    GENRESULT DACOM_API GetRenderTarget(void* Handle) override;
    GENRESULT DACOM_API BeginScene() override;
    GENRESULT DACOM_API EndScene() override;
    GENRESULT DACOM_API ResetRenderStatesToDefaults() override;
    GENRESULT DACOM_API SetRenderState(D3DRENDERSTATETYPE State, int Value) override;
    GENRESULT DACOM_API GetRenderState(D3DRENDERSTATETYPE State, int* Out) override;
    GENRESULT DACOM_API SetTextureStageState(int Stage, int Type, int Value) override;
    GENRESULT DACOM_API GetTextureStageState(int Stage, int Type, int* Out) override;
    GENRESULT DACOM_API SetTextureStageTransform(int Stage, const float* Matrix16) override;
    GENRESULT DACOM_API GetTextureStageTransform(int Stage, float* OutMatrix16) override;
    GENRESULT DACOM_API SetTextureStageTexture(int Stage, void* Handle) override;
    GENRESULT DACOM_API GetTextureStageTexture(int Stage, void** OutHandle) override;
    GENRESULT DACOM_API VerifyState() override;
    GENRESULT DACOM_API DrawPrimitive(unsigned long Prim, unsigned int Fvf, const void* Verts,
                                      unsigned int Count, void* Unused) override;
    GENRESULT DACOM_API DrawIndexedPrimitiveUp(unsigned long Prim, unsigned int Fvf, const void* Verts,
                                               unsigned int VertCount, const void* Indices,
                                               unsigned int IndexCount, unsigned long Unused) override;
    GENRESULT DACOM_API DrawPrimitiveVb(unsigned long Prim, void* Vb, unsigned int StartVertex,
                                        unsigned int Count, void* Unused) override;
    GENRESULT DACOM_API DrawIndexedPrimitiveVb(unsigned long Prim, void* Vb, unsigned int BaseVertex,
                                               unsigned int NumVerts, const void* Indices,
                                               unsigned int IndexCount, unsigned long Unused) override;
    GENRESULT DACOM_API AddLight(void* Handle) override;
    GENRESULT DACOM_API RemoveLight(void* Handle) override;
    GENRESULT DACOM_API UpdateLight(void* Handle) override;
    GENRESULT DACOM_API SetWorldN(int Index, const float* M12) override;

    // IVertexBufferManager
    GENRESULT DACOM_API VbMgrInit(void* A, void* B, void* C, void* D) override;
    GENRESULT DACOM_API VbMgrReleaseAll() override;
    GENRESULT DACOM_API LockVertexMemory(unsigned int Fvf, unsigned int Count, FVertexMemoryLock* Out) override;
    GENRESULT DACOM_API UnlockVertexMemory(FVertexMemoryLock* Out) override;
    GENRESULT DACOM_API UnsupportedManagerOperation() override;
    GENRESULT DACOM_API CopyVertexData(void* Dest, unsigned int Fvf, const FRpVertexSrcDesc* Source,
                                       unsigned int StartVertex, unsigned int Count) override;

    // IRPDraw
    GENRESULT DACOM_API DrawIndexedPrimitive(unsigned long Prim, unsigned int MinIndex,
                                             unsigned int NumVertices, unsigned int StartIndex,
                                             unsigned int Count) override;

    // IRPIndexBuffer
    GENRESULT DACOM_API CreateIb(unsigned int Count, unsigned int** Out, unsigned int Flags) override;
    GENRESULT DACOM_API DestroyIb(void** Handle) override;
    GENRESULT DACOM_API ResizeIb(void* Handle, unsigned int Count) override;
    GENRESULT DACOM_API CopyIndices(void* Handle, unsigned int* OutOffset, const unsigned short* SrcData,
                                    unsigned int Count) override;
    GENRESULT DACOM_API LockIb(void* Handle, unsigned int* Offset, void** Out, unsigned int Count) override;
    GENRESULT DACOM_API UnlockIb(void* Handle) override;
    GENRESULT DACOM_API SelectIb(void* Handle, unsigned int BaseVertexIndex, unsigned int Unused3,
                                 unsigned int Unused4) override;
    GENRESULT DACOM_API GetIbCapacity(void* Handle, unsigned int* OutCapacity) override;
    GENRESULT DACOM_API IsIbValid(void* Handle) override;

    // IRPVertexBuffer
    GENRESULT DACOM_API CreateVb(unsigned int Fvf, unsigned int Count, unsigned int** Out,
                                 unsigned int Flags) override;
    GENRESULT DACOM_API DestroyVb(void** Handle) override;
    GENRESULT DACOM_API ResizeVb(void* Handle, unsigned int Fvf, unsigned int Count) override;
    GENRESULT DACOM_API CopyVertices(void* Handle, unsigned int* OutOffset, const FRpVertexSrcDesc* SrcData,
                                     unsigned int StartVertex, unsigned int Count) override;
    GENRESULT DACOM_API LockVb(void* Handle, unsigned int* Offset, void** Out, unsigned int Count) override;
    GENRESULT DACOM_API UnlockVb(void* Handle) override;
    GENRESULT DACOM_API UnsupportedVertexBufferOperation(void* Handle) override;
    GENRESULT DACOM_API SelectVb(void* Handle) override;
    GENRESULT DACOM_API GetVbInfo(void* Handle, unsigned int* OutFvf, unsigned int* OutCount) override;
    GENRESULT DACOM_API IsVbValid(void* Handle) override;

    // IGammaControl
    GENRESULT DACOM_API SetGammaFunction(unsigned int Channel, float Gamma, float Offset, float Contrast,
                                         float Bias) override;
    GENRESULT DACOM_API SetGammaRamp(unsigned int Flags, const unsigned short* Ramp) override;
    GENRESULT DACOM_API GetGammaRamp(unsigned int Flags, unsigned short* OutRamp) override;
    GENRESULT DACOM_API SetGammaEnable(unsigned char Enable) override;
    GENRESULT DACOM_API GetGammaEnable() override;

    // IRPTexture
    GENRESULT DACOM_API PrintScreen(void* FileSystem, const char* Path) override;
    GENRESULT DACOM_API LoadTexture(IFileSystem* FileSystem, const char* Path, void** OutHandle) override;
    GENRESULT DACOM_API LoadSurfaceData(void* Handle, int Level, unsigned int Format, const void* Pixels) override;
    GENRESULT DACOM_API GetImageInfo(_D3DXIMAGE_INFO* OutInfo, unsigned int Size, const void* Bytes) override;
    GENRESULT DACOM_API LoadCubemap(IFileSystem* FileSystem, const char* Path, void** OutHandle) override;

    // Diagnostics / Testing
    const FRenderStats& GetRenderStats() const { return stats_; }
    bool HasGlContext() const { return glContext_ != nullptr; }
    SDL_Window* GetSdlWindow() const { return window_; }
    bool ReadFramebufferCenterPixel(uint8_t outRgba[4]) const;

private:
    bool InitGlResources();
    void ShutdownGlResources();
    FIndexBufferObj* ResolveIb(void* Handle);
    FVertexBufferObj* ResolveVb(void* Handle);
    void ApplyGlRenderStates();
    void DrawGl(D3DPRIMITIVETYPE type,
                unsigned int fvf,
                const uint8_t* vbPtr,
                uint32_t vbGlHandle,
                unsigned int vbCount,
                unsigned int startVertex,
                const uint16_t* ibPtr,
                uint32_t ibGlHandle,
                unsigned int indexCount,
                unsigned int startIndex);

    unsigned long refCount_ = 1;
    bool initialized_ = false;
    bool inScene_ = false;

    // SDL2 / OpenGL state
    SDL_Window* window_ = nullptr;
    bool ownsWindow_ = false;
    void* glContext_ = nullptr;
    uint32_t shaderProg_ = 0;
    uint32_t dynamicVbo_ = 0;
    uint32_t dynamicIbo_ = 0;
    size_t dynamicVboCapacity_ = 0;
    size_t dynamicIboCapacity_ = 0;
    uint32_t vao_ = 0;
    uint32_t whiteTex_ = 0;
    uint32_t whiteCubeTex_ = 0;
    int uMvpLoc_ = -1;
    int uTexLoc_ = -1;
    int uCube0Loc_ = -1;
    int uStage0IsCubeLoc_ = -1;
    int uTex1Loc_ = -1;
    int uCube1Loc_ = -1;
    int uStage1ModeLoc_ = -1;
    int uColorOp1Loc_ = -1;
    int uColorArg1_1Loc_ = -1;
    int uColorArg2_1Loc_ = -1;
    int uAlphaOp1Loc_ = -1;
    int uAlphaArg1_1Loc_ = -1;
    int uAlphaArg2_1Loc_ = -1;
    int uDiffuseLoc_ = -1;
    int uAlphaTestLoc_ = -1;
    int uAlphaRefLoc_ = -1;
    int uAlphaFuncLoc_ = -1;
    int uColorOpLoc_ = -1;
    int uColorArg1Loc_ = -1;
    int uColorArg2Loc_ = -1;
    int uAlphaOpLoc_ = -1;
    int uAlphaArg1Loc_ = -1;
    int uAlphaArg2Loc_ = -1;
    int uTextureFactorLoc_ = -1;
    int uFogEnableLoc_ = -1;
    int uFogColorLoc_ = -1;
    int uFogStartLoc_ = -1;
    int uFogEndLoc_ = -1;
    int uTexTransformLoc_ = -1;
    int uMvLoc_ = -1;
    int uLightingEnableLoc_ = -1;
    int uUseVertexDiffuseLoc_ = -1;
    int uMatDiffuseLoc_ = -1;
    int uMatAmbientLoc_ = -1;
    int uMatEmissiveLoc_ = -1;
    int uGlobalAmbientLoc_ = -1;
    int uLightPosTypeLoc_ = -1;
    int uLightDirRangeLoc_ = -1;
    int uLightDiffuseLoc_ = -1;
    int uLightAmbientLoc_ = -1;
    int uLightAttenLoc_ = -1;
    bool hasS3tc_ = false;
    bool renderStateDirty_ = true;

    // Viewport & Window
    HWND hwnd_ = nullptr;
    int winX_ = 0;
    int winY_ = 0;
    int winW_ = 800;
    int winH_ = 600;
    int vpX_ = 0;
    int vpY_ = 0;
    int vpW_ = 800;
    int vpH_ = 600;
    float minZ_ = 0.0f;
    float maxZ_ = 1.0f;

    // Matrices (4x4 row-major)
    static constexpr int kMaxWorldPalette = 64;
    float world_[16]{};
    float view_[16]{};
    float proj_[16]{};
    float texTransform_[8][16]{};
    float worldPalette_[kMaxWorldPalette][16]{};
    std::vector<uint8_t> skinnedScratch_;

    // States
    std::unordered_map<int, int> pipelineStates_;
    std::unordered_map<unsigned int, unsigned int> renderStates_;
    std::unordered_map<unsigned int, unsigned int> texStageStates_[8];
    void* stageTextures_[8]{};
    void* renderTarget_ = nullptr;

    // Lights & Material
    D3DMATERIAL8 material_{};
    std::unordered_map<void*, D3DLIGHT8> lights_;
    std::unordered_map<void*, int> lightEnabled_;

    // Gamma
    unsigned char gammaEnable_ = 0;
    uint16_t gammaRamp_[3 * 256]{};

    // Buffers & Textures
    std::unordered_map<void*, FVertexBufferObj*> vertexBuffers_;
    std::unordered_map<void*, FIndexBufferObj*> indexBuffers_;
    std::unordered_map<void*, FTextureObj*> textures_;
    uint32_t nextTexId_ = 1;
    std::vector<FVertexBufferObj*> transientLocks_;
    size_t transientLockCursor_ = 0;
    FIndexBufferObj scratchIb_;
    FVertexBufferObj scratchVb_;
    void* selectedVb_ = nullptr;
    void* lastLockedVb_ = nullptr;
    void* selectedIb_ = nullptr;
    unsigned int selectedIbBaseVertex_ = 0;
    float clearColor_[4]{0.0f, 0.0f, 0.0f, 1.0f};

    FRenderStats stats_{};
};

} // namespace rpsdl

extern "C" void Init_rpsdl();
