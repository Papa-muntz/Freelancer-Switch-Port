#include "windows.h"
#include "fl_vfs.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

struct PeSection {
    uint32_t virtualAddress;
    uint32_t virtualSize;
    uint32_t rawOffset;
    uint32_t rawSize;
};

struct PeResourceEntry {
    uint32_t dataRva;
    uint32_t size;
    std::vector<uint8_t> data;
};

struct PeModule {
    std::vector<uint8_t> image;
    std::vector<PeSection> sections;
    uint32_t rsrcRva = 0;
    uint32_t rsrcSize = 0;
    // Key: (typeId << 32) | nameId (for integer IDs)
    std::unordered_map<uint64_t, PeResourceEntry> intResources;
};

std::mutex& PeMutex() {
    static std::mutex s_mtx;
    return s_mtx;
}
std::unordered_map<HMODULE, PeModule*>& PeModules() {
    static std::unordered_map<HMODULE, PeModule*> s_map;
    return s_map;
}

uint16_t ReadU16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t ReadU32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

bool RvaToFileOffset(const PeModule& mod, uint32_t rva, uint32_t& outOff) {
    for (const auto& sec : mod.sections) {
        uint32_t span = std::max(sec.virtualSize, sec.rawSize);
        if (rva >= sec.virtualAddress && rva < sec.virtualAddress + span) {
            uint32_t delta = rva - sec.virtualAddress;
            if (delta < sec.rawSize && sec.rawOffset + delta < mod.image.size()) {
                outOff = sec.rawOffset + delta;
                return true;
            }
        }
    }
    return false;
}

void ParseRsrcDirectory(PeModule& mod, uint32_t rsrcBaseOff, uint32_t dirOff,
                        int level, uint32_t typeId, uint32_t nameId) {
    if (dirOff + 16 > mod.image.size()) return;
    const uint8_t* dir = mod.image.data() + dirOff;
    uint16_t namedCount = ReadU16(dir + 12);
    uint16_t idCount = ReadU16(dir + 14);
    uint32_t total = static_cast<uint32_t>(namedCount) + static_cast<uint32_t>(idCount);

    for (uint32_t i = 0; i < total; ++i) {
        uint32_t entryOff = dirOff + 16 + i * 8;
        if (entryOff + 8 > mod.image.size()) break;
        const uint8_t* entry = mod.image.data() + entryOff;
        uint32_t idOrName = ReadU32(entry + 0);
        uint32_t offsetToData = ReadU32(entry + 4);

        bool isName = (idOrName & 0x80000000u) != 0;
        uint32_t id = isName ? 0 : (idOrName & 0xFFFFu);
        bool isSubdir = (offsetToData & 0x80000000u) != 0;
        uint32_t childOff = rsrcBaseOff + (offsetToData & 0x7FFFFFFFu);

        if (level == 0) {
            if (!isName && isSubdir) {
                ParseRsrcDirectory(mod, rsrcBaseOff, childOff, 1, id, 0);
            }
        } else if (level == 1) {
            if (!isName && isSubdir) {
                ParseRsrcDirectory(mod, rsrcBaseOff, childOff, 2, typeId, id);
            }
        } else if (level == 2) {
            if (!isSubdir && childOff + 16 <= mod.image.size()) {
                const uint8_t* dataEntry = mod.image.data() + childOff;
                uint32_t dataRva = ReadU32(dataEntry + 0);
                uint32_t size = ReadU32(dataEntry + 4);
                uint32_t fileOff = 0;
                if (size > 0 && RvaToFileOffset(mod, dataRva, fileOff) &&
                    fileOff + size <= mod.image.size()) {
                    uint64_t key = (static_cast<uint64_t>(typeId) << 32) | static_cast<uint64_t>(nameId);
                    if (mod.intResources.find(key) == mod.intResources.end()) {
                        PeResourceEntry res;
                        res.dataRva = dataRva;
                        res.size = size;
                        res.data.assign(mod.image.data() + fileOff, mod.image.data() + fileOff + size);
                        mod.intResources.emplace(key, std::move(res));
                    }
                }
            }
        }
    }
}

