#include <iostream>
#include <cassert>
#include <cstring>
#include <string>
#include <vector>
#include "dacom.h"
#include "readfile.h"
#include "fl_vfs.h"

extern "C" void Init_dacom();
extern "C" void Init_readfile();

int main() {
    std::cout << "=== Freelancer Native Port: ReadFile & VFS Test ===" << std::endl;

    // 1. Initialize DACOM and ReadFile
    Init_dacom();
    ICOManager* dacom = DACOM_Acquire();
    assert(dacom != nullptr);
    Init_readfile();
    std::cout << "[PASS] DACOM and ReadFile components registered" << std::endl;

    // 2. Test Case-Insensitive VFS directly
    {
        char resolved[512] = {};
        int found = VFS_ResolvePath("data\\CaMeRaS.iNi", resolved, sizeof(resolved));
        assert(found == 1);
        std::cout << "[PASS] VFS resolved 'data\\\\CaMeRaS.iNi' -> '" << resolved << "'" << std::endl;

        found = VFS_ResolvePath("data\\characters\\props\\PROP_SHADES_05.3db", resolved, sizeof(resolved));
        assert(found == 1);
        std::cout << "[PASS] VFS resolved 'data\\\\characters\\\\props\\\\PROP_SHADES_05.3db' -> '" << resolved << "'" << std::endl;
    }

    // 3. Test DOS FileSystem on DATA directory (case-insensitive)
    {
        FFileSystemDesc desc = {};
        desc.Size = sizeof(FFileSystemDesc);
        desc.ComponentName = "FileSystem";
        desc.Implementation = "DOS";
        desc.Path = "data";
        desc.Access = GENERIC_READ;
        desc.ShareMode = FILE_SHARE_READ;
        desc.Creation = OPEN_EXISTING;
        desc.Flags = 0x08000080;
        desc.Field30 = 0xFFFFFFFFu;

        IFileSystem* dosFs = nullptr;
        GENRESULT res = dacom->CreateInstance(reinterpret_cast<AGGDESC*>(&desc), reinterpret_cast<void**>(&dosFs));
        assert(res == GR_OK && dosFs != nullptr);
        std::cout << "[PASS] DOS IFileSystem opened for 'data'" << std::endl;

        FFileSystemDesc fileDesc = {};
        fileDesc.Size = sizeof(FFileSystemDesc);
        fileDesc.ComponentName = "FileSystem";
        fileDesc.Path = "CaMeRaS.iNi";
        fileDesc.Access = GENERIC_READ;
        fileDesc.ShareMode = FILE_SHARE_READ;
        fileDesc.Creation = OPEN_EXISTING;
        fileDesc.Flags = 0x08000080;

        intptr_t handle = dosFs->OpenByDesc(&fileDesc);
        assert(handle != -1 && handle != 0);

        unsigned long fileSize = dosFs->GetSize(static_cast<unsigned long>(handle), nullptr);
        assert(fileSize > 0 && fileSize != 0xFFFFFFFFu);

        intptr_t mapping = dosFs->CreateMapping(static_cast<unsigned long>(handle), 0, PAGE_READONLY, 0, 0, 0);
        assert(mapping != 0 && mapping != -1);

        const char* view = reinterpret_cast<const char*>(
            dosFs->MapFileView(static_cast<unsigned long>(mapping), FILE_MAP_READ, 0, 0, fileSize));
        assert(view != nullptr);
        std::string content(view, fileSize);
        assert(content.find("[") != std::string::npos);
        std::cout << "[PASS] Read 'CaMeRaS.iNi' via DOS FileSystem (" << fileSize << " bytes)" << std::endl;

        dosFs->UnmapFileView(reinterpret_cast<unsigned long>(view));
        dosFs->CloseFile(static_cast<unsigned long>(handle));
        dosFs->Release();
    }

    // 4. Test UTF Container Parser on real .3db model
    {
        FFileSystemDesc desc = {};
        desc.Size = sizeof(FFileSystemDesc);
        desc.ComponentName = "FileSystem";
        desc.Implementation = "UTF";
        desc.Path = "data\\characters\\props\\prop_shades_05.3db";
        desc.Access = GENERIC_READ;
        desc.ShareMode = FILE_SHARE_READ;
        desc.Creation = OPEN_EXISTING;
        desc.Flags = 0x08000080;
        desc.Field30 = 0xFFFFFFFFu;

        IFileSystem* utfFs = nullptr;
        GENRESULT res = dacom->CreateInstance(reinterpret_cast<AGGDESC*>(&desc), reinterpret_cast<void**>(&utfFs));
        assert(res == GR_OK && utfFs != nullptr);
        std::cout << "[PASS] UTF IFileSystem opened for 'prop_shades_05.3db'" << std::endl;

        WIN32_FIND_DATAA findData = {};
        intptr_t findHandle = utfFs->FindFirst("*", &findData);
        assert(findHandle != -1 && findHandle != 0);

        int nodeCount = 0;
        do {
            std::cout << "  UTF root node: " << findData.cFileName
                      << ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? " [DIR]" : " [FILE]")
                      << std::endl;
            ++nodeCount;
        } while (utfFs->FindNext(static_cast<unsigned long>(findHandle), &findData) != 0);
        utfFs->FindClose(static_cast<unsigned long>(findHandle));

        assert(nodeCount > 0);
        std::cout << "[PASS] Enumerated " << nodeCount << " root nodes in prop_shades_05.3db" << std::endl;
        utfFs->Release();
    }

    // 5. Test SearchPath component
    {
        AGGDESC spDesc = {sizeof(AGGDESC), "SearchPath"};
        ISearchPath* searchPath = nullptr;
        GENRESULT res = dacom->CreateInstance(&spDesc, reinterpret_cast<void**>(&searchPath));
        assert(res == GR_OK && searchPath != nullptr);

        assert(searchPath->SetPath("DATA;DATA/SOLAR;DATA/SOLAR/ASTEROIDS") == 0);

        FFileSystemDesc fileDesc = {};
        fileDesc.Size = sizeof(FFileSystemDesc);
        fileDesc.ComponentName = "FileSystem";
        fileDesc.Implementation = "DOS";
        fileDesc.Path = "rh05_daumann_feld.ini";
        fileDesc.Access = GENERIC_READ;
        fileDesc.ShareMode = FILE_SHARE_READ;
        fileDesc.Creation = OPEN_EXISTING;
        fileDesc.Flags = 0x08000080;
        fileDesc.Field30 = 0xFFFFFFFFu;

        IFileSystem* foundFs = nullptr;
        res = searchPath->CreateInstance(reinterpret_cast<AGGDESC*>(&fileDesc), reinterpret_cast<void**>(&foundFs));
        assert(res == GR_OK && foundFs != nullptr);

        unsigned long sz = foundFs->GetSize(0, nullptr);
        assert(sz > 0 && sz != 0xFFFFFFFFu);
        std::cout << "[PASS] SearchPath resolved 'rh05_daumann_feld.ini' (" << sz << " bytes)" << std::endl;

        foundFs->Release();
        searchPath->Release();
    }

    std::cout << ">>> ALL READFILE & VFS TESTS PASSED SUCCESSFULLY! <<<" << std::endl;
    return 0;
}
