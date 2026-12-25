#include "windows.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <unordered_set>

namespace {

enum class SyncKind { Event, Thread };

struct SyncObject {
    SyncKind kind;
    std::mutex mtx;
    std::condition_variable cv;
    bool manualReset = false;
    bool signaled = false;
    std::thread thread;
};

std::mutex& SyncSetMutex() {
    static std::mutex s_mtx;
    return s_mtx;
}

std::unordered_set<SyncObject*>& SyncObjects() {
    static std::unordered_set<SyncObject*> s_set;
    return s_set;
}

} // namespace

extern "C" {

// AGENT-NOTE: Sync handles are blindly static_cast in SetEvent/WaitForSingleObject, CloseHandle joins running threads, and WaitForMultipleObjects polls every 2ms.
// TODO(T-018): Validate sync handles against SyncObjects(), use CV/timeout for thread waits, detach on CloseHandle, and remove 2ms polling (see docs/ROADMAP.md).
bool FlCompatTryCloseSyncHandle(HANDLE h) {
    auto* obj = static_cast<SyncObject*>(h);
    {
        std::lock_guard<std::mutex> lock(SyncSetMutex());
        auto& objs = SyncObjects();
        auto it = objs.find(obj);
        if (it == objs.end()) return false;
        objs.erase(it);
    }
    if (obj->kind == SyncKind::Thread && obj->thread.joinable()) {
        if (obj->thread.get_id() == std::this_thread::get_id()) {
            obj->thread.detach();
        } else {
            obj->thread.join();
        }
    }
    delete obj;
    return true;
}

HANDLE CreateEventA(void*, BOOL bManualReset, BOOL bInitialState, LPCSTR) {
    auto* obj = new SyncObject();
    obj->kind = SyncKind::Event;
    obj->manualReset = (bManualReset != FALSE);
    obj->signaled = (bInitialState != FALSE);
    std::lock_guard<std::mutex> lock(SyncSetMutex());
    SyncObjects().insert(obj);
    return obj;
}

BOOL SetEvent(HANDLE hEvent) {
    auto* obj = static_cast<SyncObject*>(hEvent);
    if (!obj) return FALSE;
    {
        std::lock_guard<std::mutex> lock(obj->mtx);
        obj->signaled = true;
    }
    obj->cv.notify_all();
    return TRUE;
}

BOOL ResetEvent(HANDLE hEvent) {
    auto* obj = static_cast<SyncObject*>(hEvent);
    if (!obj) return FALSE;
    std::lock_guard<std::mutex> lock(obj->mtx);
    obj->signaled = false;
    return TRUE;
}

DWORD WaitForSingleObject(HANDLE hHandle, DWORD dwMilliseconds) {
    auto* obj = static_cast<SyncObject*>(hHandle);
    if (!obj) return WAIT_FAILED;
    if (obj->kind == SyncKind::Thread) {
        if (obj->thread.joinable()) {
            obj->thread.join();
        }
        return WAIT_OBJECT_0;
    }
    std::unique_lock<std::mutex> lock(obj->mtx);
    if (dwMilliseconds == INFINITE) {
        obj->cv.wait(lock, [obj]() { return obj->signaled; });
    } else {
        if (!obj->cv.wait_for(lock, std::chrono::milliseconds(dwMilliseconds),
                              [obj]() { return obj->signaled; })) {
            return WAIT_TIMEOUT;
        }
    }
    if (!obj->manualReset) obj->signaled = false;
    return WAIT_OBJECT_0;
}

DWORD WaitForMultipleObjects(DWORD nCount, const HANDLE* lpHandles, BOOL bWaitAll, DWORD dwMilliseconds) {
    if (nCount == 0 || !lpHandles) return WAIT_FAILED;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(dwMilliseconds);
    for (;;) {
        if (bWaitAll) {
            bool allSignaled = true;
            for (DWORD i = 0; i < nCount; ++i) {
                auto* obj = static_cast<SyncObject*>(lpHandles[i]);
                if (!obj) return WAIT_FAILED;
                std::lock_guard<std::mutex> lock(obj->mtx);
                if (!obj->signaled) { allSignaled = false; break; }
            }
            if (allSignaled) {
                for (DWORD i = 0; i < nCount; ++i) {
                    auto* obj = static_cast<SyncObject*>(lpHandles[i]);
                    std::lock_guard<std::mutex> lock(obj->mtx);
                    if (!obj->manualReset) obj->signaled = false;
                }
                return WAIT_OBJECT_0;
            }
        } else {
            for (DWORD i = 0; i < nCount; ++i) {
                auto* obj = static_cast<SyncObject*>(lpHandles[i]);
                if (!obj) return WAIT_FAILED;
                std::lock_guard<std::mutex> lock(obj->mtx);
                if (obj->signaled) {
                    if (!obj->manualReset) obj->signaled = false;
                    return WAIT_OBJECT_0 + i;
                }
            }
        }
        if (dwMilliseconds != INFINITE && std::chrono::steady_clock::now() >= deadline) {
            return WAIT_TIMEOUT;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}

// TODO(T-018): Respect dwStackSize (>= 256 KB), configure Switch core affinity, and assign unique ThreadId values (see docs/ROADMAP.md).
HANDLE CreateThread(void*, size_t, LPTHREAD_START_ROUTINE lpStartAddress,
                    LPVOID lpParameter, DWORD, LPDWORD lpThreadId) {
    if (!lpStartAddress) return nullptr;
    auto* obj = new SyncObject();
    obj->kind = SyncKind::Thread;
    {
        std::lock_guard<std::mutex> lock(SyncSetMutex());
        SyncObjects().insert(obj);
    }
    if (lpThreadId) *lpThreadId = 1;
    obj->thread = std::thread([obj, lpStartAddress, lpParameter]() {
        lpStartAddress(lpParameter);
        std::lock_guard<std::mutex> lock(obj->mtx);
        obj->signaled = true;
        obj->cv.notify_all();
    });
    return obj;
}

BOOL SetThreadPriority(HANDLE, int) { return TRUE; }

DWORD GetTickCount(void) {
    static auto t0 = std::chrono::steady_clock::now();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0);
    return static_cast<DWORD>(ms.count());
}

} // extern "C"
