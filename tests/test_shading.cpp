#include <iostream>
#include <cassert>
#include <cstring>
#include <vector>
#include "DALib.h"
#include "readfile.h"
#include "render/shading.h"
#include "render/IRenderPipeline.h"

extern "C" void Init_dacom();
extern "C" void Init_readfile();
extern "C" void Init_system();
extern "C" void Init_shading();

namespace {

// Minimal headless RenderPipeline stub so Shading's TextureLibrary & MaterialBatcher
// can initialize, query device capabilities, and upload texture handles in tests.
class FHeadlessRenderPipeline final
    : public IRenderPipeline,
      public IVertexBufferManager,
      public IRPIndexBuffer,
      public IRPVertexBuffer,
      public IRPDraw,
      public IGammaControl,
      public IRPTexture,
      public IAggregateComponent {
public:
    unsigned long RefCount = 1;
    IDAComponent* Outer = nullptr;
    unsigned int NextTexId = 1;
    unsigned int NextVbId = 1;
    unsigned int NextIbId = 1;
    std::vector<std::vector<unsigned char>> ScratchBuffers;

    GENRESULT DACOM_API QueryInterface(const char* iid, void** out) override {
        if (!out) return GR_INVALID_PARMS;
        *out = nullptr;
        if (std::strcmp(iid, Iids::RenderPipeline8B) == 0 ||
            std::strcmp(iid, Iids::ComponentFactory) == 0) {
            *out = static_cast<IRenderPipeline*>(this);
        } else if (std::strcmp(iid, Iids::VertexBufferManager) == 0) {
            *out = static_cast<IVertexBufferManager*>(this);
        } else if (std::strcmp(iid, Iids::RPIndexBuffer) == 0) {
            *out = static_cast<IRPIndexBuffer*>(this);
        } else if (std::strcmp(iid, Iids::RPVertexBuffer) == 0) {
            *out = static_cast<IRPVertexBuffer*>(this);
        } else if (std::strcmp(iid, Iids::RPDraw) == 0) {
            *out = static_cast<IRPDraw*>(this);
        } else if (std::strcmp(iid, Iids::GammaControl) == 0) {
            *out = static_cast<IGammaControl*>(this);
        } else if (std::strcmp(iid, Iids::RPTexture) == 0) {
            *out = static_cast<IRPTexture*>(this);
        } else if (std::strcmp(iid, Iids::AggregateComponent) == 0) {
            *out = static_cast<IAggregateComponent*>(this);
        } else {
            return GR_INTERFACE_UNSUPPORTED;
        }
        AddRef();
        return GR_OK;
    }

    unsigned long DACOM_API AddRef() override { return ++RefCount; }
    unsigned long DACOM_API Release() override {
        if (RefCount > 0) --RefCount;
        return RefCount;
    }

    // IAggregateComponent
    GENRESULT DACOM_API Initialize() override { return GR_OK; }

    // IRenderPipeline
    GENRESULT DACOM_API Startup(const char*) override { return GR_OK; }
    GENRESULT DACOM_API ShutdownPipeline() override { return GR_OK; }
    GENRESULT DACOM_API SetPipelineState(int, int) override { return GR_OK; }
    GENRESULT DACOM_API GetPipelineState(int, int* Out) override { if (Out) *Out = 0; return GR_OK; }
    GENRESULT DACOM_API GetDeviceInfo(void* Out520) override { if (Out520) std::memset(Out520, 0, 520); return GR_OK; }
    GENRESULT DACOM_API QueryDeviceAbility(unsigned int Index, unsigned long* Out) override {
        if (!Out) return GR_INVALID_PARMS;
        // MaxTextureWidth / MaxTextureHeight / SquareOnly etc.
        if (Index == 6 || Index == 7) *Out = 2048;
        else *Out = 0;
        return GR_OK;
    }
    GENRESULT DACOM_API GetDisplayModeCount(unsigned int* Out) override { if (Out) *Out = 1; return GR_OK; }
    GENRESULT DACOM_API GetDisplayModeEnum(unsigned int, void*) override { return GR_OK; }
    GENRESULT DACOM_API SelectMode(int*, unsigned int*) override { return GR_OK; }
    GENRESULT DACOM_API CreateBuffers(HWND, int*, int*) override { return GR_OK; }
    GENRESULT DACOM_API GetModeBlob(void*, void*) override { return GR_OK; }
    GENRESULT DACOM_API DestroyGpuResources() override { return GR_OK; }
    GENRESULT DACOM_API ClearBuffers(unsigned long, const void*) override { return GR_OK; }
    GENRESULT DACOM_API SwapBuffers() override { return GR_OK; }
    GENRESULT DACOM_API LockBuffer(void*) override { return GR_OK; }
    GENRESULT DACOM_API UnlockBuffer() override { return GR_OK; }
    GENRESULT DACOM_API GetBufferInterface(void*, void*) override { return GR_OK; }
    GENRESULT DACOM_API GetDeviceStats(void*) override { return GR_OK; }
    GENRESULT DACOM_API SetViewportRect(int, int, int, int) override { return GR_OK; }
    GENRESULT DACOM_API GetViewportRect(int*, int*, int*, int*) override { return GR_OK; }
    GENRESULT DACOM_API SetDepthRange(float, float) override { return GR_OK; }
    GENRESULT DACOM_API GetDepthRange(float*, float*) override { return GR_OK; }
    GENRESULT DACOM_API SetWindow(HWND, int, int, int, int) override { return GR_OK; }
    GENRESULT DACOM_API GetWindow(HWND*, int*, int*, int*, int*) override { return GR_OK; }
    GENRESULT DACOM_API SetWorld(const float*) override { return GR_OK; }
    GENRESULT DACOM_API GetWorld(float*) override { return GR_OK; }
    GENRESULT DACOM_API SetView(const float*) override { return GR_OK; }
    GENRESULT DACOM_API GetView(float*) override { return GR_OK; }
    GENRESULT DACOM_API SetModelview(const float*) override { return GR_OK; }
    GENRESULT DACOM_API GetModelview(float*) override { return GR_OK; }
    GENRESULT DACOM_API SetProjection(const float*) override { return GR_OK; }
    GENRESULT DACOM_API GetProjection(float*) override { return GR_OK; }
    GENRESULT DACOM_API SetLookat(float, float, float, float, float, float, float, float, float) override { return GR_OK; }
    GENRESULT DACOM_API SetOrtho(float, float, float, float, float, float) override { return GR_OK; }
    GENRESULT DACOM_API SetPerspective(float, float, float, float) override { return GR_OK; }
    GENRESULT DACOM_API SetLight(void*, const D3DLIGHT8*) override { return GR_OK; }
    GENRESULT DACOM_API DestroyLight(void*) override { return GR_OK; }
    GENRESULT DACOM_API GetLight(void*, D3DLIGHT8*) override { return GR_OK; }
    GENRESULT DACOM_API SetLightEnable(void*, int) override { return GR_OK; }
    GENRESULT DACOM_API GetLightEnable(void*, int*) override { return GR_OK; }
    GENRESULT DACOM_API SetMaterial(const D3DMATERIAL8*) override { return GR_OK; }
    GENRESULT DACOM_API GetMaterial(D3DMATERIAL8*) override { return GR_OK; }
    GENRESULT DACOM_API CreateTexture(int, int, unsigned int*, unsigned int, unsigned int, void** OutHandle) override {
        if (OutHandle) *OutHandle = reinterpret_cast<void*>(static_cast<uintptr_t>(NextTexId++));
        return GR_OK;
    }
    GENRESULT DACOM_API DestroyTexture(void*) override { return GR_OK; }
    GENRESULT DACOM_API IsTexture(void*) override { return GR_OK; }
    GENRESULT DACOM_API LockTexture(void*, int, void*) override { return GR_OK; }
    GENRESULT DACOM_API UnlockTexture(void*, int) override { return GR_OK; }
    GENRESULT DACOM_API GetTextureFormat(void*, int* OutFormat) override { if (OutFormat) *OutFormat = 0; return GR_OK; }
    GENRESULT DACOM_API GetTextureDim(void*, unsigned int* W, unsigned int* H, int* L) override {
        if (W) *W = 64; if (H) *H = 64; if (L) *L = 1; return GR_OK;
    }
    GENRESULT DACOM_API GetTextureInterface(void*, void*, void*) override { return GR_OK; }
    GENRESULT DACOM_API SetTextureLevelData(void*, int, int, int, unsigned int, unsigned int*, const void*, void*, void*) override { return GR_OK; }
    GENRESULT DACOM_API BlitTexture(void*, int, void*, int) override { return GR_OK; }
    GENRESULT DACOM_API SetRenderTarget(void*, void*, void*) override { return GR_OK; }
    GENRESULT DACOM_API GetRenderTarget(void*) override { return GR_OK; }
    GENRESULT DACOM_API BeginScene() override { return GR_OK; }
    GENRESULT DACOM_API EndScene() override { return GR_OK; }
    GENRESULT DACOM_API ResetRenderStatesToDefaults() override { return GR_OK; }
    GENRESULT DACOM_API SetRenderState(D3DRENDERSTATETYPE, int) override { return GR_OK; }
    GENRESULT DACOM_API GetRenderState(D3DRENDERSTATETYPE, int* Out) override { if (Out) *Out = 0; return GR_OK; }
    GENRESULT DACOM_API SetTextureStageState(int, int, int) override { return GR_OK; }
    GENRESULT DACOM_API GetTextureStageState(int, int, int* Out) override { if (Out) *Out = 0; return GR_OK; }
    GENRESULT DACOM_API SetTextureStageTransform(int, const float*) override { return GR_OK; }
    GENRESULT DACOM_API GetTextureStageTransform(int, float*) override { return GR_OK; }
    GENRESULT DACOM_API SetTextureStageTexture(int, void*) override { return GR_OK; }
    GENRESULT DACOM_API GetTextureStageTexture(int, void** Out) override { if (Out) *Out = nullptr; return GR_OK; }
    GENRESULT DACOM_API VerifyState() override { return GR_OK; }
    GENRESULT DACOM_API DrawPrimitive(unsigned long, unsigned int, const void*, unsigned int, void*) override { return GR_OK; }
    GENRESULT DACOM_API DrawIndexedPrimitiveUp(unsigned long, unsigned int, const void*, unsigned int, const void*, unsigned int, unsigned long) override { return GR_OK; }
    GENRESULT DACOM_API DrawPrimitiveVb(unsigned long, void*, unsigned int, unsigned int, void*) override { return GR_OK; }
    GENRESULT DACOM_API DrawIndexedPrimitiveVb(unsigned long, void*, unsigned int, unsigned int, const void*, unsigned int, unsigned long) override { return GR_OK; }
    GENRESULT DACOM_API AddLight(void*) override { return GR_OK; }
    GENRESULT DACOM_API RemoveLight(void*) override { return GR_OK; }
    GENRESULT DACOM_API UpdateLight(void*) override { return GR_OK; }
    GENRESULT DACOM_API SetWorldN(int, const float*) override { return GR_OK; }

    // IVertexBufferManager
    GENRESULT DACOM_API VbMgrInit(void*, void*, void*, void*) override { return GR_OK; }
    GENRESULT DACOM_API VbMgrReleaseAll() override { return GR_OK; }
    GENRESULT DACOM_API LockVertexMemory(unsigned int, unsigned int Count, FVertexMemoryLock* Out) override {
        if (!Out) return GR_INVALID_PARMS;
        ScratchBuffers.emplace_back(Count * 64, 0);
        Out->Listing.VertexBuffer = nullptr;
        Out->Listing.Fvf = 0;
        Out->Listing.BaseVertex = 0;
        Out->Vertices = ScratchBuffers.back().data();
        return GR_OK;
    }
    GENRESULT DACOM_API UnlockVertexMemory(FVertexMemoryLock*) override { return GR_OK; }
    GENRESULT DACOM_API UnsupportedManagerOperation() override { return GR_OK; }
    GENRESULT DACOM_API CopyVertexData(void*, unsigned int, const FRpVertexSrcDesc*, unsigned int, unsigned int) override { return GR_OK; }
    GENRESULT DACOM_API DrawIndexedPrimitive(unsigned long, unsigned int, unsigned int, unsigned int, unsigned int) override { return GR_OK; }

    // IRPIndexBuffer
    GENRESULT DACOM_API CreateIb(unsigned int, unsigned int** Out, unsigned int) override {
        if (Out) *Out = reinterpret_cast<unsigned int*>(static_cast<uintptr_t>(NextIbId++));
        return GR_OK;
    }
    GENRESULT DACOM_API DestroyIb(void** H) override { if (H) *H = nullptr; return GR_OK; }
    GENRESULT DACOM_API ResizeIb(void*, unsigned int) override { return GR_OK; }
    GENRESULT DACOM_API CopyIndices(void*, unsigned int*, const unsigned short*, unsigned int) override { return GR_OK; }
    GENRESULT DACOM_API LockIb(void*, unsigned int*, void** Out, unsigned int Count) override {
        ScratchBuffers.emplace_back(Count * 2, 0);
        if (Out) *Out = ScratchBuffers.back().data();
        return GR_OK;
    }
    GENRESULT DACOM_API UnlockIb(void*) override { return GR_OK; }
    GENRESULT DACOM_API SelectIb(void*, unsigned int, unsigned int, unsigned int) override { return GR_OK; }
    GENRESULT DACOM_API GetIbCapacity(void*, unsigned int* Out) override { if (Out) *Out = 4096; return GR_OK; }
    GENRESULT DACOM_API IsIbValid(void*) override { return GR_OK; }

    // IRPVertexBuffer
    GENRESULT DACOM_API CreateVb(unsigned int, unsigned int, unsigned int** Out, unsigned int) override {
        if (Out) *Out = reinterpret_cast<unsigned int*>(static_cast<uintptr_t>(NextVbId++));
        return GR_OK;
    }
    GENRESULT DACOM_API DestroyVb(void** H) override { if (H) *H = nullptr; return GR_OK; }
    GENRESULT DACOM_API ResizeVb(void*, unsigned int, unsigned int) override { return GR_OK; }
    GENRESULT DACOM_API CopyVertices(void*, unsigned int*, const FRpVertexSrcDesc*, unsigned int, unsigned int) override { return GR_OK; }
    GENRESULT DACOM_API LockVb(void*, unsigned int*, void** Out, unsigned int Count) override {
        ScratchBuffers.emplace_back(Count * 64, 0);
        if (Out) *Out = ScratchBuffers.back().data();
        return GR_OK;
    }
    GENRESULT DACOM_API UnlockVb(void*) override { return GR_OK; }
    GENRESULT DACOM_API UnsupportedVertexBufferOperation(void*) override { return GR_GENERIC; }
    GENRESULT DACOM_API SelectVb(void*) override { return GR_OK; }
    GENRESULT DACOM_API GetVbInfo(void*, unsigned int* Fvf, unsigned int* Cnt) override { if (Fvf) *Fvf = 0; if (Cnt) *Cnt = 0; return GR_OK; }
    GENRESULT DACOM_API IsVbValid(void*) override { return GR_OK; }

    // IGammaControl
    GENRESULT DACOM_API SetGammaFunction(unsigned int, float, float, float, float) override { return GR_OK; }
    GENRESULT DACOM_API SetGammaRamp(unsigned int, const unsigned short*) override { return GR_OK; }
    GENRESULT DACOM_API GetGammaRamp(unsigned int, unsigned short*) override { return GR_OK; }
    GENRESULT DACOM_API SetGammaEnable(unsigned char) override { return GR_OK; }
    GENRESULT DACOM_API GetGammaEnable() override { return GR_OK; }

    // IRPTextureLoader
    GENRESULT DACOM_API PrintScreen(void*, const char*) override { return GR_OK; }
    GENRESULT DACOM_API LoadTexture(IFileSystem*, const char*, void** OutHandle) override {
        if (OutHandle) *OutHandle = reinterpret_cast<void*>(static_cast<uintptr_t>(NextTexId++));
        return GR_OK;
    }
    GENRESULT DACOM_API LoadSurfaceData(void*, int, unsigned int, const void*) override { return GR_OK; }
    GENRESULT DACOM_API GetImageInfo(_D3DXIMAGE_INFO* Info, unsigned int, const void*) override {
        if (Info) {
            std::memset(Info, 0, sizeof(*Info));
            Info->ImageFileFormat = D3DXIFF_DDS;
        }
        return GR_OK;
    }
    GENRESULT DACOM_API LoadCubemap(IFileSystem*, const char*, void** OutHandle) override {
        if (OutHandle) *OutHandle = reinterpret_cast<void*>(static_cast<uintptr_t>(NextTexId++));
        return GR_OK;
    }
};

class FHeadlessPipelineFactory final : public IComponentFactory {
public:
    FHeadlessRenderPipeline Pipeline;
    unsigned long RefCount = 1;

