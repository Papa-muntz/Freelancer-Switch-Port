#include "windows.h"
#include "SwitchInput.h"
#include "fl_vfs.h"

#include <csignal>
#include <cstdio>
#include <cstring>
#include <exception>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __SWITCH__
#include <switch.h>
#ifdef RPSDL_HAVE_SDL2
#include <SDL.h>
#endif

static std::string& SwitchAppDir() {
    static std::string s_dir = "sdmc:/switch/freelancer";
    return s_dir;
}
static std::string& SwitchLogPath() {
    static std::string s_path = "sdmc:/switch/freelancer/fl_switch.log";
    return s_path;
}
#define g_switchAppDir (SwitchAppDir())
#define g_switchLogPath (SwitchLogPath())
static bool g_switchCleanExit = false;
static int g_switchOrigStdoutFd = -1;
static int g_switchOrigStderrFd = -1;
static bool g_switchLogRedirected = false;
static bool g_switchSocketInit = false;
static int g_switchNxlinkSock = -1;
static AppletHookCookie g_switchAppletHookCookie{};
static bool g_switchAppletHookRegistered = false;

static void SwitchAppletHook(AppletHookType hook, void*)
{
    switch (hook)
    {
    case AppletHookType_OnOperationMode:
    {
        const AppletOperationMode mode = appletGetOperationMode();
        const int w = (mode == AppletOperationMode_Console) ? 1920 : 1280;
        const int h = (mode == AppletOperationMode_Console) ? 1080 : 720;
        flinput::SwitchInput::Instance().SetWindowSize(w, h);
        std::fprintf(stderr, "[Switch] Applet OnOperationMode -> %s (%dx%d)\n",
                     mode == AppletOperationMode_Console ? "Docked" : "Handheld", w, h);
        break;
    }
    case AppletHookType_OnFocusState:
    {
        const AppletFocusState focus = appletGetFocusState();
        if (focus != AppletFocusState_InFocus)
        {
            flinput::SwitchInput::Instance().ResetAllInputs();
        }
        std::fprintf(stderr, "[Switch] Applet OnFocusState -> %d\n", static_cast<int>(focus));
        break;
    }
    default:
        break;
    }
}

static void SwitchOnTerminate()
{
    std::fprintf(stderr, "\n[TERMINATE] Unhandled C++ exception!\n");
    std::fflush(stderr);
    if (g_switchLogRedirected)
    {
        fsync(fileno(stderr));
    }
    svcSleepThread(200000000ULL);
    svcExitProcess();
}

static void SwitchOnAbort(int sig)
{
    std::fprintf(stderr, "\n[ABORT] signal=%d\n", sig);
    std::fflush(stderr);
    if (g_switchLogRedirected)
    {
        fsync(fileno(stderr));
    }
    svcSleepThread(200000000ULL);
    svcExitProcess();
}

static void SwitchFlushLog()
{
    std::fflush(stdout);
    std::fflush(stderr);
    if (g_switchLogRedirected)
    {
        fsync(fileno(stderr));
    }
}

extern "C" {
extern char* fake_heap_start;
extern char* fake_heap_end;

alignas(16) u8 __nx_exception_stack[0x8000];
u64 __nx_exception_stack_size = sizeof(__nx_exception_stack);
extern char _start[];

void __libnx_exception_handler(ThreadExceptionDump* ctx)
{
    const u64 base = reinterpret_cast<u64>(_start);
    const u64 pc = ctx->pc.x;
    const u64 lr = ctx->lr.x;
    const u64 far = ctx->far.x;
    std::fprintf(stderr,
        "\n[CRASH] desc=0x%x esr=0x%x base=0x%llx\n"
        "[CRASH] PC=0x%llx (+0x%llx) LR=0x%llx (+0x%llx) FAR=0x%llx SP=0x%llx\n"
        "[CRASH] X0=0x%llx X1=0x%llx X2=0x%llx X3=0x%llx\n",
        ctx->error_desc, ctx->esr, (unsigned long long)base,
        (unsigned long long)pc, (unsigned long long)(pc >= base ? pc - base : 0),
        (unsigned long long)lr, (unsigned long long)(lr >= base ? lr - base : 0),
        (unsigned long long)far, (unsigned long long)ctx->sp.x,
        (unsigned long long)ctx->cpu_gprs[0].x,
        (unsigned long long)ctx->cpu_gprs[1].x,
        (unsigned long long)ctx->cpu_gprs[2].x,
        (unsigned long long)ctx->cpu_gprs[3].x);
    std::fflush(stderr);
    if (g_switchLogRedirected)
    {
        fsync(fileno(stderr));
    }
    svcSleepThread(200000000ULL);
    svcExitProcess();
}
}

