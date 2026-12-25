#include "dacom.h"
#include "dacom_iids.h"
#include "DALib.h"
#include "fl_vfs.h"
#include "readfile.h"
#include "render/IRenderPipeline.h"
#include "render/IMaterial.h"
#include "render/shading.h"
#include "render/rendcomp.h"
#include "EngBase.h"
#include "RPSDL.h"
#include "TexDecode.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef RPSDL_HAVE_SDL2
#include <SDL.h>
#endif

extern "C" {
void Init_dacom();
void Init_x86math();
void Init_readfile();
void Init_system();
void Init_shading();
void Init_rendcomp();
void Init_engbase();
void Init_rpsdl();
}

static void TestTexDecodeInMemory() {
    // 1. Minimal 2x2 uncompressed 32-bit BGRA TGA (top-down)
    uint8_t tga[18 + 16]{};
    tga[2] = 2;   // uncompressed true-color
    tga[12] = 2;  // width = 2
    tga[14] = 2;  // height = 2
    tga[16] = 32; // bpp
    tga[17] = 0x20; // top-to-bottom
    tga[18] = 10; tga[19] = 20; tga[20] = 30; tga[21] = 255;

    D3DXIMAGE_INFO info{};
    assert(rpsdl::InspectImageFromMemory(tga, sizeof(tga), &info));
    assert(info.Width == 2 && info.Height == 2);

    rpsdl::DecodedImage img;
    assert(rpsdl::DecodeImageFromMemory(tga, sizeof(tga), &img));
    assert(img.width == 2 && img.height == 2);
    assert(img.rgba[0] == 30 && img.rgba[1] == 20 && img.rgba[2] == 10 && img.rgba[3] == 255);

    // 2. Minimal 4x4 DXT1 DDS
    uint8_t dds[128 + 8]{};
    dds[0] = 'D'; dds[1] = 'D'; dds[2] = 'S'; dds[3] = ' ';
    dds[4] = 124; // header size
    dds[12] = 4;  // height
    dds[16] = 4;  // width
    dds[28] = 1;  // mips
    dds[80] = 4;  // DDPF_FOURCC
    dds[84] = 'D'; dds[85] = 'X'; dds[86] = 'T'; dds[87] = '1';
    dds[128] = 0xFF; dds[129] = 0xFF; // white block

    D3DXIMAGE_INFO ddsInfo{};
    assert(rpsdl::InspectImageFromMemory(dds, sizeof(dds), &ddsInfo));
    assert(ddsInfo.Width == 4 && ddsInfo.Height == 4 && ddsInfo.ImageFileFormat == D3DXIFF_DDS);

    rpsdl::DecodedImage ddsImg;
    assert(rpsdl::DecodeImageFromMemory(dds, sizeof(dds), &ddsImg));
    assert(ddsImg.width == 4 && ddsImg.height == 4);
    assert(ddsImg.rgba[0] == 255 && ddsImg.rgba[1] == 255 && ddsImg.rgba[2] == 255 && ddsImg.rgba[3] == 255);
    std::printf("[PASS] TexDecode TGA & DXT1 DDS\n");
}