    GENRESULT DACOM_API QueryInterface(const char* iid, void** out) override {
        if (!out) return GR_INVALID_PARMS;
        *out = nullptr;
        if (std::strcmp(iid, Iids::ComponentFactory) == 0) {
            *out = static_cast<IComponentFactory*>(this);
            AddRef();
            return GR_OK;
        }
        return GR_INTERFACE_UNSUPPORTED;
    }
    unsigned long DACOM_API AddRef() override { return ++RefCount; }
    unsigned long DACOM_API Release() override { return --RefCount; }
    GENRESULT DACOM_API CreateInstance(AGGDESC* Desc, void** Instance) override {
        if (!Desc || !Instance) return GR_INVALID_PARMS;
        struct FSystemAgg { unsigned long Size; const char* Name; IDAComponent* Outer; IDAComponent** InnerOut; };
        FSystemAgg* agg = reinterpret_cast<FSystemAgg*>(Desc);
        if (agg->Outer && agg->InnerOut) {
            *agg->InnerOut = static_cast<IAggregateComponent*>(&Pipeline);
            Pipeline.AddRef();
        }
        *Instance = static_cast<IRenderPipeline*>(&Pipeline);
        Pipeline.AddRef();
        return GR_OK;
    }
};

} // namespace

int main() {
    std::cout << "=== Freelancer Native Port: Shading & Libraries Test ===" << std::endl;

    Init_dacom();
    Init_readfile();
    Init_system();
    Init_shading();

    static FHeadlessPipelineFactory s_pipelineFactory;
    DACOM_Acquire()->RegisterComponent(&s_pipelineFactory, "DirectX8", reinterpret_cast<void*>(0x80000000));

    bool ok = DALib::Startup(nullptr, "bin/DACOM.INI");
    assert(ok);
    assert(DALib::Pipeline != nullptr);
    assert(DALib::TextureLib != nullptr);
    assert(DALib::MaterialLib != nullptr);
    assert(DALib::MaterialBatcher != nullptr);
    assert(DALib::MatAnimLibrary != nullptr);
    std::cout << "[PASS] SystemContainer loaded DirectX8, TextureLib, MaterialLib, MaterialBatcher, MatAnimLibrary" << std::endl;

    // Open a real UTF model container and load its Material & Texture libraries
    FFileSystemDesc utfDesc = {};
    utfDesc.Size = sizeof(FFileSystemDesc);
    utfDesc.ComponentName = "FileSystem";
    utfDesc.Implementation = "UTF";
    utfDesc.Path = "data\\characters\\props\\prop_shades_05.3db";
    utfDesc.Access = GENERIC_READ;
    utfDesc.ShareMode = FILE_SHARE_READ;
    utfDesc.Creation = OPEN_EXISTING;
    utfDesc.Flags = 0x08000080;
    utfDesc.Field30 = 0xFFFFFFFFu;

    IFileSystem* utfFs = nullptr;
    GENRESULT res = DALib::Dacom->CreateInstance(reinterpret_cast<AGGDESC*>(&utfDesc),
                                                 reinterpret_cast<void**>(&utfFs));
    assert(res == GR_OK && utfFs != nullptr);
    std::cout << "[PASS] Opened UTF container 'prop_shades_05.3db'" << std::endl;

    // Load material library from UTF container
    res = DALib::MaterialLib->LoadFromFileSystem(utfFs, nullptr);
    assert(res == GR_OK);
    std::cout << "[PASS] MaterialLibrary::LoadFromFileSystem succeeded on prop_shades_05.3db" << std::endl;

    // Load texture library from UTF container
    int texGroupId = 0;
    res = DALib::TextureLib->LoadTextureGroup(utfFs, &texGroupId);
    assert(res == GR_OK);
    std::cout << "[PASS] TextureLibrary::LoadTextureGroup succeeded on prop_shades_05.3db (group "
              << texGroupId << ")" << std::endl;

    utfFs->Release();
    DALib::Shutdown(nullptr);
    std::cout << ">>> ALL SHADING TESTS PASSED SUCCESSFULLY! <<<" << std::endl;
    return 0;
}
