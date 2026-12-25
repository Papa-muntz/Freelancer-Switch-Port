#include "dacom.h"
#include "thorn_iface.h"

#include <cassert>
#include <cmath>
#include <cstdio>

extern "C" {
void Init_dacom();
void Init_x86math();
void Init_readfile();
void Init_thorn();
}

int main() {
    std::printf("=== Freelancer Native Port: Thorn (Lua 3.2 / Curves / Scene) Test ===\n");

    Init_dacom();
    Init_x86math();
    Init_readfile();
    Init_thorn();

    ICOManager* mgr = DACOM_Acquire();
    assert(mgr != nullptr);

    // 1. Test LinearPCurve creation & evaluation
    IParamCurve* curve = nullptr;
    FAGGDESC14 curveDesc{sizeof(FAGGDESC14), "LinearPCurve", nullptr, nullptr, 0};
    GENRESULT gr = mgr->CreateInstance(reinterpret_cast<AGGDESC*>(&curveDesc), reinterpret_cast<void**>(&curve));
    assert(gr == GR_OK && curve != nullptr);

    curve->AddKey(0.0f, 10.0f, 0.0f, 0.0f);
    curve->AddKey(1.0f, 20.0f, 0.0f, 0.0f);
    float val = curve->Evaluate(0.5f);
    assert(std::fabs(val - 15.0f) < 1e-4f);
    std::printf("[PASS] LinearPCurve(0.5) == %.2f (expected 15.00)\n", val);
    curve->Release();

    // 2. Test CatmullRomPCurve creation & evaluation
    IParamCurve* crCurve = nullptr;
    FAGGDESC14 crDesc{sizeof(FAGGDESC14), "CatmullRomPCurve", nullptr, nullptr, 0};
    gr = mgr->CreateInstance(reinterpret_cast<AGGDESC*>(&crDesc), reinterpret_cast<void**>(&crCurve));
    assert(gr == GR_OK && crCurve != nullptr);
    crCurve->AddKey(0.0f, 0.0f, 0.0f, 0.0f);
    crCurve->AddKey(1.0f, 100.0f, 0.0f, 0.0f);
    float crVal = crCurve->Evaluate(0.5f);
    assert(std::fabs(crVal - 50.0f) < 1.0f);
    std::printf("[PASS] CatmullRomPCurve(0.5) == %.2f\n", crVal);
    crCurve->Release();

    // 3. Test IScriptEngine creation
    IDAComponent* scriptEngine = nullptr;
    FAGGDESC14 scriptDesc{sizeof(FAGGDESC14), "IScriptEngine", nullptr, nullptr, 0};
    gr = mgr->CreateInstance(reinterpret_cast<AGGDESC*>(&scriptDesc), reinterpret_cast<void**>(&scriptEngine));
    assert(gr == GR_OK && scriptEngine != nullptr);
    std::printf("[PASS] IScriptEngine created via DACOM\n");
    scriptEngine->Release();

    std::printf("=== All Thorn tests PASSED ===\n");
    return 0;
}