int main(int argc, char** argv) {
    bool useWindow = false;
    int maxFrames = 1;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--window") == 0) {
            useWindow = true;
            maxFrames = 0; // wait for ESC / close unless --frames is set
        } else if (std::strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            maxFrames = std::atoi(argv[++i]);
        }
    }

    TestTexDecodeInMemory();

    Init_dacom();
    Init_x86math();
    Init_readfile();
    Init_system();
    Init_shading();
    Init_rendcomp();
    Init_engbase();
    Init_rpsdl();

    bool ok = DALib::Startup(nullptr, "bin/DACOM.INI");
    assert(ok);
    assert(DALib::Pipeline != nullptr);
    assert(DALib::MaterialLib != nullptr);
    assert(DALib::TextureLib != nullptr);
    assert(DALib::VMeshLibrary != nullptr);

    IRenderPipeline* rp = DALib::Pipeline;
    int mode[10] = {800, 600, 32, 60, 0, 0, 0, 0, 0, 0};
    int outMode[10]{};
    HWND hwnd = useWindow ? reinterpret_cast<HWND>(1) : nullptr;
    assert(rp->CreateBuffers(hwnd, mode, outMode) == GR_OK);
    assert(outMode[0] == 800 && outMode[1] == 600);

    // Load real Freelancer 3DB model (prop_shades_05.3db) through FRPSDL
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
    assert(DALib::Dacom->CreateInstance(reinterpret_cast<AGGDESC*>(&utfDesc),
                                        reinterpret_cast<void**>(&utfFs)) == GR_OK);
    assert(utfFs != nullptr);

    assert(DALib::MaterialLib->LoadFromFileSystem(utfFs, nullptr) == GR_OK);
    int texGroupId = 0;
    assert(DALib::TextureLib->LoadTextureGroup(utfFs, &texGroupId) == GR_OK);

    void* vmeshHandle = DALib::VMeshLibrary->Load(utfFs, 0);
    assert(vmeshHandle != nullptr);

    // Verify draw path & buffer creation on FRPSDL
    IRPVertexBuffer* rpVb = nullptr;
    IRPIndexBuffer* rpIb = nullptr;
    IRPDraw* rpDraw = nullptr;
    assert(rp->QueryInterface(Iids::RPVertexBuffer, reinterpret_cast<void**>(&rpVb)) == GR_OK);
    assert(rp->QueryInterface(Iids::RPIndexBuffer, reinterpret_cast<void**>(&rpIb)) == GR_OK);
    assert(rp->QueryInterface(Iids::RPDraw, reinterpret_cast<void**>(&rpDraw)) == GR_OK);

    struct TestVertex {
        float x, y, z;
        uint32_t color;
        float u, v;
    };
    const unsigned int testFvf = 0x002 | 0x040 | 0x100; // XYZ | DIFFUSE | TEX1
    TestVertex verts[3] = {
        { 0.0f,  0.5f, 0.0f, 0xFFFF0000u, 0.5f, 0.0f},
        { 0.5f, -0.5f, 0.0f, 0xFF00FF00u, 1.0f, 1.0f},
        {-0.5f, -0.5f, 0.0f, 0xFF0000FFu, 0.0f, 1.0f},
    };
    unsigned short indices[3] = {0, 1, 2};

    unsigned int* vbHandle = nullptr;
    unsigned int* ibHandle = nullptr;
    assert(rpVb->CreateVb(testFvf, 3, &vbHandle, 0) == GR_OK);
    assert(rpIb->CreateIb(3, &ibHandle, 0) == GR_OK);

    void* vbData = nullptr;
    unsigned int vbOff = 0;
    assert(rpVb->LockVb(vbHandle, &vbOff, &vbData, 3) == GR_OK);
    std::memcpy(vbData, verts, sizeof(verts));
    assert(rpVb->UnlockVb(vbHandle) == GR_OK);
    assert(rpIb->CopyIndices(ibHandle, nullptr, indices, 3) == GR_OK);

    assert(rpVb->SelectVb(vbHandle) == GR_OK);
    assert(rpIb->SelectIb(ibHandle, 0, 0, 0) == GR_OK);

    rp->SetPerspective(60.0f, 800.0f / 600.0f, 0.1f, 100.0f);
    rp->SetLookat(0.0f, 0.0f, 2.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);

    auto* rpsdlPtr = static_cast<rpsdl::FRPSDL*>(rp);
    if (useWindow) {
        assert(rpsdlPtr->HasGlContext());
    }

    uint8_t centerPixel[4]{};
    bool running = true;
    int frame = 0;
    while (running) {
#ifdef RPSDL_HAVE_SDL2
        if (useWindow) {
            SDL_Event ev;
            while (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_QUIT) running = false;
                if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_ESCAPE) running = false;
            }
        }
#endif
        float angle = static_cast<float>(frame) * 0.05f;
        float c = std::cos(angle);
        float s = std::sin(angle);
        float worldM12[12] = {
             c, 0.0f, s, 0.0f,
            0.0f, 1.0f, 0.0f, 0.0f,
            -s, 0.0f, c, 0.0f
        };
        rp->SetWorld(worldM12);

        assert(rp->ClearBuffers(3, nullptr) == GR_OK);
        assert(rp->BeginScene() == GR_OK);
        assert(rpDraw->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 3, 0, 3) == GR_OK);
        assert(rp->EndScene() == GR_OK);
        if (frame == 0 && useWindow) {
            assert(rpsdlPtr->ReadFramebufferCenterPixel(centerPixel));
            std::printf("[INFO] GL center pixel RGBA=(%u, %u, %u, %u)\n",
                        centerPixel[0], centerPixel[1], centerPixel[2], centerPixel[3]);
            // Background clear is (13, 20, 36, 255); center of triangle must differ from background
            assert(centerPixel[0] != 13 || centerPixel[1] != 20 || centerPixel[2] != 36);
        }
        assert(rp->SwapBuffers() == GR_OK);

        ++frame;
        if (maxFrames > 0 && frame >= maxFrames) {
            running = false;
        }
    }

    const auto& stats = rpsdlPtr->GetRenderStats();
    assert(stats.drawCalls == static_cast<uint32_t>(frame));
    assert(stats.primitives == static_cast<uint32_t>(frame));
    assert(stats.framesSwapped == static_cast<uint32_t>(frame));

    void* vbToDestroy = vbHandle;
    void* ibToDestroy = ibHandle;
    rpVb->DestroyVb(&vbToDestroy);
    rpIb->DestroyIb(&ibToDestroy);

    rpDraw->Release();
    rpIb->Release();
    rpVb->Release();
    DALib::VMeshLibrary->Unload(vmeshHandle);
    utfFs->Release();
    DALib::Shutdown(nullptr);

    std::printf("[PASS] test_rpsdl (prop_shades_05.3db textures/materials/vmesh + FRPSDL draw & swap)\n");
    return 0;
}
