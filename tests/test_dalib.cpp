#include <iostream>
#include <cassert>
#include "DALib.h"
#include "readfile.h"

extern "C" void Init_dacom();
extern "C" void Init_readfile();
extern "C" void Init_system();

int main() {
    std::cout << "=== Freelancer Native Port: DALib & SystemContainer Test ===" << std::endl;

    // 1. Register static DACOM components
    Init_dacom();
    Init_readfile();
    Init_system();

    // 2. Initialize DALib with bin/DACOM.INI
    bool ok = DALib::Startup(nullptr, "bin/DACOM.INI");
    assert(ok);
    assert(DALib::Dacom != nullptr);
    std::cout << "[PASS] DALib::Startup succeeded" << std::endl;

    // 3. Open DATA directory via DALib::OpenData (case-insensitive VFS)
    DALib::OpenData("data");
    assert(DALib::Data != nullptr);
    std::cout << "[PASS] DALib::OpenData('data') succeeded" << std::endl;

    // 4. Read a file through DALib::Data
    FFileSystemDesc fileDesc = {};
    fileDesc.Size = sizeof(FFileSystemDesc);
    fileDesc.ComponentName = "FileSystem";
    fileDesc.Path = "CaMeRaS.iNi";
    fileDesc.Access = GENERIC_READ;
    fileDesc.ShareMode = FILE_SHARE_READ;
    fileDesc.Creation = OPEN_EXISTING;
    fileDesc.Flags = 0x08000080;

    intptr_t handle = DALib::Data->OpenByDesc(&fileDesc);
    assert(handle != -1 && handle != 0);
    unsigned long sz = DALib::Data->GetSize(static_cast<unsigned long>(handle), nullptr);
    assert(sz > 0 && sz != 0xFFFFFFFFu);
    std::cout << "[PASS] Read 'CaMeRaS.iNi' through DALib::Data (" << sz << " bytes)" << std::endl;
    DALib::Data->CloseFile(static_cast<unsigned long>(handle));

    // 5. Clean shutdown
    DALib::CloseData();
    assert(DALib::Data == nullptr);
    DALib::Shutdown(nullptr);
    assert(DALib::Dacom == nullptr);
    std::cout << "[PASS] DALib::CloseData and DALib::Shutdown succeeded" << std::endl;

    std::cout << ">>> ALL DALIB TESTS PASSED SUCCESSFULLY! <<<" << std::endl;
    return 0;
}
