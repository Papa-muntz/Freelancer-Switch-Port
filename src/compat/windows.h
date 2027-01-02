// Freelancer Switch Port: Minimal Win32 / Platform Compatibility Header
#pragma once

#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <cerrno>
#include <cstdarg>
#include <ctime>
#include <cwchar>
#include <cwctype>
#include <arpa/inet.h>

// Calling conventions (no-op on ARM64 / modern non-x86 ABIs)
#ifndef __stdcall
#define __stdcall
#endif
#ifndef __cdecl
#define __cdecl
#endif
#ifndef WINAPI
#define WINAPI
#endif
#ifndef CALLBACK
#define CALLBACK
#endif

// MSVC-specific types and attributes (no-op for GCC/Clang on non-Windows)
#if !defined(_MSC_VER) && !defined(_WIN32)
#ifndef __declspec
#define __declspec(x)
#endif
#ifndef __int64
#define __int64 long long
#endif
#ifndef __thiscall
#define __thiscall
#endif
#endif

#ifndef APIENTRY
#define APIENTRY WINAPI
#endif

#define LOWORD(l) ((WORD)(((DWORD)(l)) & 0xffff))
#define HIWORD(l) ((WORD)((((DWORD)(l)) >> 16) & 0xffff))

// MSVC specific types & builtins
#ifndef __debugbreak
#if defined(FL_PORT)
#define __debugbreak() ((void)0)
#elif defined(__has_builtin) && __has_builtin(__builtin_trap)
#define __debugbreak() __builtin_trap()
#else
#define __debugbreak() abort()
#endif
#endif

// Basic Win32 scalar types (fixed 32-bit layout matching Win32)
typedef int32_t          BOOL;
typedef uint8_t          BYTE;
typedef uint16_t         WORD;
typedef uint32_t         DWORD;
typedef DWORD*           LPDWORD;
typedef uint32_t         UINT;
typedef int32_t          INT;
typedef int32_t          LONG;
typedef uint32_t         ULONG;
typedef int64_t          LONGLONG;
typedef uint64_t         ULONGLONG;
typedef float            FLOAT;

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

// Pointer and handle types
typedef void*            HANDLE;
typedef void*            HINSTANCE;
typedef void*            HMODULE;
typedef void*            HWND;
typedef void*            HDC;
typedef void*            HGLRC;
typedef void*            HRSRC;
typedef void*            HGLOBAL;
typedef void*            LPVOID;
typedef const void*      LPCVOID;
typedef char             CHAR;
typedef char*            LPSTR;
typedef const char*      LPCSTR;
typedef wchar_t*         LPWSTR;
typedef const wchar_t*   LPCWSTR;
typedef struct _SECURITY_ATTRIBUTES {
    DWORD  nLength;
    LPVOID lpSecurityDescriptor;
    BOOL   bInheritHandle;
} SECURITY_ATTRIBUTES, *PSECURITY_ATTRIBUTES, *LPSECURITY_ATTRIBUTES;
typedef void*            LPOVERLAPPED;
typedef intptr_t         INT_PTR;
typedef uintptr_t        UINT_PTR;

typedef struct _STARTUPINFOA {
    DWORD  cb;
    LPSTR  lpReserved;
    LPSTR  lpDesktop;
    LPSTR  lpTitle;
    DWORD  dwX;
    DWORD  dwY;
    DWORD  dwXSize;
    DWORD  dwYSize;
    DWORD  dwXCountChars;
    DWORD  dwYCountChars;
    DWORD  dwFillAttribute;
    DWORD  dwFlags;
    WORD   wShowWindow;
    WORD   cbReserved2;
    BYTE*  lpReserved2;
    HANDLE hStdInput;
    HANDLE hStdOutput;
    HANDLE hStdError;
} STARTUPINFOA, *LPSTARTUPINFOA;

typedef struct _PROCESS_INFORMATION {
    HANDLE hProcess;
    HANDLE hThread;
    DWORD  dwProcessId;
    DWORD  dwThreadId;
} PROCESS_INFORMATION, *LPPROCESS_INFORMATION;

typedef void*            PVOID;
typedef struct _EXCEPTION_RECORD {
    DWORD ExceptionCode;
    DWORD ExceptionFlags;
    struct _EXCEPTION_RECORD* ExceptionRecord;
    PVOID ExceptionAddress;
    DWORD NumberParameters;
    uintptr_t ExceptionInformation[15];
} EXCEPTION_RECORD, *PEXCEPTION_RECORD;

typedef struct _EXCEPTION_POINTERS {
    PEXCEPTION_RECORD ExceptionRecord;
    void* ContextRecord;
} EXCEPTION_POINTERS, *PEXCEPTION_POINTERS;

typedef struct _MEMORYSTATUS {
    DWORD dwLength;
    DWORD dwMemoryLoad;
    size_t dwTotalPhys;
    size_t dwAvailPhys;
    size_t dwTotalPageFile;
    size_t dwAvailPageFile;
    size_t dwTotalVirtual;
    size_t dwAvailVirtual;
} MEMORYSTATUS, *LPMEMORYSTATUS;

#ifndef WM_INITDIALOG
#define WM_INITDIALOG 0x0110
#endif
#ifndef WM_COMMAND
#define WM_COMMAND 0x0111
#endif
#ifndef BM_SETCHECK
#define BM_SETCHECK 0x00F1
#endif
#ifndef BM_GETCHECK
#define BM_GETCHECK 0x00F0
#endif
#ifndef MAKEINTRESOURCEA
#define MAKEINTRESOURCEA(i) ((LPCSTR)(uintptr_t)(uint16_t)(i))
#endif
#ifndef WM_KEYDOWN
#define WM_KEYDOWN       0x0100
#define WM_KEYUP         0x0101
#define WM_CHAR          0x0102
#define WM_SYSKEYDOWN    0x0104
#define WM_SYSKEYUP      0x0105
#endif
#ifndef WM_SETFOCUS
#define WM_SETFOCUS      0x0007
#define WM_KILLFOCUS     0x0008
#define WM_ACTIVATE      0x0006
#define WM_ACTIVATEAPP   0x001C
#define WM_CLOSE         0x0010
#define WM_DESTROY       0x0002
#define WM_MOVE          0x0003
#define WM_SIZE          0x0005
#define WM_PAINT         0x000F
#define WM_ERASEBKGND    0x0014
#define WM_SETCURSOR     0x0020
#define WM_NCHITTEST     0x0084
#define WM_SYSCOMMAND    0x0112
#define WM_DISPLAYCHANGE 0x007E
#endif
#ifndef MAPVK_VK_TO_VSC
#define MAPVK_VK_TO_VSC 0
#endif
#ifndef CW_USEDEFAULT
#define CW_USEDEFAULT ((int)0x80000000)
#endif
#ifndef GWL_STYLE
#define GWL_STYLE   (-16)
#define GWL_EXSTYLE (-20)
#endif
#ifndef HWND_TOPMOST
#define HWND_TOPMOST    ((HWND)(intptr_t)-1)
#define HWND_NOTOPMOST  ((HWND)(intptr_t)-2)
#endif
#ifndef SW_HIDE
#define SW_HIDE    0
#define SW_SHOW    5
#define SW_RESTORE 9
#endif
#ifndef CS_DBLCLKS
#define CS_DBLCLKS 0x0008
#endif
#ifndef IDC_ARROW
#define IDC_ARROW MAKEINTRESOURCEA(32512)
#endif
#ifndef BLACK_BRUSH
#define BLACK_BRUSH 4
#endif
#ifndef HTCLIENT
#define HTCLIENT 1
#endif
#ifndef SC_CLOSE
#define SC_CLOSE      0xF060
#define SC_SCREENSAVE 0xF140
#endif
#ifndef WM_MOUSEMOVE
#define WM_MOUSEMOVE  0x0200
#endif
#ifndef HMENU
typedef void* HMENU;
#endif
#ifndef EXCEPTION_EXECUTE_HANDLER
#define EXCEPTION_EXECUTE_HANDLER 1
#endif
#ifndef EXCEPTION_CONTINUE_SEARCH
#define EXCEPTION_CONTINUE_SEARCH 0
#endif
#ifndef WAIT_ABANDONED
#define WAIT_ABANDONED 0x00000080L
#endif