bool ParsePeModule(PeModule& mod) {
    if (mod.image.size() < 64) return false;
    if (mod.image[0] != 'M' || mod.image[1] != 'Z') return false;
    uint32_t peOff = ReadU32(mod.image.data() + 0x3C);
    if (peOff + 24 > mod.image.size()) return false;
    if (std::memcmp(mod.image.data() + peOff, "PE\0\0", 4) != 0) return false;

    const uint8_t* fileHdr = mod.image.data() + peOff + 4;
    uint16_t numSections = ReadU16(fileHdr + 2);
    uint16_t optHdrSize = ReadU16(fileHdr + 16);
    uint32_t optOff = peOff + 24;
    if (optOff + optHdrSize > mod.image.size() || optHdrSize < 96) return false;

    const uint8_t* optHdr = mod.image.data() + optOff;
    uint16_t magic = ReadU16(optHdr);
    uint32_t dataDirOff = (magic == 0x20B) ? (optOff + 112) : (optOff + 96); // PE32+ vs PE32
    if (dataDirOff + 24 > mod.image.size()) return false;

    mod.rsrcRva = ReadU32(mod.image.data() + dataDirOff + 2 * 8);
    mod.rsrcSize = ReadU32(mod.image.data() + dataDirOff + 2 * 8 + 4);
    if (mod.rsrcRva == 0 || mod.rsrcSize == 0) return false;

    uint32_t secOff = optOff + optHdrSize;
    for (uint16_t i = 0; i < numSections; ++i) {
        uint32_t s = secOff + static_cast<uint32_t>(i) * 40;
        if (s + 40 > mod.image.size()) break;
        PeSection sec{};
        sec.virtualSize = ReadU32(mod.image.data() + s + 8);
        sec.virtualAddress = ReadU32(mod.image.data() + s + 12);
        sec.rawSize = ReadU32(mod.image.data() + s + 16);
        sec.rawOffset = ReadU32(mod.image.data() + s + 20);
        mod.sections.push_back(sec);
    }

    uint32_t rsrcBaseOff = 0;
    if (!RvaToFileOffset(mod, mod.rsrcRva, rsrcBaseOff)) return false;
    ParseRsrcDirectory(mod, rsrcBaseOff, rsrcBaseOff, 0, 0, 0);
    // Free raw image after extracting resources
    std::vector<uint8_t>().swap(mod.image);
    return !mod.intResources.empty();
}

bool TryResolveDllPath(const char* name, char* outPath, size_t outSize) {
    if (!name || !*name) return false;
    if (VFS_ResolvePath(name, outPath, outSize)) return true;

    std::string base(name);
    std::string exeTry = "EXE/" + base;
    if (VFS_ResolvePath(exeTry.c_str(), outPath, outSize)) return true;

    std::string dataTry = "DATA/" + base;
    if (VFS_ResolvePath(dataTry.c_str(), outPath, outSize)) return true;

    return false;
}

} // namespace

extern "C" {

HMODULE FL_LoadPeResourceModule(const char* lpLibFileName) {
    char resolved[1024];
    if (!TryResolveDllPath(lpLibFileName, resolved, sizeof(resolved))) {
        return nullptr;
    }

    std::FILE* f = std::fopen(resolved, "rb");
    if (!f) return nullptr;
    std::fseek(f, 0, SEEK_END);
    long sz = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (sz <= 64 || sz > 64 * 1024 * 1024) {
        std::fclose(f);
        return nullptr;
    }

    auto* mod = new PeModule();
    mod->image.resize(static_cast<size_t>(sz));
    size_t readBytes = std::fread(mod->image.data(), 1, mod->image.size(), f);
    std::fclose(f);
    if (readBytes != mod->image.size() || !ParsePeModule(*mod)) {
        delete mod;
        return nullptr;
    }

    HMODULE hMod = reinterpret_cast<HMODULE>(mod);
    std::lock_guard<std::mutex> lock(PeMutex());
    PeModules()[hMod] = mod;
    return hMod;
}

bool FL_FreePeResourceModule(HMODULE hMod) {
    std::lock_guard<std::mutex> lock(PeMutex());
    auto& mods = PeModules();
    auto it = mods.find(hMod);
    if (it == mods.end()) return false;
    delete it->second;
    mods.erase(it);
    return true;
}

HRSRC FindResourceExA(HINSTANCE hModule, LPCSTR lpType, LPCSTR lpName, WORD /*wLanguage*/) {
    uintptr_t typeVal = reinterpret_cast<uintptr_t>(lpType);
    uintptr_t nameVal = reinterpret_cast<uintptr_t>(lpName);
    if (typeVal > 0xFFFFu || nameVal > 0xFFFFu) return nullptr;

    std::lock_guard<std::mutex> lock(PeMutex());
    auto& mods = PeModules();
    auto modIt = mods.find(static_cast<HMODULE>(hModule));
    if (modIt == mods.end()) return nullptr;

    uint64_t key = (static_cast<uint64_t>(typeVal) << 32) | static_cast<uint64_t>(nameVal);
    auto resIt = modIt->second->intResources.find(key);
    if (resIt == modIt->second->intResources.end()) return nullptr;
    return reinterpret_cast<HRSRC>(&resIt->second);
}

DWORD SizeofResource(HINSTANCE /*hModule*/, HRSRC hResInfo) {
    if (!hResInfo) return 0;
    const auto* entry = reinterpret_cast<const PeResourceEntry*>(hResInfo);
    return static_cast<DWORD>(entry->size);
}

HGLOBAL LoadResource(HINSTANCE /*hModule*/, HRSRC hResInfo) {
    return reinterpret_cast<HGLOBAL>(hResInfo);
}

LPVOID LockResource(HGLOBAL hResData) {
    if (!hResData) return nullptr;
    auto* entry = reinterpret_cast<PeResourceEntry*>(hResData);
    return entry->data.empty() ? nullptr : entry->data.data();
}

} // extern "C"
