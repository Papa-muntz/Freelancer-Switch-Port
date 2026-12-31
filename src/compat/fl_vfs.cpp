#include "fl_vfs.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <dirent.h>
#include <mutex>
#include <string>
#include <strings.h>
#include <sys/stat.h>
#include <unordered_map>
#include <vector>

namespace {

std::mutex& VfsMutex() {
    static std::mutex s_mtx;
    return s_mtx;
}
std::unordered_map<std::string, std::string>& CaseCache() {
    static std::unordered_map<std::string, std::string> s_cache;
    return s_cache;
}
std::string& VfsRoot() {
    static std::string s_root;
    return s_root;
}

std::string ToLowerAscii(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

std::string NormalizeInternal(const char* inPath) {
    if (!inPath || !*inPath) return "";

    std::string raw(inPath);
    // Strip Windows drive letter (e.g., "C:\...")
    if (raw.size() >= 2 && std::isalpha(static_cast<unsigned char>(raw[0])) && raw[1] == ':') {
        raw = raw.substr(2);
    }

    // Replace backslashes with forward slashes
    for (char& c : raw) {
        if (c == '\\') c = '/';
    }

    bool isAbsolute = (!raw.empty() && raw[0] == '/');

    std::vector<std::string> parts;
    size_t i = 0;
    while (i < raw.size()) {
        while (i < raw.size() && raw[i] == '/') ++i;
        if (i >= raw.size()) break;
        size_t j = i;
        while (j < raw.size() && raw[j] != '/') ++j;
        std::string comp = raw.substr(i, j - i);
        i = j;

        if (comp == ".") {
            continue;
        } else if (comp == "..") {
            if (!parts.empty() && parts.back() != "..") {
                parts.pop_back();
            } else if (!isAbsolute) {
                parts.push_back("..");
            }
        } else {
            parts.push_back(std::move(comp));
        }
    }

    std::string result;
    if (isAbsolute) result = "/";
    for (size_t k = 0; k < parts.size(); ++k) {
        if (k > 0) result += '/';
        result += parts[k];
    }
    if (result.empty()) {
        result = isAbsolute ? "/" : ".";
    }
    return result;
}

bool StatExists(const std::string& path) {
    struct stat st;
    return stat(path.c_str(), &st) == 0;
}

// Resolve a normalized path component-by-component using opendir/readdir
bool ResolveCaseOnDisk(const std::string& normPath, std::string& resolvedOut) {
    if (normPath.empty()) return false;
    if (StatExists(normPath)) {
        resolvedOut = normPath;
        return true;
    }

    bool isAbsolute = (normPath[0] == '/');
    std::string devicePrefix;
    size_t i = isAbsolute ? 1 : 0;
    if (!isAbsolute) {
        size_t colonSlash = normPath.find(":/");
        if (colonSlash != std::string::npos && colonSlash > 0) {
            devicePrefix = normPath.substr(0, colonSlash + 2); // e.g. "sdmc:/" or "romfs:/"
            i = colonSlash + 2;
        }
    }

    std::vector<std::string> parts;
    while (i < normPath.size()) {
        while (i < normPath.size() && normPath[i] == '/') ++i;
        if (i >= normPath.size()) break;
        size_t j = i;
        while (j < normPath.size() && normPath[j] != '/') ++j;
        parts.push_back(normPath.substr(i, j - i));
        i = j;
    }

    std::string current = !devicePrefix.empty() ? devicePrefix : (isAbsolute ? "/" : ".");
    for (size_t k = 0; k < parts.size(); ++k) {
        const std::string& target = parts[k];
        if (target == "." || target == "..") {
            if (!current.empty() && current.back() != '/' && current != ".") current += '/';
            else if (current == ".") current.clear();
            current += target;
            continue;
        }

        // Fast check: exact match in current directory
        std::string candidate = (current == "." ) ? target :
                                (!current.empty() && current.back() == '/') ? (current + target) :
                                (current + "/" + target);
        if (StatExists(candidate)) {
            current = std::move(candidate);
            continue;
        }

        // Scan directory case-insensitively
        DIR* dir = opendir(current.c_str());
        if (!dir) return false;

        std::string matchedName;
        struct dirent* entry = nullptr;
        while ((entry = readdir(dir)) != nullptr) {
            if (strcasecmp(entry->d_name, target.c_str()) == 0) {
                matchedName = entry->d_name;
                break;
            }
        }
        closedir(dir);

        if (matchedName.empty()) {
            return false;
        }

        if (current == ".") {
            current = matchedName;
        } else if (!current.empty() && current.back() == '/') {
            current += matchedName;
        } else {
            current += "/" + matchedName;
        }
    }

    if (StatExists(current)) {
        resolvedOut = std::move(current);
        return true;
    }
    return false;
}

void IndexRecursive(const std::string& dirPath) {
    DIR* dir = opendir(dirPath.c_str());
    if (!dir) return;

    struct dirent* entry = nullptr;
    while ((entry = readdir(dir)) != nullptr) {
        if (std::strcmp(entry->d_name, ".") == 0 || std::strcmp(entry->d_name, "..") == 0)
            continue;

        std::string fullPath = (dirPath == ".") ? std::string(entry->d_name) :
                               (!dirPath.empty() && dirPath.back() == '/') ? (dirPath + entry->d_name) :
                               (dirPath + "/" + entry->d_name);

        std::string lowerKey = ToLowerAscii(fullPath);
        CaseCache()[lowerKey] = fullPath;

        struct stat st;
        if (stat(fullPath.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) {
            IndexRecursive(fullPath);
        }
    }
    closedir(dir);
}

} // namespace

extern "C" {

void VFS_SetRoot(const char* rootPath) {
    std::lock_guard<std::mutex> lock(VfsMutex());
    auto& root = VfsRoot();
    root = rootPath ? NormalizeInternal(rootPath) : "";
    if (!root.empty() && root.back() == '/') {
        root.pop_back();
    }
}

const char* VFS_GetRoot() {
    thread_local char s_rootCopy[1024];
    std::lock_guard<std::mutex> lock(VfsMutex());
    const auto& root = VfsRoot();
    size_t len = root.size();
    while (len > 0 && (root[len - 1] == '/' || root[len - 1] == '\\')) {
        --len;
    }
    if (len >= sizeof(s_rootCopy)) {
        len = sizeof(s_rootCopy) - 1;
    }
    if (len > 0) {
        std::memcpy(s_rootCopy, root.data(), len);
    }
    s_rootCopy[len] = '\0';
    return s_rootCopy;
}

void VFS_IndexDirectory(const char* dirPath) {
    if (!dirPath || !*dirPath) return;
    std::string norm = NormalizeInternal(dirPath);
    std::lock_guard<std::mutex> lock(VfsMutex());
    IndexRecursive(norm);
}

void VFS_NormalizePath(const char* inPath, char* outPath, size_t outSize) {
    if (!outPath || outSize == 0) return;
    std::string norm = NormalizeInternal(inPath);
    std::strncpy(outPath, norm.c_str(), outSize - 1);
    outPath[outSize - 1] = '\0';
}

int VFS_ResolvePath(const char* inPath, char* outPath, size_t outSize) {
    if (!outPath || outSize == 0) return 0;
    outPath[0] = '\0';
    if (!inPath || !*inPath) return 0;

    std::string norm = NormalizeInternal(inPath);
    std::string lowerNorm = ToLowerAscii(norm);

    // 1. Check cache first (including negative entries stored as empty string)
    {
        std::lock_guard<std::mutex> lock(VfsMutex());
        auto& cache = CaseCache();
        auto it = cache.find(lowerNorm);
        if (it != cache.end()) {
            if (it->second.empty()) {
                std::strncpy(outPath, norm.c_str(), outSize - 1);
                outPath[outSize - 1] = '\0';
                return 0;
            }
            std::strncpy(outPath, it->second.c_str(), outSize - 1);
            outPath[outSize - 1] = '\0';
            return 1;
        }
    }

    // 2. Fast path: exact match on disk
    if (StatExists(norm)) {
        {
            std::lock_guard<std::mutex> lock(VfsMutex());
            CaseCache()[lowerNorm] = norm;
        }
        std::strncpy(outPath, norm.c_str(), outSize - 1);
        outPath[outSize - 1] = '\0';
        return 1;
    }

    // 3. Try resolving relative/normalized path on disk
    std::string resolved;
    if (ResolveCaseOnDisk(norm, resolved)) {
        {
            std::lock_guard<std::mutex> lock(VfsMutex());
            CaseCache()[lowerNorm] = resolved;
        }
        std::strncpy(outPath, resolved.c_str(), outSize - 1);
        outPath[outSize - 1] = '\0';
        return 1;
    }

    const bool hasDevicePrefix = (norm.find(":/") != std::string::npos);

    // 4. If VFS root is configured (e.g. "sdmc:/switch/freelancer"), try under root
    std::string rootCopy;
    {
        std::lock_guard<std::mutex> lock(VfsMutex());
        rootCopy = VfsRoot();
    }
    if (!rootCopy.empty() && norm[0] != '/' && !hasDevicePrefix) {
        std::string rooted = rootCopy + "/" + norm;
        if (ResolveCaseOnDisk(rooted, resolved)) {
            {
                std::lock_guard<std::mutex> lock(VfsMutex());
                CaseCache()[lowerNorm] = resolved;
            }
            std::strncpy(outPath, resolved.c_str(), outSize - 1);
            outPath[outSize - 1] = '\0';
            return 1;
        }
    }

    // 4b. On Switch/portable layouts where DATA sits directly inside app root instead of ../DATA,
    // strip leading "../" components and resolve against rootCopy (or cwd).
    if (norm.rfind("../", 0) == 0) {
        std::string cleanNorm = norm;
        while (cleanNorm.rfind("../", 0) == 0) {
            cleanNorm = cleanNorm.substr(3);
        }
        std::string candidate = !rootCopy.empty() ? (rootCopy + "/" + cleanNorm) : cleanNorm;
        if (ResolveCaseOnDisk(candidate, resolved)) {
            {
                std::lock_guard<std::mutex> lock(VfsMutex());
                CaseCache()[lowerNorm] = resolved;
            }
            std::strncpy(outPath, resolved.c_str(), outSize - 1);
            outPath[outSize - 1] = '\0';
            return 1;
        }
    }

    // 4c. Look in <root>/EXE/ for retail config files (DACOM.INI, freelancer.ini,
    // flconfigdatabase.txt, NewPlayer.fl, MPNewCharacter.fl) supplied by the user.
    if (!rootCopy.empty() && norm[0] != '/' && !hasDevicePrefix) {
        std::string cleanNorm = norm;
        while (cleanNorm.rfind("../", 0) == 0) {
            cleanNorm = cleanNorm.substr(3);
        }
        std::string lowerClean = ToLowerAscii(cleanNorm);
        if (lowerClean.rfind("exe/", 0) != 0) {
            std::string exeCandidate = rootCopy + "/EXE/" + cleanNorm;
            if (ResolveCaseOnDisk(exeCandidate, resolved)) {
                {
                    std::lock_guard<std::mutex> lock(VfsMutex());
                    CaseCache()[lowerNorm] = resolved;
                }
                std::strncpy(outPath, resolved.c_str(), outSize - 1);
                outPath[outSize - 1] = '\0';
                return 1;
            }
        }
    }

#ifdef __SWITCH__
    // 5. Fallback to romfs:/ for Switch-port-owned assets (sw_test.ini, TestFlight.fl, switch_splash.tga).
    // Retail configs are loaded from sdmc:/switch/freelancer/ or sdmc:/switch/freelancer/EXE/.
    if (norm.rfind("romfs:/", 0) != 0 && norm[0] != '/' && !hasDevicePrefix) {
        std::string cleanNorm = norm;
        while (cleanNorm.rfind("../", 0) == 0) {
            cleanNorm = cleanNorm.substr(3);
        }
        std::string romfsPath = "romfs:/" + cleanNorm;
        if (ResolveCaseOnDisk(romfsPath, resolved)) {
            {
                std::lock_guard<std::mutex> lock(VfsMutex());
                CaseCache()[lowerNorm] = resolved;
            }
            std::strncpy(outPath, resolved.c_str(), outSize - 1);
            outPath[outSize - 1] = '\0';
            return 1;
        }
    }
#endif

    // Not found; cache negative lookup and output normalized path
    {
        std::lock_guard<std::mutex> lock(VfsMutex());
        CaseCache()[lowerNorm] = "";
    }
    std::strncpy(outPath, norm.c_str(), outSize - 1);
    outPath[outSize - 1] = '\0';
    return 0;
}

} // extern "C"