typedef int32_t          HRESULT;
typedef int (__stdcall *FARPROC)();

#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)

#define MAX_PATH         260
#define _MAX_PATH        260
#define _MAX_DRIVE       3
#define _MAX_DIR         256
#define _MAX_FNAME       256
#define _MAX_EXT         256

#ifndef GUID_DEFINED
#define GUID_DEFINED
typedef struct _GUID {
    uint32_t Data1;
    uint16_t Data2;
    uint16_t Data3;
    uint8_t  Data4[8];
} GUID;
#endif

// COM definitions
#ifndef SUCCEEDED
#define SUCCEEDED(hr)    (((HRESULT)(hr)) >= 0)
#endif
#ifndef FAILED
#define FAILED(hr)       (((HRESULT)(hr)) < 0)
#endif
#define S_OK             ((HRESULT)0L)
#define S_FALSE          ((HRESULT)1L)
#define E_FAIL           ((HRESULT)0x80004005L)
#define E_NOINTERFACE    ((HRESULT)0x80004002L)
#define E_OUTOFMEMORY    ((HRESULT)0x8007000EL)
#define E_INVALIDARG     ((HRESULT)0x80070057L)

// Dialog / Message box constants
#define IDOK       1
#define IDCANCEL   2
#define IDABORT    3
#define IDRETRY    4
#define IDIGNORE   5
#define IDYES      6
#define IDNO       7

#define MB_OK                       0x00000000L
#define MB_OKCANCEL                 0x00000001L
#define MB_ABORTRETRYIGNORE         0x00000002L
#define MB_YESNOCANCEL              0x00000003L
#define MB_YESNO                    0x00000004L
#define MB_RETRYCANCEL              0x00000005L
#define MB_ICONERROR                0x00000010L
#define MB_ICONHAND                 MB_ICONERROR
#define MB_TOPMOST                  0x00040000L

#define FORMAT_MESSAGE_ALLOCATE_BUFFER 0x00000100
#define FORMAT_MESSAGE_IGNORE_INSERTS  0x00000200
#define FORMAT_MESSAGE_FROM_SYSTEM     0x00001000
#define LANG_NEUTRAL                   0x00
#define SUBLANG_DEFAULT                0x01
#define MAKELANGID(p, s)               ((((WORD)(s)) << 10) | (WORD)(p))

#ifndef HICON
typedef void* HICON;
#endif
#ifndef HLOCAL
typedef void* HLOCAL;
#endif
#ifndef HGDIOBJ
typedef void* HGDIOBJ;
#endif
#ifndef HBITMAP
typedef void* HBITMAP;
#endif
#ifndef HRGN
typedef void* HRGN;
#endif
#ifndef HBRUSH
typedef void* HBRUSH;
#endif
#ifndef HCURSOR
typedef void* HCURSOR;
#endif
#ifndef CURSOR_SHOWING
#define CURSOR_SHOWING 0x00000001
#endif
#ifndef REGSAM
typedef DWORD REGSAM;
#endif
#ifndef REG_BINARY
#define REG_BINARY 3
#endif
#ifndef SW_SHOWNORMAL
#define SW_SHOWNORMAL 1
#define SW_MINIMIZE   6
#define SW_MAXIMIZE   3
#endif
#ifndef IMAGE_CURSOR
#define IMAGE_CURSOR 2
#define LR_SHARED    0x8000
#endif
#ifndef MAKEINTRESOURCEA
#define MAKEINTRESOURCEA(i) ((LPCSTR)(uintptr_t)(WORD)(i))
#endif
#ifndef _MCW_PC
#define _MCW_PC 0x00030000
#define _PC_24  0x00020000
#define _PC_53  0x00010000
#define _PC_64  0x00000000
#endif
#ifndef BI_RGB
#define BI_RGB         0L
#define DIB_RGB_COLORS 0
#endif

typedef struct tagRGBQUAD {
    BYTE rgbBlue;
    BYTE rgbGreen;
    BYTE rgbRed;
    BYTE rgbReserved;
} RGBQUAD;

typedef struct tagBITMAPINFOHEADER {
    DWORD biSize;
    LONG  biWidth;
    LONG  biHeight;
    WORD  biPlanes;
    WORD  biBitCount;
    DWORD biCompression;
    DWORD biSizeImage;
    LONG  biXPelsPerMeter;
    LONG  biYPelsPerMeter;
    DWORD biClrUsed;
    DWORD biClrImportant;
} BITMAPINFOHEADER, *LPBITMAPINFOHEADER;

typedef struct tagBITMAPINFO {
    BITMAPINFOHEADER bmiHeader;
    RGBQUAD          bmiColors[1];
} BITMAPINFO, *LPBITMAPINFO;

#ifndef VK_BACK
#define VK_BACK    0x08
#define VK_TAB     0x09
#define VK_RETURN  0x0D
#define VK_SHIFT   0x10
#define VK_CONTROL 0x11
#define VK_MENU    0x12
#define VK_ESCAPE  0x1B
#define VK_SPACE   0x20
#define VK_END     0x23
#define VK_HOME    0x24
#define VK_LEFT    0x25
#define VK_UP      0x26
#define VK_RIGHT   0x27
#define VK_DOWN    0x28
#define VK_INSERT  0x2D
#define VK_DELETE  0x2E
#define VK_F1      0x70
#define VK_F2      0x71
#define VK_F3      0x72
#define VK_F4      0x73
#define VK_F5      0x74
#define VK_F6      0x75
#define VK_F7      0x76
#define VK_F8      0x77
#define VK_F9      0x78
#define VK_F10     0x79
#define VK_F11     0x7A
#define VK_F12     0x7B
#endif
#ifndef HANDLE
typedef void* HANDLE;
#endif
#ifndef WPARAM
typedef uintptr_t WPARAM;
#endif
#ifndef LPARAM
typedef intptr_t LPARAM;
#endif
#ifndef LRESULT
typedef intptr_t LRESULT;
#endif
#ifndef HKEY
typedef void* HKEY;
#endif
#ifndef LPBYTE
typedef BYTE* LPBYTE;
#endif

#define HKEY_CURRENT_USER  ((HKEY)(intptr_t)0x80000001)
#define HKEY_LOCAL_MACHINE ((HKEY)(intptr_t)0x80000002)
#define KEY_QUERY_VALUE    0x0001
#define KEY_SET_VALUE      0x0002
#define KEY_READ           0x20019
#define KEY_WRITE          0x20006
#define ERROR_SUCCESS      0L
#define REG_SZ             1
#define REG_DWORD          4

typedef struct tagBITMAP {
    LONG bmType;
    LONG bmWidth;
    LONG bmHeight;
    LONG bmWidthBytes;
    WORD bmPlanes;
    WORD bmBitsPixel;
    void* bmBits;
} BITMAP;

typedef struct tagDIBSECTION {
    BITMAP dsBm;
    BITMAPINFOHEADER dsBmih;
    DWORD  dsBitfields[3];
    HANDLE dshSection;
    DWORD  dsOffset;
} DIBSECTION;