// libnx defaults: __nx_heap_size = 0 uses the full hbloader heap override (or auto-max
// via svcGetInfo), and __nx_nv_transfermem_size = 8 MiB (sufficient for Mesa GLES2).
static void SwitchLogMemoryInfo()
{
    u64 totalMem = 0;
    u64 usedMem = 0;
    u64 stackRegion = 0;
    svcGetInfo(&totalMem, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0);
    svcGetInfo(&usedMem, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0);
    svcGetInfo(&stackRegion, InfoType_StackRegionSize, CUR_PROCESS_HANDLE, 0);
    const std::size_t heapBytes =
        (fake_heap_end > fake_heap_start) ? static_cast<std::size_t>(fake_heap_end - fake_heap_start) : 0;
    std::fprintf(
        stderr,
        "[Switch] Memory: appletType=%d heapOverride=%d heap=%.1f MiB total=%.1f MiB used=%.1f MiB stackRegion=%llu KiB\n",
        static_cast<int>(appletGetAppletType()),
        envHasHeapOverride() ? 1 : 0,
        static_cast<double>(heapBytes) / (1024.0 * 1024.0),
        static_cast<double>(totalMem) / (1024.0 * 1024.0),
        static_cast<double>(usedMem) / (1024.0 * 1024.0),
        static_cast<unsigned long long>(stackRegion / 1024ULL));
}

static void SwitchOnAtExit()
{
    SwitchFlushLog();
#ifdef RPSDL_HAVE_SDL2
    SDL_Quit();
#endif
    SwitchFlushLog();

    if (g_switchOrigStdoutFd >= 0)
    {
        dup2(g_switchOrigStdoutFd, fileno(stdout));
        close(g_switchOrigStdoutFd);
        g_switchOrigStdoutFd = -1;
    }
    if (g_switchOrigStderrFd >= 0)
    {
        dup2(g_switchOrigStderrFd, fileno(stderr));
        close(g_switchOrigStderrFd);
        g_switchOrigStderrFd = -1;
    }
    g_switchLogRedirected = false;
    std::clearerr(stdout);
    std::clearerr(stderr);

    if (g_switchNxlinkSock >= 0)
    {
        close(g_switchNxlinkSock);
        g_switchNxlinkSock = -1;
    }
    if (g_switchSocketInit)
    {
        socketExit();
        g_switchSocketInit = false;
    }

    if (!g_switchCleanExit)
    {
        consoleInit(nullptr);
        std::printf("Freelancer stopped unexpectedly!\n");
        std::printf("AppDir: %s\n", g_switchAppDir.c_str());
        std::printf("Log: %s\n\n", g_switchLogPath.c_str());
        std::FILE* lf = std::fopen(g_switchLogPath.c_str(), "r");
        if (lf)
        {
            char line[256];
            while (std::fgets(line, sizeof(line), lf))
            {
                std::printf("%s", line);
            }
            std::fclose(lf);
        }
        else
        {
            std::printf("(log file could not be opened)\n");
        }
        std::printf("\nPress + (Plus) or B to exit...\n");
        consoleUpdate(nullptr);

        PadState pad;
        padConfigureInput(1, HidNpadStyleSet_NpadStandard);
        padInitializeDefault(&pad);
        while (appletMainLoop())
        {
            padUpdate(&pad);
            u64 kDown = padGetButtonsDown(&pad);
            if (kDown & (HidNpadButton_Plus | HidNpadButton_B))
                break;
            consoleUpdate(nullptr);
        }
        consoleExit(nullptr);
    }
    romfsExit();
}
#endif

class IClient;
class IChatClient;

extern "C" {
void Init_dacom();
void Init_x86math();
void Init_readfile();
void Init_system();
void Init_shading();
void Init_rendcomp();
void Init_engbase();
void Init_flmaterials();
void Init_alchemy();
void Init_deformable2();
void Init_rpsdl();
void Init_soundstreamer();
void Init_soundmanager();
void Init_thorn();
void Init_ximage();
void Init_server();
void Init_content();
IClient* GetClientInterface();
IChatClient* GetChatClientInterface();
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE prev, LPSTR cmd, int show);

