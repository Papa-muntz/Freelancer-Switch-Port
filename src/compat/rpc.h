#pragma once

#include "windows.h"

typedef GUID UUID;
typedef long RPC_STATUS;

#ifndef RPC_S_OK
#define RPC_S_OK 0
#endif

inline RPC_STATUS UuidCreate(UUID* Uuid) {
    if (!Uuid) return 1;
    Uuid->Data1 = 0x464C3031u;
    Uuid->Data2 = 0x5357;
    Uuid->Data3 = 0x4954;
    for (int i = 0; i < 8; ++i) Uuid->Data4[i] = static_cast<uint8_t>(0x10 + i);
    return RPC_S_OK;
}