typedef struct tagSIZE {
    LONG cx;
    LONG cy;
} SIZE, *PSIZE, *LPSIZE;

typedef struct _OSVERSIONINFOA {
    DWORD dwOSVersionInfoSize;
    DWORD dwMajorVersion;
    DWORD dwMinorVersion;
    DWORD dwBuildNumber;
    DWORD dwPlatformId;
    char  szCSDVersion[128];
} OSVERSIONINFOA, *LPOSVERSIONINFOA;

typedef struct _OSVERSIONINFOW {
    DWORD dwOSVersionInfoSize;
    DWORD dwMajorVersion;
    DWORD dwMinorVersion;
    DWORD dwBuildNumber;
    DWORD dwPlatformId;
    wchar_t szCSDVersion[128];
} OSVERSIONINFOW, *LPOSVERSIONINFOW;

#ifndef VER_PLATFORM_WIN32_NT
#define VER_PLATFORM_WIN32_NT 2
#endif
#ifndef CP_ACP
#define CP_ACP  0
#endif
#ifndef CP_UTF8
#define CP_UTF8 65001
#endif
#ifndef HFONT
struct HFONT__ { int unused; };
typedef HFONT__* HFONT;
#endif
#ifndef HDC
typedef void* HDC;
#endif

typedef struct tagLOGFONTA {
    LONG lfHeight;
    LONG lfWidth;
    LONG lfEscapement;
    LONG lfOrientation;
    LONG lfWeight;
    BYTE lfItalic;
    BYTE lfUnderline;
    BYTE lfStrikeOut;
    BYTE lfCharSet;
    BYTE lfOutPrecision;
    BYTE lfClipPrecision;
    BYTE lfQuality;
    BYTE lfPitchAndFamily;
    char lfFaceName[32];
} LOGFONTA, *PLOGFONTA, *LPLOGFONTA;

typedef struct tagTEXTMETRICA {
    LONG tmHeight;
    LONG tmAscent;
    LONG tmDescent;
    LONG tmInternalLeading;
    LONG tmExternalLeading;
    LONG tmAveCharWidth;
    LONG tmMaxCharWidth;
    LONG tmWeight;
    LONG tmOverhang;
    LONG tmDigitizedAspectX;
    LONG tmDigitizedAspectY;
    BYTE tmFirstChar;
    BYTE tmLastChar;
    BYTE tmDefaultChar;
    BYTE tmBreakChar;
    BYTE tmItalic;
    BYTE tmUnderlined;
    BYTE tmStruckOut;
    BYTE tmPitchAndFamily;
    BYTE tmCharSet;
} TEXTMETRICA, *PTEXTMETRICA, *LPTEXTMETRICA;

// Rect and point
typedef struct tagRECT
{
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
} RECT, *LPRECT;

inline BOOL SetRect(LPRECT lprc, int xLeft, int yTop, int xRight, int yBottom)
{
    if (!lprc) return FALSE;
    lprc->left = xLeft;
    lprc->top = yTop;
    lprc->right = xRight;
    lprc->bottom = yBottom;
    return TRUE;
}

typedef union _LARGE_INTEGER {
    struct {
        DWORD LowPart;
        LONG HighPart;
    };
    int64_t QuadPart;
} LARGE_INTEGER, *PLARGE_INTEGER;

struct POINT
{
    int32_t x;
    int32_t y;
};
typedef POINT* LPPOINT;

// Critical section wrapper
struct CRITICAL_SECTION
{
    void* native_mutex;
    int32_t lock_count;
};

#ifdef __cplusplus
extern "C" {
#endif
void InitializeCriticalSection(CRITICAL_SECTION* lpCriticalSection);
void DeleteCriticalSection(CRITICAL_SECTION* lpCriticalSection);
void EnterCriticalSection(CRITICAL_SECTION* lpCriticalSection);
void LeaveCriticalSection(CRITICAL_SECTION* lpCriticalSection);
#ifdef __cplusplus
}
#endif

// String and I/O macros
#ifndef _copysign
#define _copysign copysign
#endif
#ifndef _isnan
#define _isnan isnan
#endif
inline int _wcsnicmp(const wchar_t* s1, const wchar_t* s2, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        wchar_t c1 = s1[i], c2 = s2[i];
        if (c1 >= L'A' && c1 <= L'Z') c1 += (L'a' - L'A');
        if (c2 >= L'A' && c2 <= L'Z') c2 += (L'a' - L'A');
        if (c1 != c2) return (c1 < c2) ? -1 : 1;
        if (c1 == 0) return 0;
    }
    return 0;
}
#ifndef _wcsdup
#define _wcsdup wcsdup
#endif

typedef struct _SYSTEMTIME {
    WORD wYear;
    WORD wMonth;
    WORD wDayOfWeek;
    WORD wDay;
    WORD wHour;
    WORD wMinute;
    WORD wSecond;
    WORD wMilliseconds;
} SYSTEMTIME, *PSYSTEMTIME, *LPSYSTEMTIME;

typedef struct tagMSG {
    HWND   hwnd;
    UINT   message;
    uintptr_t wParam;
    intptr_t  lParam;
    DWORD  time;
    POINT  pt;
} MSG, *PMSG, *LPMSG;

#ifndef PM_NOREMOVE
#define PM_NOREMOVE 0x0000
#define PM_REMOVE   0x0001
#endif
#ifndef WM_QUIT
#define WM_QUIT     0x0012
#endif
#ifndef QS_ALLINPUT
#define QS_ALLINPUT 0x04FF
#endif