int main(int argc, char** argv)
{
    std::fprintf(stderr, "[Boot] Entered main()\n");
    std::fflush(stderr);
#ifdef __SWITCH__
    romfsInit();
    if (argc > 0 && argv && argv[0])
    {
        std::string exePath(argv[0]);
        std::size_t slash = exePath.find_last_of('/');
        if (slash != std::string::npos && slash > 0)
        {
            std::string candidate = exePath.substr(0, slash);
            struct stat st{};
            if (stat((candidate + "/DATA").c_str(), &st) == 0)
            {
                g_switchAppDir = candidate;
            }
            else if (stat("sdmc:/switch/freelancer/DATA", &st) == 0)
            {
                g_switchAppDir = "sdmc:/switch/freelancer";
            }
            else
            {
                g_switchAppDir = candidate;
            }
        }
    }
    chdir(g_switchAppDir.c_str());
    VFS_SetRoot(g_switchAppDir.c_str());
    {
        std::string savesDir = g_switchAppDir + "/saves";
        mkdir(savesDir.c_str(), 0777);
    }

    std::fflush(stdout);
    std::fflush(stderr);
    g_switchOrigStdoutFd = dup(fileno(stdout));
    g_switchOrigStderrFd = dup(fileno(stderr));

    if (R_SUCCEEDED(socketInitializeDefault()))
    {
        g_switchSocketInit = true;
        g_switchNxlinkSock = nxlinkStdio();
    }

    if (g_switchNxlinkSock < 0)
    {
        g_switchLogPath = g_switchAppDir + "/fl_switch.log";
        int logFd = open(g_switchLogPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
        if (logFd < 0)
        {
            g_switchLogPath = "sdmc:/fl_switch.log";
            logFd = open(g_switchLogPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
        }
        if (logFd >= 0)
        {
            dup2(logFd, fileno(stdout));
            dup2(fileno(stdout), fileno(stderr));
            if (logFd != fileno(stdout) && logFd != fileno(stderr))
                close(logFd);
            g_switchLogRedirected = true;
        }
        else
        {
            if (g_switchOrigStdoutFd >= 0)
            {
                close(g_switchOrigStdoutFd);
                g_switchOrigStdoutFd = -1;
            }
            if (g_switchOrigStderrFd >= 0)
            {
                close(g_switchOrigStderrFd);
                g_switchOrigStderrFd = -1;
            }
        }
    }
    else
    {
        g_switchLogRedirected = false;
    }
    std::setvbuf(stdout, nullptr, _IOLBF, BUFSIZ);
    std::setvbuf(stderr, nullptr, _IOLBF, BUFSIZ);
    std::atexit(SwitchOnAtExit);
    std::set_terminate(SwitchOnTerminate);
    std::signal(SIGABRT, SwitchOnAbort);
    std::fprintf(stderr, "[Switch] Starting Freelancer... appDir=%s nxlink=%d\n",
                 g_switchAppDir.c_str(), g_switchNxlinkSock >= 0 ? 1 : 0);
    SwitchLogMemoryInfo();
    SwitchFlushLog();
#endif

    // AGENT-NOTE: All DACOM subsystems must register statically via Init_*() before WinMain().
    Init_dacom();
    Init_x86math();
    Init_readfile();
    Init_system();
    Init_shading();
    Init_rendcomp();
    Init_engbase();
    Init_flmaterials();
    Init_alchemy();
    Init_deformable2();
    Init_rpsdl();
    Init_soundstreamer();
    Init_soundmanager();
    Init_thorn();
    Init_ximage();
    Init_server();
    Init_content();

    FL_RegisterStaticExport("freelancer", "GetClientInterface", reinterpret_cast<FARPROC>(&GetClientInterface));
    FL_RegisterStaticExport("freelancer", "GetChatClientInterface", reinterpret_cast<FARPROC>(&GetChatClientInterface));
    FL_RegisterStaticModuleAlias("freelancer.exe", "freelancer");

#ifdef FL_PORT
    std::fprintf(stderr, "[Boot] Subsystems initialized. Initializing SwitchInput...\n");
#ifdef __SWITCH__
    SwitchFlushLog();
#endif
#endif
#ifdef RPSDL_HAVE_SDL2
    SDL_SetMainReady();
#endif
    flinput::SwitchInput::Instance().Initialize();
    flinput::SwitchInput::Instance().SetMode(flinput::InputMode::Menu);
#ifdef __SWITCH__
    appletHook(&g_switchAppletHookCookie, SwitchAppletHook, nullptr);
    g_switchAppletHookRegistered = true;
#endif

    std::string cmdLine;
    for (int i = 1; i < argc; ++i)
    {
        if (!cmdLine.empty())
            cmdLine += ' ';
        cmdLine += argv[i];
    }

#ifdef FL_PORT
    std::fprintf(stderr, "[Boot] Calling WinMain...\n");
#ifdef __SWITCH__
    SwitchFlushLog();
#endif
#endif
    int exitCode = WinMain(nullptr, nullptr, const_cast<LPSTR>(cmdLine.c_str()), SW_SHOW);
#ifdef __SWITCH__
    std::fprintf(stderr, "[Switch] WinMain exited with code %d\n", exitCode);
    if (exitCode == 0)
        g_switchCleanExit = true;
    SwitchFlushLog();
#endif

#ifdef __SWITCH__
    if (g_switchAppletHookRegistered)
    {
        appletUnhook(&g_switchAppletHookCookie);
        g_switchAppletHookRegistered = false;
    }
#endif
    flinput::SwitchInput::Instance().Shutdown();
    return exitCode;
}
