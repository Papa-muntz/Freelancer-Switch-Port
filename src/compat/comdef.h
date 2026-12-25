#pragma once

#include "objbase.h"

class _bstr_t {
public:
    _bstr_t() = default;
    _bstr_t(const char* s) {
        if (s) {
            size_t len = std::strlen(s);
            bstr_ = SysAllocStringByteLen(s, static_cast<UINT>(len));
        }
    }
    _bstr_t(BSTR b, bool copy = true) {
        if (b && copy) {
            bstr_ = SysAllocStringByteLen(reinterpret_cast<const char*>(b), SysStringByteLen(b));
        } else {
            bstr_ = b;
        }
    }
    ~_bstr_t() {
        if (bstr_) SysFreeString(bstr_);
    }
    operator BSTR() const { return bstr_; }
    BSTR copy() const {
        if (!bstr_) return nullptr;
        return SysAllocStringByteLen(reinterpret_cast<const char*>(bstr_), SysStringByteLen(bstr_));
    }
private:
    BSTR bstr_ = nullptr;
};

inline void _com_issue_error(HRESULT) {}