#ifndef _stricmp
#define _stricmp strcasecmp
#endif
#ifndef stricmp
#define stricmp strcasecmp
#endif
#ifndef _strnicmp
#define _strnicmp strncasecmp
#endif
#ifndef strnicmp
#define strnicmp strncasecmp
#endif
#ifndef _strlwr
inline char* _strlwr(char* s) {
    if (!s) return s;
    for (char* p = s; *p; ++p) {
        if (*p >= 'A' && *p <= 'Z') *p = (char)(*p + ('a' - 'A'));
    }
    return s;
}
#endif
#ifndef _strdup
#define _strdup strdup
#endif
#ifndef _itoa
inline char* FlFormatUnsignedRadix(uint64_t val, char* str, int base) {
    static constexpr char kDigits[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    if (base < 2 || base > 36) base = 10;
    char tmp[65];
    int i = 0;
    if (val == 0) {
        tmp[i++] = '0';
    } else {
        const uint64_t ubase = static_cast<uint64_t>(base);
        while (val != 0) {
            tmp[i++] = kDigits[val % ubase];
            val /= ubase;
        }
    }
    int j = 0;
    while (i > 0) str[j++] = tmp[--i];
    str[j] = '\0';
    return str;
}
inline char* _itoa(int value, char* str, int base) {
    if (!str) return str;
    if (base < 2 || base > 36) base = 10;
    if (base == 10 && value < 0) {
        str[0] = '-';
        FlFormatUnsignedRadix(static_cast<uint64_t>(-static_cast<int64_t>(value)), str + 1, 10);
    } else {
        FlFormatUnsignedRadix(static_cast<uint32_t>(value), str, base);
    }
    return str;
}
#endif
#ifndef _vsnprintf
#define _vsnprintf vsnprintf
#endif
#ifndef _snprintf
#define _snprintf snprintf
#endif
#ifndef wsprintfA
#define wsprintfA sprintf
#endif

#ifndef OutputDebugStringA
#define OutputDebugStringA(s) printf("%s", s)
#endif

#ifdef __cplusplus
extern "C" {
#endif

// File I/O constants and structures
#define GENERIC_READ             0x80000000U
#define GENERIC_WRITE            0x40000000U
#define FILE_SHARE_READ          0x00000001U
#define FILE_SHARE_WRITE         0x00000002U

#define CREATE_NEW               1
#define CREATE_ALWAYS            2
#define OPEN_EXISTING            3
#define OPEN_ALWAYS              4
#define TRUNCATE_EXISTING        5

#define FILE_ATTRIBUTE_DIRECTORY 0x00000010U
#define FILE_ATTRIBUTE_NORMAL    0x00000080U
#define FILE_FLAG_SEQUENTIAL_SCAN 0x08000000U
#define INVALID_FILE_ATTRIBUTES  0xFFFFFFFFU

#define FILE_BEGIN               0
#define FILE_CURRENT             1
#define FILE_END                 2

#define PAGE_READONLY            0x02
#define PAGE_READWRITE           0x04
#define FILE_MAP_WRITE           0x02
#define FILE_MAP_READ            0x04

#define INVALID_FILE_SIZE        0xFFFFFFFFU
#define INVALID_SET_FILE_POINTER 0xFFFFFFFFU

#define MEM_COMMIT               0x00001000U
#define MEM_RESERVE              0x00002000U
#define MEM_RELEASE              0x00008000U

LPVOID VirtualAlloc(LPVOID lpAddress, size_t dwSize, DWORD flAllocationType, DWORD flProtect);
BOOL VirtualFree(LPVOID lpAddress, size_t dwSize, DWORD dwFreeType);

typedef struct _FILETIME {
    DWORD dwLowDateTime;
    DWORD dwHighDateTime;
} FILETIME, *PFILETIME, *LPFILETIME;

BOOL DosDateTimeToFileTime(WORD wFatDate, WORD wFatTime, FILETIME* lpFileTime);

struct WIN32_FIND_DATAA {
    DWORD dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
    DWORD dwReserved0;
    DWORD dwReserved1;
    CHAR cFileName[MAX_PATH];
    CHAR cAlternateFileName[14];
};
typedef WIN32_FIND_DATAA* LPWIN32_FIND_DATAA;

// Error handling
#ifndef ERROR_FILE_NOT_FOUND
#define ERROR_FILE_NOT_FOUND 2L
#endif
DWORD GetLastError(void);
void SetLastError(DWORD dwErrCode);

// Character type info
#ifndef CT_CTYPE1
#define CT_CTYPE1 0x0001
#endif
#ifndef C1_SPACE
#define C1_SPACE  0x0008
#endif
typedef WORD* LPWORD;
BOOL GetStringTypeW(DWORD dwInfoType, LPCWSTR lpSrcStr, int cchSrc, LPWORD lpCharType);
void GetLocalTime(LPSYSTEMTIME lpSystemTime);
LONG CompareFileTime(const FILETIME* lpFileTime1, const FILETIME* lpFileTime2);
BOOL CopyFileA(LPCSTR lpExistingFileName, LPCSTR lpNewFileName, BOOL bFailIfExists);

// File & Directory I/O
HANDLE CreateFileA(LPCSTR lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode,
                   LPSECURITY_ATTRIBUTES lpSecurityAttributes, DWORD dwCreationDisposition,
                   DWORD dwFlagsAndAttributes, HANDLE hTemplateFile);
BOOL ReadFile(HANDLE hFile, LPVOID lpBuffer, DWORD nNumberOfBytesToRead,
              LPDWORD lpNumberOfBytesRead, LPOVERLAPPED lpOverlapped);
BOOL WriteFile(HANDLE hFile, LPCVOID lpBuffer, DWORD nNumberOfBytesToWrite,
               LPDWORD lpNumberOfBytesWritten, LPOVERLAPPED lpOverlapped);
BOOL CloseHandle(HANDLE hObject);
DWORD SetFilePointer(HANDLE hFile, LONG lDistanceToMove, LONG* lpDistanceToMoveHigh, DWORD dwMoveMethod);
BOOL SetEndOfFile(HANDLE hFile);
DWORD GetFileSize(HANDLE hFile, LPDWORD lpFileSizeHigh);
BOOL GetFileTime(HANDLE hFile, LPFILETIME lpCreationTime, LPFILETIME lpLastAccessTime, LPFILETIME lpLastWriteTime);
DWORD GetFileAttributesA(LPCSTR lpFileName);

// File Mapping
HANDLE CreateFileMappingA(HANDLE hFile, LPSECURITY_ATTRIBUTES lpFileMappingAttributes,
                          DWORD flProtect, DWORD dwMaximumSizeHigh, DWORD dwMaximumSizeLow, LPCSTR lpName);
LPVOID MapViewOfFile(HANDLE hFileMappingObject, DWORD dwDesiredAccess,
                     DWORD dwFileOffsetHigh, DWORD dwFileOffsetLow, size_t dwNumberOfBytesToMap);
BOOL UnmapViewOfFile(LPCVOID lpBaseAddress);

// Directory Enumeration
HANDLE FindFirstFileA(LPCSTR lpFileName, LPWIN32_FIND_DATAA lpFindFileData);
BOOL FindNextFileA(HANDLE hFindFile, LPWIN32_FIND_DATAA lpFindFileData);
BOOL FindClose(HANDLE hFindFile);

// Path helpers
void _splitpath(const char* path, char* drive, char* dir, char* fname, char* ext);
void _makepath(char* path, const char* drive, const char* dir, const char* fname, const char* ext);
char* _fullpath(char* absPath, const char* relPath, size_t maxLength);
DWORD SearchPathA(LPCSTR lpPath, LPCSTR lpFileName, LPCSTR lpExtension, DWORD nBufferLength, LPSTR lpBuffer, LPSTR* lpFilePart);

typedef DWORD* LPDWORD;
typedef UINT* PUINT;

// Version info structure (VS_FIXEDFILEINFO)
struct VS_FIXEDFILEINFO {
    DWORD dwSignature;
    DWORD dwStrucVersion;
    DWORD dwFileVersionMS;
    DWORD dwFileVersionLS;
    DWORD dwProductVersionMS;
    DWORD dwProductVersionLS;
    DWORD dwFileFlagsMask;
    DWORD dwFileFlags;
    DWORD dwFileOS;
    DWORD dwFileType;
    DWORD dwFileSubtype;
    DWORD dwFileDateMS;
    DWORD dwFileDateLS;
};

DWORD GetFileVersionInfoSizeA(LPCSTR lptstrFilename, LPDWORD lpdwHandle);
BOOL GetFileVersionInfoA(LPCSTR lptstrFilename, DWORD dwHandle, DWORD dwLen, LPVOID lpData);
BOOL VerQueryValueA(LPCVOID pBlock, LPCSTR lpSubBlock, LPVOID *lplpBuffer, PUINT puLen);

// Dialog and process control
int MessageBoxA(HWND hWnd, LPCSTR lpText, LPCSTR lpCaption, UINT uType);
void PostQuitMessage(int nExitCode);

#define DLL_PROCESS_ATTACH   1
#define DLL_THREAD_ATTACH    2
#define DLL_THREAD_DETACH    3
#define DLL_PROCESS_DETACH   0

inline BOOL DisableThreadLibraryCalls(HMODULE /*hLibModule*/) { return TRUE; }

// Heap API emulation
#define HEAP_ZERO_MEMORY 0x00000008U
inline HANDLE GetProcessHeap(void) { static int s_heap = 1; return &s_heap; }
inline LPVOID HeapAlloc(HANDLE /*hHeap*/, DWORD dwFlags, size_t dwBytes) {
    return (dwFlags & HEAP_ZERO_MEMORY) ? std::calloc(1, dwBytes ? dwBytes : 1)
                                        : std::malloc(dwBytes ? dwBytes : 1);
}
inline LPVOID HeapReAlloc(HANDLE /*hHeap*/, DWORD dwFlags, LPVOID lpMem, size_t dwBytes) {
    LPVOID p = std::realloc(lpMem, dwBytes ? dwBytes : 1);
    (void)dwFlags;
    return p;
}
inline BOOL HeapFree(HANDLE /*hHeap*/, DWORD /*dwFlags*/, LPVOID lpMem) {
    std::free(lpMem);
    return TRUE;
}

// Module / dynamic library helpers
HMODULE LoadLibraryA(LPCSTR lpLibFileName);
BOOL FreeLibrary(HMODULE hLibModule);
FARPROC GetProcAddress(HMODULE hModule, LPCSTR lpProcName);
DWORD GetModuleFileNameA(HMODULE hModule, LPSTR lpFilename, DWORD nSize);
HMODULE GetModuleHandleA(LPCSTR lpModuleName);

// Synchronization & Threading
#ifndef INFINITE
#define INFINITE 0xFFFFFFFFU
#endif
#ifndef WAIT_OBJECT_0
#define WAIT_OBJECT_0 0x00000000U
#endif
#ifndef WAIT_TIMEOUT
#define WAIT_TIMEOUT  0x00000102U
#endif
#ifndef WAIT_FAILED
#define WAIT_FAILED   0xFFFFFFFFU
#endif
#ifndef THREAD_PRIORITY_HIGHEST
#define THREAD_PRIORITY_HIGHEST 2
#endif

typedef DWORD (WINAPI *LPTHREAD_START_ROUTINE)(LPVOID lpThreadParameter);

HANDLE CreateEventA(void* lpEventAttributes, BOOL bManualReset, BOOL bInitialState, LPCSTR lpName);
BOOL SetEvent(HANDLE hEvent);
BOOL ResetEvent(HANDLE hEvent);
DWORD WaitForSingleObject(HANDLE hHandle, DWORD dwMilliseconds);
DWORD WaitForMultipleObjects(DWORD nCount, const HANDLE* lpHandles, BOOL bWaitAll, DWORD dwMilliseconds);
HANDLE CreateThread(void* lpThreadAttributes, size_t dwStackSize, LPTHREAD_START_ROUTINE lpStartAddress,
                    LPVOID lpParameter, DWORD dwCreationFlags, LPDWORD lpThreadId);
BOOL SetThreadPriority(HANDLE hThread, int nPriority);
void Sleep(DWORD dwMilliseconds);
DWORD GetTickCount(void);
BOOL QueryPerformanceCounter(LARGE_INTEGER* lpPerformanceCount);
BOOL QueryPerformanceFrequency(LARGE_INTEGER* lpFrequency);
inline DWORD FormatMessageA(DWORD, LPCVOID, DWORD, DWORD, LPSTR lpBuffer, DWORD, void*) {
    if (lpBuffer) *lpBuffer = '\0';
    return 0;
}
inline HLOCAL LocalFree(HLOCAL hMem) { std::free(hMem); return nullptr; }
inline char* _strupr(char* s) {
    for (char* p = s; p && *p; ++p) {
        if (*p >= 'a' && *p <= 'z') *p = static_cast<char>(*p - 'a' + 'A');
    }
    return s;
}
inline char* _ultoa(unsigned long value, char* str, int radix) {
    if (!str) return nullptr;
    FlFormatUnsignedRadix(static_cast<uint64_t>(value), str, radix);
    return str;
}
inline char* _ltoa(long value, char* str, int radix) {
    if (!str) return nullptr;
    if (radix < 2 || radix > 36) radix = 10;
    if (radix == 10 && value < 0) {
        str[0] = '-';
        FlFormatUnsignedRadix(static_cast<uint64_t>(-(value + 1)) + 1ULL, str + 1, 10);
    } else {
        FlFormatUnsignedRadix(static_cast<uint64_t>(value), str, radix);
    }
    return str;
}
#ifndef _TRUNCATE
#define _TRUNCATE ((size_t)-1)
#endif
inline int _snprintf_s(char* buffer, size_t sizeOfBuffer, size_t count, const char* format, ...) {
    if (!buffer || sizeOfBuffer == 0) return -1;
    (void)count;
    va_list args;
    va_start(args, format);
    int r = std::vsnprintf(buffer, sizeOfBuffer, format, args);
    va_end(args);
    buffer[sizeOfBuffer - 1] = '\0';
    return r;
}
inline int sprintf_s(char* buffer, size_t sizeOfBuffer, const char* format, ...) {
    if (!buffer || sizeOfBuffer == 0) return -1;
    va_list args;
    va_start(args, format);
    int r = std::vsnprintf(buffer, sizeOfBuffer, format, args);
    va_end(args);
    buffer[sizeOfBuffer - 1] = '\0';
    return r;
}
inline int strncpy_s(char* dst, size_t dstsz, const char* src, size_t count) {
    if (!dst || dstsz == 0) return 22;
    if (!src) { dst[0] = '\0'; return 0; }
    size_t lim = dstsz - 1;
    if (count != _TRUNCATE && count < lim) lim = count;
    std::strncpy(dst, src, lim);
    dst[lim] = '\0';
    return 0;
}
inline int strcpy_s(char* dst, size_t dstsz, const char* src) {
    return strncpy_s(dst, dstsz, src, _TRUNCATE);
}
inline int _makepath_s(char* path, size_t sizeInBytes, const char* drive, const char* dir, const char* fname, const char* ext) {
    if (!path || sizeInBytes == 0) return 22;
    _makepath(path, drive, dir, fname, ext);
    path[sizeInBytes - 1] = '\0';
    return 0;
}
inline int fopen_s(FILE** pFile, const char* filename, const char* mode) {
    if (!pFile || !filename || !mode) return 22;
    *pFile = std::fopen(filename, mode);
    if (!*pFile) return errno ? errno : -1;
    return 0;
}
#ifndef sscanf_s
#define sscanf_s sscanf
#endif
inline int _vswprintf(wchar_t* buffer, const wchar_t* format, va_list argptr) {
    if (!buffer || !format) return -1;
    return std::vswprintf(buffer, 1024, format, argptr);
}
inline void _tzset(void) {
    tzset();
}
inline char* _strtime(char* timestr) {
    if (!timestr) return nullptr;
    std::time_t now = std::time(nullptr);
    struct tm tmbuf = {};
    localtime_r(&now, &tmbuf);
    std::snprintf(timestr, 9, "%02d:%02d:%02d", tmbuf.tm_hour, tmbuf.tm_min, tmbuf.tm_sec);
    return timestr;
}
inline char* _strdate(char* datestr) {
    if (!datestr) return nullptr;
    std::time_t now = std::time(nullptr);
    struct tm tmbuf = {};
    localtime_r(&now, &tmbuf);
    std::snprintf(datestr, 9, "%02d/%02d/%02d", tmbuf.tm_mon + 1, tmbuf.tm_mday, tmbuf.tm_year % 100);
    return datestr;
}

// GDI & Version stubs for TextRender
#ifndef TRANSPARENT
#define TRANSPARENT 1
#endif
#ifndef OPAQUE
#define OPAQUE 2
#endif
#ifndef TA_LEFT
#define TA_LEFT 0
#define TA_TOP  0
#endif
#ifndef RGB
#define RGB(r, g, b) ((DWORD)(((BYTE)(r) | ((WORD)((BYTE)(g)) << 8)) | (((DWORD)(BYTE)(b)) << 16)))
#endif
#ifndef ETO_OPAQUE
#define ETO_OPAQUE  0x0002
#endif
#ifndef ETO_CLIPPED
#define ETO_CLIPPED 0x0004
#endif
#ifndef IMAGE_BITMAP
#define IMAGE_BITMAP 0
#endif
#ifndef LR_LOADFROMFILE
#define LR_LOADFROMFILE     0x0010
#define LR_CREATEDIBSECTION 0x2000
#endif
#ifndef SRCCOPY
#define SRCCOPY 0x00CC0020
#endif
inline BOOL GetVersionExA(LPOSVERSIONINFOA lpVersionInfo) {
    if (!lpVersionInfo) return FALSE;
    lpVersionInfo->dwMajorVersion = 5;
    lpVersionInfo->dwMinorVersion = 1;
    lpVersionInfo->dwBuildNumber = 2600;
    lpVersionInfo->dwPlatformId = 2; // VER_PLATFORM_WIN32_NT
    return TRUE;
}
inline BOOL GetVersionExW(LPOSVERSIONINFOW lpVersionInfo) {
    if (!lpVersionInfo) return FALSE;
    lpVersionInfo->dwMajorVersion = 5;
    lpVersionInfo->dwMinorVersion = 1;
    lpVersionInfo->dwBuildNumber = 2600;
    lpVersionInfo->dwPlatformId = 2;
    return TRUE;
}
inline UINT GetCaretBlinkTime(void) { return 530; }
inline int lstrlenW(const wchar_t* s) {
    if (!s) return 0;
    int n = 0;
    while (s[n]) ++n;
    return n;
}
#ifdef __cplusplus
extern "C" {
#endif
HDC CreateCompatibleDC(HDC hdc);
BOOL DeleteDC(HDC hdc);
BOOL DeleteObject(HGDIOBJ obj);
HGDIOBJ SelectObject(HDC hdc, HGDIOBJ obj);
HFONT CreateFontIndirectA(const LOGFONTA* lplf);
BOOL GetTextMetricsA(HDC hdc, LPTEXTMETRICA lptm);
BOOL GetCharWidthW(HDC hdc, UINT first, UINT last, int* widths);
BOOL GetTextExtentPoint32W(HDC hdc, const wchar_t* str, int count, LPSIZE sz);
BOOL GetTextExtentPointW(HDC hdc, const wchar_t* str, int count, LPSIZE sz);
BOOL GetTextExtentPoint32A(HDC hdc, const char* str, int count, LPSIZE sz);
BOOL GetTextExtentExPointW(HDC hdc, const wchar_t* lpszStr, int cchString, int nMaxExtent,
                           int* lpnFit, int* alpDx, LPSIZE lpSize);
DWORD SetTextColor(HDC hdc, DWORD color);
DWORD SetBkColor(HDC hdc, DWORD color);
int SetBkMode(HDC hdc, int mode);
UINT SetTextAlign(HDC hdc, UINT align);
HBITMAP CreateCompatibleBitmap(HDC hdc, int cx, int cy);
HBRUSH CreateSolidBrush(DWORD color);
int FillRect(HDC hDC, const RECT* lprc, HBRUSH hbr);
BOOL ExtTextOutW(HDC hdc, int x, int y, UINT options, const RECT* lprc, const wchar_t* lpString, UINT c, const int* lpDx);
BOOL ExtTextOutA(HDC hdc, int x, int y, UINT options, const RECT* lprc, const char* lpString, UINT c, const int* lpDx);
int GetDIBits(HDC hdc, HBITMAP hbm, UINT start, UINT cLines, LPVOID lpvBits, LPBITMAPINFO lpbmi, UINT usage);
#ifdef __cplusplus
}
#endif
inline HBITMAP CreateBitmap(int, int, UINT, UINT, const void*) { static int s_bmp = 1; return &s_bmp; }
inline HANDLE LoadImageA(HINSTANCE, LPCSTR, UINT, int, int, UINT) { return nullptr; }
inline HDC GetDC(HWND) { static int s_dc = 1; return &s_dc; }
inline int ReleaseDC(HWND, HDC) { return 1; }
inline int GetObjectA(HANDLE, int cb, LPVOID pv) {
    if (pv && cb > 0) std::memset(pv, 0, static_cast<size_t>(cb));
    return cb;
}
inline BOOL BitBlt(HDC, int, int, int, int, HDC, int, int, DWORD) { return TRUE; }
inline int SelectClipRgn(HDC, HRGN) { return 1; }
inline BOOL OffsetRect(LPRECT lprc, int dx, int dy) {
    if (!lprc) return FALSE;
    lprc->left += dx; lprc->right += dx;
    lprc->top += dy; lprc->bottom += dy;
    return TRUE;
}
inline HRGN CreateRectRgn(int, int, int, int) { static int s_rgn = 1; return &s_rgn; }
inline HRGN CreateRectRgnIndirect(const RECT*) { static int s_rgn = 1; return &s_rgn; }
inline BOOL IsBadWritePtr(const void* lp, size_t) { return lp == nullptr; }
inline BOOL IsBadReadPtr(const void* lp, size_t) { return lp == nullptr; }
inline HCURSOR GetCursor(void) { return nullptr; }
inline HCURSOR SetCursor(HCURSOR h) { return h; }
inline int ShowCursor(BOOL bShow) {
    static int s_count = 0;
    s_count += (bShow ? 1 : -1);
    return s_count;
}
inline UINT GetDoubleClickTime(void) { return 500; }
inline BOOL ScreenToClient(HWND, LPPOINT) { return TRUE; }
inline BOOL ClientToScreen(HWND, LPPOINT) { return TRUE; }
typedef struct tagCURSORINFO {
    DWORD   cbSize;
    DWORD   flags;
    HCURSOR hCursor;
    POINT   ptScreenPos;
} CURSORINFO, *PCURSORINFO, *LPCURSORINFO;
inline BOOL GetCursorInfo(PCURSORINFO pci) {
    if (!pci) return FALSE;
    pci->flags = CURSOR_SHOWING;
    pci->hCursor = nullptr;
    pci->ptScreenPos.x = 640;
    pci->ptScreenPos.y = 360;
    return TRUE;
}
inline HWND GetForegroundWindow(void) { return reinterpret_cast<HWND>(static_cast<uintptr_t>(1)); }
inline HWND GetFocus(void) { return reinterpret_cast<HWND>(static_cast<uintptr_t>(1)); }
inline BOOL ShowWindow(HWND, int) { return TRUE; }
inline BOOL GetClientRect(HWND, LPRECT lpRect) {
    if (!lpRect) return FALSE;
    lpRect->left = 0; lpRect->top = 0; lpRect->right = 1280; lpRect->bottom = 720;
    return TRUE;
}
inline unsigned int _control87(unsigned int, unsigned int) { return 0; }
extern "C" {
short GetKeyState(int nVirtKey);
short GetAsyncKeyState(int nVirtKey);
BOOL PeekMessageA(LPMSG lpMsg, HWND hWnd, UINT wMsgFilterMin, UINT wMsgFilterMax, UINT wRemoveMsg);
BOOL GetMessageA(LPMSG lpMsg, HWND hWnd, UINT wMsgFilterMin, UINT wMsgFilterMax);
BOOL PostMessageA(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);
void FL_SetVirtualKeyState(int vk, bool down);
void FL_InjectKeyEvent(int vk, bool down);
void FL_ResetAllVirtualKeys(void);
void FL_SetTestFlightMode(int enabled);
int FL_IsTestFlightMode(void);
}
inline BOOL DestroyWindow(HWND) { PostQuitMessage(0); return TRUE; }
inline int _wcsicmp(const wchar_t* s1, const wchar_t* s2) {
    while (*s1 && *s2) {
        wchar_t c1 = *s1++, c2 = *s2++;
        if (c1 >= L'A' && c1 <= L'Z') c1 += (L'a' - L'A');
        if (c2 >= L'A' && c2 <= L'Z') c2 += (L'a' - L'A');
        if (c1 != c2) return (c1 < c2) ? -1 : 1;
    }
    return (*s1 == *s2) ? 0 : ((*s1 < *s2) ? -1 : 1);
}
inline wchar_t* _ltow(long value, wchar_t* str, int radix) {
    if (!str) return nullptr;
    if (radix == 16) std::swprintf(str, 32, L"%lx", value);
    else std::swprintf(str, 32, L"%ld", value);
    return str;
}
inline wchar_t* _itow(int value, wchar_t* str, int radix) {
    return _ltow(static_cast<long>(value), str, radix);
}
inline wchar_t* CharUpperW(wchar_t* s) {
    for (wchar_t* p = s; p && *p; ++p) {
        if (*p >= L'a' && *p <= L'z') *p -= (L'a' - L'A');
    }
    return s;
}
inline int _swprintf(wchar_t* buffer, const wchar_t* format, ...) {
    if (!buffer || !format) return -1;
    va_list args;
    va_start(args, format);
    int r = std::vswprintf(buffer, 1024, format, args);
    va_end(args);
    return r;
}
inline int MultiByteToWideChar(UINT, DWORD, LPCSTR lpMultiByteStr, int cbMultiByte, wchar_t* lpWideCharStr, int cchWideChar) {
    if (!lpMultiByteStr) return 0;
    int len = (cbMultiByte < 0) ? static_cast<int>(std::strlen(lpMultiByteStr)) + 1 : cbMultiByte;
    if (!lpWideCharStr || cchWideChar == 0) return len;
    int count = (len < cchWideChar) ? len : cchWideChar;
    for (int i = 0; i < count; ++i) lpWideCharStr[i] = static_cast<unsigned char>(lpMultiByteStr[i]);
    return count;
}
inline int WideCharToMultiByte(UINT, DWORD, const wchar_t* lpWideCharStr, int cchWideChar, LPSTR lpMultiByteStr, int cbMultiByte, LPCSTR, BOOL*) {
    if (!lpWideCharStr) return 0;
    int len = 0;
    if (cchWideChar < 0) {
        while (lpWideCharStr[len]) ++len;
        ++len;
    } else {
        len = cchWideChar;
    }
    if (!lpMultiByteStr || cbMultiByte == 0) return len;
    int count = (len < cbMultiByte) ? len : cbMultiByte;
    for (int i = 0; i < count; ++i) lpMultiByteStr[i] = static_cast<char>(lpWideCharStr[i] & 0xFF);
    return count;
}
inline BOOL StretchBlt(HDC, int, int, int, int, HDC, int, int, int, int, DWORD) { return TRUE; }
inline int GetClipRgn(HDC, HRGN) { return 0; }
inline int GetRgnBox(HRGN, LPRECT lprc) {
    if (lprc) { lprc->left = lprc->top = 0; lprc->right = 1280; lprc->bottom = 720; }
    return 2;
}
inline BOOL GetUserNameA(LPSTR lpBuffer, LPDWORD pcbBuffer) {
    if (lpBuffer && pcbBuffer && *pcbBuffer > 6) {
        std::strcpy(lpBuffer, "Switch");
        *pcbBuffer = 7;
        return TRUE;
    }
    return FALSE;
}
inline LONG RegOpenKeyExA(HKEY, LPCSTR, DWORD, DWORD, HKEY* phkResult) {
    if (phkResult) *phkResult = nullptr;
    return 2; // ERROR_FILE_NOT_FOUND
}
inline LONG RegOpenKeyA(HKEY hKey, LPCSTR lpSubKey, HKEY* phkResult) {
    return RegOpenKeyExA(hKey, lpSubKey, 0, KEY_READ, phkResult);
}
inline LONG RegCreateKeyExA(HKEY, LPCSTR, DWORD, LPSTR, DWORD, DWORD, void*, HKEY* phkResult, LPDWORD) {
    if (phkResult) *phkResult = nullptr;
    return 2;
}
inline LONG RegQueryValueExA(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD) { return 2; }
inline LONG RegSetValueExA(HKEY, LPCSTR, DWORD, DWORD, const BYTE*, DWORD) { return 2; }
inline LONG RegCloseKey(HKEY) { return ERROR_SUCCESS; }
inline LONG RegDeleteKeyA(HKEY, LPCSTR) { return ERROR_SUCCESS; }
inline BOOL TranslateMessage(const MSG*) { return FALSE; }
inline intptr_t DispatchMessageA(const MSG*) { return 0; }
inline DWORD MsgWaitForMultipleObjects(DWORD nCount, const HANDLE* pHandles, BOOL fWaitAll, DWORD dwMilliseconds, DWORD) {
    if (nCount == 0 || !pHandles) {
        Sleep(dwMilliseconds == INFINITE ? 1 : dwMilliseconds);
        return WAIT_TIMEOUT;
    }
    return WaitForMultipleObjects(nCount, pHandles, fWaitAll, dwMilliseconds);
}
inline BOOL FileTimeToLocalFileTime(const FILETIME* lpFileTime, LPFILETIME lpLocalFileTime) {
    if (lpFileTime && lpLocalFileTime) *lpLocalFileTime = *lpFileTime;
    return TRUE;
}
inline BOOL FileTimeToSystemTime(const FILETIME*, LPSYSTEMTIME lpSystemTime) {
    if (lpSystemTime) {
        std::memset(lpSystemTime, 0, sizeof(*lpSystemTime));
        lpSystemTime->wYear = 2003; lpSystemTime->wMonth = 1; lpSystemTime->wDay = 1;
    }
    return TRUE;
}
inline BOOL SystemTimeToFileTime(const SYSTEMTIME*, LPFILETIME lpFileTime) {
    if (lpFileTime) { lpFileTime->dwLowDateTime = 0; lpFileTime->dwHighDateTime = 0; }
    return TRUE;
}
inline int GetTimeFormatA(DWORD, DWORD, const SYSTEMTIME* st, LPCSTR, LPSTR lpTimeStr, int cchTime) {
    if (!lpTimeStr || cchTime <= 0) return 0;
    int h = st ? st->wHour : 0, m = st ? st->wMinute : 0, s = st ? st->wSecond : 0;
    return std::snprintf(lpTimeStr, static_cast<size_t>(cchTime), "%02d:%02d:%02d", h, m, s) + 1;
}
inline int GetDateFormatA(DWORD, DWORD, const SYSTEMTIME* st, LPCSTR, LPSTR lpDateStr, int cchDate) {
    if (!lpDateStr || cchDate <= 0) return 0;
    int y = st ? st->wYear : 2003, m = st ? st->wMonth : 1, d = st ? st->wDay : 1;
    return std::snprintf(lpDateStr, static_cast<size_t>(cchDate), "%04d-%02d-%02d", y, m, d) + 1;
}
inline HANDLE GetCurrentProcess(void) { return (HANDLE)(intptr_t)-1; }
inline DWORD GetCurrentProcessId(void) { return 1; }
inline DWORD GetCurrentThreadId(void) { return 1; }
inline int MessageBoxW(HWND, LPCWSTR, LPCWSTR, UINT) { return 1; }
inline void GlobalMemoryStatus(LPMEMORYSTATUS lpBuffer) {
    if (lpBuffer) {
        lpBuffer->dwLength = sizeof(*lpBuffer);
        lpBuffer->dwMemoryLoad = 25;
        lpBuffer->dwTotalPhys = 512ULL * 1024ULL * 1024ULL;
        lpBuffer->dwAvailPhys = 256ULL * 1024ULL * 1024ULL;
        lpBuffer->dwTotalPageFile = 512ULL * 1024ULL * 1024ULL;
        lpBuffer->dwAvailPageFile = 256ULL * 1024ULL * 1024ULL;
        lpBuffer->dwTotalVirtual = 2047ULL * 1024ULL * 1024ULL;
        lpBuffer->dwAvailVirtual = 1024ULL * 1024ULL * 1024ULL;
    }
}
inline BOOL SetWindowTextW(HWND, LPCWSTR) { return TRUE; }
inline HWND GetDlgItem(HWND, int) { return nullptr; }
inline BOOL EnableWindow(HWND, BOOL) { return TRUE; }
inline BOOL DuplicateHandle(HANDLE, HANDLE hSourceHandle, HANDLE, HANDLE* lpTargetHandle, DWORD, BOOL, DWORD) {
    if (lpTargetHandle) *lpTargetHandle = hSourceHandle;
    return TRUE;
}
inline BOOL ReleaseMutex(HANDLE) { return TRUE; }
typedef LONG (WINAPI *LPTOP_LEVEL_EXCEPTION_FILTER)(EXCEPTION_POINTERS*);
inline LPTOP_LEVEL_EXCEPTION_FILTER SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER) { return nullptr; }
inline unsigned int _clearfp(void) { return 0; }
inline unsigned int _controlfp(unsigned int, unsigned int) { return 0; }
inline BOOL SetCurrentDirectoryA(LPCSTR) { return TRUE; }
inline BOOL CreateProcessA(LPCSTR, LPSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCSTR, LPSTARTUPINFOA, LPPROCESS_INFORMATION) { return FALSE; }
inline LRESULT SendMessageA(HWND, UINT, WPARAM, LPARAM) { return 0; }
inline BOOL EndDialog(HWND, INT_PTR) { return TRUE; }
inline HWND GetDesktopWindow(void) { return nullptr; }
typedef LRESULT (CALLBACK *WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef struct tagWNDCLASSA {
    UINT      style;
    WNDPROC   lpfnWndProc;
    int       cbClsExtra;
    int       cbWndExtra;
    HINSTANCE hInstance;
    HICON     hIcon;
    HCURSOR   hCursor;
    HBRUSH    hbrBackground;
    LPCSTR    lpszMenuName;
    LPCSTR    lpszClassName;
} WNDCLASSA, *PWNDCLASSA, *LPWNDCLASSA;
typedef INT_PTR (CALLBACK *DLGPROC)(HWND, UINT, WPARAM, LPARAM);
inline INT_PTR DialogBoxParamA(HINSTANCE, LPCSTR, HWND, DLGPROC, LPARAM) { return 1; }
inline int GetKeyNameTextW(LONG, LPWSTR lpString, int cchSize) {
    if (lpString && cchSize > 0) lpString[0] = L'\0';
    return 0;
}
inline BOOL AdjustWindowRect(LPRECT, DWORD, BOOL) { return TRUE; }
inline BOOL AdjustWindowRectEx(LPRECT, DWORD, BOOL, DWORD) { return TRUE; }
inline HWND CreateWindowExA(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID) {
    return reinterpret_cast<HWND>(static_cast<uintptr_t>(1));
}
inline BOOL GetWindowRect(HWND, LPRECT lpRect) {
    if (lpRect) { lpRect->left = lpRect->top = 0; lpRect->right = 1280; lpRect->bottom = 720; }
    return TRUE;
}
inline BOOL SetWindowPos(HWND, HWND, int, int, int, int, UINT) { return TRUE; }
inline LONG GetWindowLongA(HWND, int) { return 0; }
inline LONG SetWindowLongA(HWND, int, LONG) { return 0; }
inline HMENU GetMenu(HWND) { return nullptr; }
inline BOOL InvalidateRect(HWND, const RECT*, BOOL) { return TRUE; }
inline DWORD GetTempPathA(DWORD nBufferLength, LPSTR lpBuffer) {
    const char* tmp = "/tmp/";
    if (lpBuffer && nBufferLength >= 6) { std::strcpy(lpBuffer, tmp); return 5; }
    return 0;
}
inline HANDLE CreateMutexA(LPSECURITY_ATTRIBUTES, BOOL, LPCSTR) {
    static int s_mtx = 1;
    return (HANDLE)&s_mtx;
}
inline HICON LoadIconA(HINSTANCE, LPCSTR) { return nullptr; }
inline HCURSOR LoadCursorA(HINSTANCE, LPCSTR) { return nullptr; }
inline void* GetStockObject(int) { static int s_obj = 1; return &s_obj; }
inline uint16_t RegisterClassA(const WNDCLASSA*) { return 1; }
inline LRESULT DefWindowProcA(HWND, UINT, WPARAM, LPARAM) { return 0; }
inline UINT MapVirtualKeyA(UINT uCode, UINT) { return uCode; }
inline int _memicmp(const void* buf1, const void* buf2, size_t count) {
    const auto* a = static_cast<const unsigned char*>(buf1);
    const auto* b = static_cast<const unsigned char*>(buf2);
    for (size_t i = 0; i < count; ++i) {
        int ca = (a[i] >= 'A' && a[i] <= 'Z') ? (a[i] + 32) : a[i];
        int cb = (b[i] >= 'A' && b[i] <= 'Z') ? (b[i] + 32) : b[i];
        if (ca != cb) return ca - cb;
    }
    return 0;
}
inline wchar_t* _ultow(unsigned long value, wchar_t* str, int radix) {
    return _ltow(static_cast<long>(value), str, radix);
}
inline int _wcsicoll(const wchar_t* s1, const wchar_t* s2) {
    while (*s1 && *s2) {
        wchar_t c1 = (*s1 >= L'A' && *s1 <= L'Z') ? (*s1 + 32) : *s1;
        wchar_t c2 = (*s2 >= L'A' && *s2 <= L'Z') ? (*s2 + 32) : *s2;
        if (c1 != c2) return (c1 < c2) ? -1 : 1;
        ++s1; ++s2;
    }
    return (*s1 == *s2) ? 0 : ((*s1 < *s2) ? -1 : 1);
}
HMODULE FL_LoadPeResourceModule(const char* lpLibFileName);
bool FL_FreePeResourceModule(HMODULE hMod);
HMODULE FL_RegisterStaticModule(const char* moduleName);
HMODULE FL_RegisterStaticModuleAlias(const char* aliasName, const char* targetModuleName);
void FL_RegisterStaticExport(const char* moduleName, const char* procName, FARPROC proc);
HRSRC FindResourceExA(HINSTANCE hModule, LPCSTR lpType, LPCSTR lpName, WORD wLanguage);
DWORD SizeofResource(HINSTANCE hModule, HRSRC hResInfo);
HGLOBAL LoadResource(HINSTANCE hModule, HRSRC hResInfo);
LPVOID LockResource(HGLOBAL hResData);
#ifndef _snwprintf
#define _snwprintf std::swprintf
#endif
DWORD timeGetTime(void);
HRESULT CoInitialize(LPVOID pvReserved);
void CoUninitialize(void);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
template <size_t N>
inline int sprintf_s(char (&buffer)[N], const char* format, ...) {
    va_list args;
    va_start(args, format);
    int r = std::vsnprintf(buffer, N, format, args);
    va_end(args);
    buffer[N - 1] = '\0';
    return r;
}
template <size_t N>
inline int strncpy_s(char (&dst)[N], const char* src, size_t count) {
    return strncpy_s(dst, N, src, count);
}
template <size_t N>
inline int strcpy_s(char (&dst)[N], const char* src) {
    return strcpy_s(dst, N, src);
}
#endif
