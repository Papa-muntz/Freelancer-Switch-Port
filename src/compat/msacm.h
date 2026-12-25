#pragma once

#include "windows.h"
#include "mmreg.h"
#include "mmsystem.h"

typedef void* HACMDRIVERID;
typedef void* HACMDRIVER;
typedef void* HACMSTREAM;
typedef HACMDRIVERID* LPHACMDRIVERID;
typedef HACMDRIVER* LPHACMDRIVER;
typedef HACMSTREAM* LPHACMSTREAM;

#define ACMDRIVERDETAILS_SHORTNAME_CHARS 32
#define ACMDRIVERDETAILS_LONGNAME_CHARS  128
#define ACMDRIVERDETAILS_COPYRIGHT_CHARS 80
#define ACMDRIVERDETAILS_LICENSING_CHARS 128
#define ACMDRIVERDETAILS_FEATURES_CHARS  512

#define ACM_FORMATSUGGESTF_WFORMATTAG    0x00010000L
#define ACM_FORMATSUGGESTF_NCHANNELS     0x00020000L
#define ACM_FORMATSUGGESTF_NSAMPLESPERSEC 0x00040000L
#define ACM_FORMATSUGGESTF_WBITSPERSAMPLE 0x00080000L

#define ACM_STREAMOPENF_QUERY            0x00000001L
#define ACM_STREAMOPENF_ASYNC            0x00000002L
#define ACM_STREAMOPENF_NONREALTIME      0x00000004L

#define ACM_STREAMSIZEF_SOURCE           0x00000000L
#define ACM_STREAMSIZEF_DESTINATION      0x00000001L

#define ACM_STREAMCONVERTF_BLOCKALIGN    0x00000004L
#define ACM_STREAMCONVERTF_START         0x00000010L
#define ACM_STREAMCONVERTF_END           0x00000020L

#define ACMERR_BASE          (512)
#define ACMERR_NOTPOSSIBLE   (ACMERR_BASE + 0)
#define ACMERR_BUSY          (ACMERR_BASE + 1)
#define ACMERR_UNPREPARED    (ACMERR_BASE + 2)
#define ACMERR_CANCELED      (ACMERR_BASE + 3)

typedef struct tACMDRIVERDETAILSA {
    DWORD  cbStruct;
    FOURCC fccType;
    FOURCC fccComp;
    WORD   wMid;
    WORD   wPid;
    DWORD  vdwACM;
    DWORD  vdwDriver;
    DWORD  fdwSupport;
    DWORD  cFormatTags;
    DWORD  cFilterTags;
    HICON  hicon;
    char   szShortName[ACMDRIVERDETAILS_SHORTNAME_CHARS];
    char   szLongName[ACMDRIVERDETAILS_LONGNAME_CHARS];
    char   szCopyright[ACMDRIVERDETAILS_COPYRIGHT_CHARS];
    char   szLicensing[ACMDRIVERDETAILS_LICENSING_CHARS];
    char   szFeatures[ACMDRIVERDETAILS_FEATURES_CHARS];
} ACMDRIVERDETAILSA, *LPACMDRIVERDETAILSA;

typedef ACMDRIVERDETAILSA ACMDRIVERDETAILS;
typedef LPACMDRIVERDETAILSA LPACMDRIVERDETAILS;

typedef struct tACMSTREAMHEADER {
    DWORD     cbStruct;
    DWORD     fdwStatus;
    DWORD_PTR dwUser;
    LPBYTE    pbSrc;
    DWORD     cbSrcLength;
    DWORD     cbSrcLengthUsed;
    DWORD_PTR dwSrcUser;
    LPBYTE    pbDst;
    DWORD     cbDstLength;
    DWORD     cbDstLengthUsed;
    DWORD_PTR dwDstUser;
    DWORD     dwReservedDriver[10];
} ACMSTREAMHEADER, *LPACMSTREAMHEADER;

typedef BOOL (CALLBACK *ACMDRIVERENUMCB)(
    HACMDRIVERID hadid,
    DWORD_PTR dwInstance,
    DWORD fdwSupport);

#ifdef __cplusplus
extern "C" {
#endif

MMRESULT acmDriverEnum(ACMDRIVERENUMCB fnCallback, DWORD_PTR dwInstance, DWORD fdwEnum);
MMRESULT acmDriverDetailsA(HACMDRIVERID hadid, LPACMDRIVERDETAILSA padd, DWORD fdwDetails);
MMRESULT acmDriverOpen(LPHACMDRIVER phad, HACMDRIVERID hadid, DWORD fdwOpen);
MMRESULT acmDriverClose(HACMDRIVER had, DWORD fdwClose);

MMRESULT acmFormatSuggest(HACMDRIVER had, LPWAVEFORMATEX pwfxSrc, LPWAVEFORMATEX pwfxDst,
                          DWORD cbwfxDst, DWORD fdwSuggest);

MMRESULT acmStreamOpen(LPHACMSTREAM phas, HACMDRIVER had, LPWAVEFORMATEX pwfxSrc,
                       LPWAVEFORMATEX pwfxDst, void* pwfltr, DWORD_PTR dwCallback,
                       DWORD_PTR dwInstance, DWORD fdwOpen);
MMRESULT acmStreamClose(HACMSTREAM has, DWORD fdwClose);
MMRESULT acmStreamSize(HACMSTREAM has, DWORD cbInput, LPDWORD pdwOutputBytes, DWORD fdwSize);
MMRESULT acmStreamPrepareHeader(HACMSTREAM has, LPACMSTREAMHEADER pash, DWORD fdwPrepare);
MMRESULT acmStreamUnprepareHeader(HACMSTREAM has, LPACMSTREAMHEADER pash, DWORD fdwUnprepare);
MMRESULT acmStreamConvert(HACMSTREAM has, LPACMSTREAMHEADER pash, DWORD fdwConvert);

#ifdef __cplusplus
}
#endif
