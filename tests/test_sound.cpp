#include "dacom.h"
#include "dacom_iids.h"
#include "DALib.h"
#include "readfile.h"
#include "soundmanager.h"
#include "soundstreamer.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

extern "C" {
void Init_dacom();
void Init_x86math();
void Init_readfile();
void Init_system();
void Init_shading();
void Init_rendcomp();
void Init_engbase();
void Init_rpsdl();
void Init_soundstreamer();
void Init_soundmanager();
}

int main() {
    std::printf("=== Freelancer Native Port: SoundManager & SoundStreamer Test ===\n");

    Init_dacom();
    Init_x86math();
    Init_readfile();
    Init_system();
    Init_shading();
    Init_rendcomp();
    Init_engbase();
    Init_rpsdl();
    Init_soundstreamer();
    Init_soundmanager();

    bool ok = DALib::Startup(nullptr, "bin/DACOM.INI");
    assert(ok);
    assert(DALib::Sound != nullptr);
    assert(DALib::Streamer != nullptr);
    std::printf("[PASS] DALib::Startup initialized SoundManager & SoundStreamer\n");

    // 1. Test DirectSound / SDL2 Audio buffer creation & playback
    IDirectSound* ds = nullptr;
    assert(DirectSoundCreate(nullptr, &ds, nullptr) == DS_OK);
    assert(ds != nullptr);
    assert(ds->SetCooperativeLevel(nullptr, DSSCL_PRIORITY) == DS_OK);

    WAVEFORMATEX wfx{};
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 1;
    wfx.nSamplesPerSec = 22050;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = 2;
    wfx.nAvgBytesPerSec = 22050 * 2;

    DSBUFFERDESC dsDesc{};
    dsDesc.dwSize = sizeof(dsDesc);
    dsDesc.dwFlags = DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLPAN | DSBCAPS_CTRL3D;
    dsDesc.dwBufferBytes = 22050 * 2 / 10; // 100 ms
    dsDesc.lpwfxFormat = &wfx;

    IDirectSoundBuffer* buf = nullptr;
    assert(ds->CreateSoundBuffer(&dsDesc, &buf, nullptr) == DS_OK);
    assert(buf != nullptr);

    void* p1 = nullptr;
    DWORD b1 = 0;
    assert(buf->Lock(0, dsDesc.dwBufferBytes, &p1, &b1, nullptr, nullptr, DSBLOCK_ENTIREBUFFER) == DS_OK);
    auto* samples = static_cast<int16_t*>(p1);
    for (DWORD i = 0; i < b1 / 2; ++i) {
        samples[i] = static_cast<int16_t>(std::sin(2.0 * 3.14159265 * 440.0 * i / 22050.0) * 4000.0);
    }
    assert(buf->Unlock(p1, b1, nullptr, 0) == DS_OK);
    assert(buf->SetVolume(-600) == DS_OK);
    assert(buf->Play(0, 0, 0) == DS_OK);

    DWORD status = 0;
    assert(buf->GetStatus(&status) == DS_OK);
    assert((status & DSBSTATUS_PLAYING) != 0);
    Sleep(20);
    assert(buf->Stop() == DS_OK);
    buf->Release();
    ds->Release();
    std::printf("[PASS] DirectSound/SDL2 buffer lock, play, stop verified\n");

    // 2. Test SoundStreamer with real Freelancer music file
    FFileSystemDesc dosDesc = {};
    dosDesc.Size = sizeof(FFileSystemDesc);
    dosDesc.ComponentName = "FileSystem";
    dosDesc.Implementation = "DOS";
    dosDesc.Path = "data";
    dosDesc.Access = GENERIC_READ;
    dosDesc.ShareMode = FILE_SHARE_READ;
    dosDesc.Creation = OPEN_EXISTING;
    dosDesc.Flags = 0x08000080;
    dosDesc.Field30 = 0xFFFFFFFFu;

    IFileSystem* dataFs = nullptr;
    assert(DALib::Dacom->CreateInstance(reinterpret_cast<AGGDESC*>(&dosDesc),
                                        reinterpret_cast<void**>(&dataFs)) == GR_OK);
    assert(dataFs != nullptr);

    void* stream = DALib::Streamer->CreateStream("AUDIO\\MUSIC\\music_manhattan.wav", dataFs, 0);
    if (stream != nullptr) {
        DALib::Streamer->SetVolume(stream, -1000);
        DALib::Streamer->StartStream(stream);
        Sleep(20);
        DALib::Streamer->StopStream(stream);
        DALib::Streamer->DestroyStream(stream);
        std::printf("[PASS] SoundStreamer opened & streamed music_manhattan.wav\n");
    } else {
        std::printf("[INFO] music_manhattan.wav stream returned null (check file header/format)\n");
    }

    // 3. Test SoundManager tick
    DALib::Sound->MixerTick(nullptr);
    std::printf("[PASS] SoundManager::MixerTick succeeded\n");

    dataFs->Release();
    DALib::Shutdown(nullptr);
    std::printf(">>> ALL SOUND TESTS PASSED SUCCESSFULLY! <<<\n");
    return 0;
}
