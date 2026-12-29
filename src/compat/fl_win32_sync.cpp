#include "windows.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <pthread.h>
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
    pthread_t pthreadHandle{};
    bool hasPthread = false;
    std::atomic<bool> detached{false};
};

std::mutex& SyncSetMutex() {
    static std::mutex s_mtx;
    return s_mtx;
}

std::unordered_set<SyncObject*>& SyncObjects() {
    static std::unordered_set<SyncObject*> s_set;
    return s_set;
}

std::mutex& WaitAnyMutex() {
    static std::mutex s_mtx;
    return s_mtx;
}

std::condition_variable& WaitAnyCv() {
    static std::condition_variable s_cv;
    return s_cv;
}

std::atomic<DWORD>& NextThreadId() {
    static std::atomic<DWORD> s_next{2};
    return s_next;
}

SyncObject* ValidateSyncHandle(HANDLE h) {
    if (!h) return nullptr;
    auto* obj = static_cast<SyncObject*>(h);
    std::lock_guard<std::mutex> lock(SyncSetMutex());
    auto& objs = SyncObjects();
    return (objs.find(obj) != objs.end()) ? obj : nullptr;
}

struct ThreadStartCtx {
    SyncObject* obj;
    LPTHREAD_START_ROUTINE fn;
    LPVOID param;
};

void* PthreadEntry(void* arg) {
    auto* ctx = static_cast<ThreadStartCtx*>(arg);
    SyncObject* obj = ctx->obj;
    LPTHREAD_START_ROUTINE fn = ctx->fn;
    LPVOID param = ctx->param;
    delete ctx;

    fn(param);

    {
        std::lock_guard<std::mutex> lock(obj->mtx);
        obj->signaled = true;
    }
    obj->cv.notify_all();
    WaitAnyCv().notify_all();
    return nullptr;
}

} // namespace

extern "C" {

bool FlCompatTryCloseSyncHandle(HANDLE h) {
    auto* obj = static_cast<SyncObject*>(h);
    {
        std::lock_guard<std::mutex> lock(SyncSetMutex());
        auto& objs = SyncObjects();
        auto it = objs.find(obj);
        if (it == objs.end()) return false;
        objs.erase(it);
    }
    if (obj->kind == SyncKind::Thread) {
        if (obj->hasPthread) {
            if (!obj->detached.exchange(true)) {
                pthread_detach(obj->pthreadHandle);
            }
        } else if (obj->thread.joinable()) {
            obj->thread.detach();
        }
    }
    // Wait briefly only if a thread handle wasn't signaled? No, Win32 CloseHandle never blocks!
    if (obj->kind != SyncKind::Thread) {
        delete obj;
    } else {
        // Safe leak only if still running; if already signaled, delete immediately.
        bool done = false;
        {
            std::lock_guard<std::mutex> lock(obj->mtx);
            done = obj->signaled;
        }
        if (done) delete obj;
    }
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
    auto* obj = ValidateSyncHandle(hEvent);
    if (!obj) return FALSE;
    {
        std::lock_guard<std::mutex> lock(obj->mtx);
        obj->signaled = true;
    }
    obj->cv.notify_all();
    WaitAnyCv().notify_all();
    return TRUE;
}

BOOL ResetEvent(HANDLE hEvent) {
    auto* obj = ValidateSyncHandle(hEvent);
    if (!obj) return FALSE;
    std::lock_guard<std::mutex> lock(obj->mtx);
    obj->signaled = false;
    return TRUE;
}

DWORD WaitForSingleObject(HANDLE hHandle, DWORD dwMilliseconds) {
    auto* obj = ValidateSyncHandle(hHandle);
    if (!obj) return WAIT_FAILED;
    std::unique_lock<std::mutex> lock(obj->mtx);
    if (dwMilliseconds == INFINITE) {
        obj->cv.wait(lock, [obj]() { return obj->signaled; });
    } else {
        if (!obj->cv.wait_for(lock, std::chrono::milliseconds(dwMilliseconds),
                              [obj]() { return obj->signaled; })) {
            return WAIT_TIMEOUT;
        }
    }
    if (obj->kind == SyncKind::Event && !obj->manualReset) {
        obj->signaled = false;
    }
    return WAIT_OBJECT_0;
}

DWORD WaitForMultipleObjects(DWORD nCount, const HANDLE* lpHandles, BOOL bWaitAll, DWORD dwMilliseconds) {
    if (nCount == 0 || !lpHandles) return WAIT_FAILED;
    const bool infinite = (dwMilliseconds == INFINITE);
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(infinite ? 0 : dwMilliseconds);
    for (;;) {
        if (bWaitAll) {
            bool allSignaled = true;
            for (DWORD i = 0; i < nCount; ++i) {
                auto* obj = ValidateSyncHandle(lpHandles[i]);
                if (!obj) return WAIT_FAILED;
                std::lock_guard<std::mutex> lock(obj->mtx);
                if (!obj->signaled) { allSignaled = false; break; }
            }
            if (allSignaled) {
                for (DWORD i = 0; i < nCount; ++i) {
                    auto* obj = ValidateSyncHandle(lpHandles[i]);
                    if (!obj) return WAIT_FAILED;
                    std::lock_guard<std::mutex> lock(obj->mtx);
                    if (obj->kind == SyncKind::Event && !obj->manualReset) obj->signaled = false;
                }
                return WAIT_OBJECT_0;
            }
        } else {
            for (DWORD i = 0; i < nCount; ++i) {
                auto* obj = ValidateSyncHandle(lpHandles[i]);
                if (!obj) return WAIT_FAILED;
                std::lock_guard<std::mutex> lock(obj->mtx);
                if (obj->signaled) {
                    if (obj->kind == SyncKind::Event && !obj->manualReset) obj->signaled = false;
                    return WAIT_OBJECT_0 + i;
                }
            }
        }
        std::unique_lock<std::mutex> wlock(WaitAnyMutex());
        if (infinite) {
            WaitAnyCv().wait_for(wlock, std::chrono::milliseconds(50));
        } else {
            auto now = std::chrono::steady_clock::now();
            if (now >= deadline) return WAIT_TIMEOUT;
            WaitAnyCv().wait_until(wlock, deadline);
        }
    }
}

HANDLE CreateThread(void*, size_t dwStackSize, LPTHREAD_START_ROUTINE lpStartAddress,
                    LPVOID lpParameter, DWORD, LPDWORD lpThreadId) {
    if (!lpStartAddress) return nullptr;
    auto* obj = new SyncObject();
    obj->kind = SyncKind::Thread;
    {
        std::lock_guard<std::mutex> lock(SyncSetMutex());
        SyncObjects().insert(obj);
    }
    if (lpThreadId) *lpThreadId = NextThreadId().fetch_add(1);

    const size_t minStack = 256u * 1024u;
    const size_t stackSize = (dwStackSize >= minStack) ? dwStackSize : minStack;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, stackSize);
    auto* ctx = new ThreadStartCtx{obj, lpStartAddress, lpParameter};
    if (pthread_create(&obj->pthreadHandle, &attr, &PthreadEntry, ctx) == 0) {
        obj->hasPthread = true;
        pthread_attr_destroy(&attr);
        return obj;
    }
    pthread_attr_destroy(&attr);
    delete ctx;

    obj->thread = std::thread([obj, lpStartAddress, lpParameter]() {
        lpStartAddress(lpParameter);
        {
            std::lock_guard<std::mutex> lock(obj->mtx);
            obj->signaled = true;
        }
        obj->cv.notify_all();
        WaitAnyCv().notify_all();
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
