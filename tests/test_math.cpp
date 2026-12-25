#include <iostream>
#include <cassert>
#include <cmath>
#include "dacom.h"
#include "x86math.h"

extern "C" void Init_x86math();

int main() {
    std::cout << "=== Freelancer Native Port: Math & DACOM Test ===" << std::endl;

    // 1. Acquire DACOM Manager
    ICOManager* dacom = DACOM_Acquire();
    assert(dacom != nullptr);
    std::cout << "[PASS] DACOM Manager acquired successfully" << std::endl;

    // 2. Register x86math component statically
    Init_x86math();
    std::cout << "[PASS] x86math component registered" << std::endl;

    // 3. Query I3DMathEngine interface via DACOM
    FMathDesc desc = {sizeof(FMathDesc), "3DMathEngine", "x86"};
    void* instance = nullptr;
    GENRESULT res = dacom->CreateInstance(reinterpret_cast<AGGDESC*>(&desc), &instance);
    assert(res == GR_OK && instance != nullptr);
    I3DMathEngine* math = static_cast<I3DMathEngine*>(instance);
    std::cout << "[PASS] I3DMathEngine instance created via DACOM" << std::endl;

    // 4. Test Matrix Identity & Vector Rotation
    FMatrix identity = {};
    identity.D[0][0] = 1.0f;
    identity.D[1][1] = 1.0f;
    identity.D[2][2] = 1.0f;

    FVector vec = {10.0f, 20.0f, 30.0f};
    FVector outVec = {};
    math->TransformMatrix(outVec, identity, vec);

    assert(std::abs(outVec.X - 10.0f) < 1e-4f);
    assert(std::abs(outVec.Y - 20.0f) < 1e-4f);
    assert(std::abs(outVec.Z - 30.0f) < 1e-4f);
    std::cout << "[PASS] Matrix-Vector transformation verified (" 
              << outVec.X << ", " << outVec.Y << ", " << outVec.Z << ")" << std::endl;

    // 5. Test Quaternion from Identity Matrix
    FQuaternion quat = {};
    math->MatrixToQuaternion(quat, identity);
    std::cout << "[PASS] MatrixToQuaternion identity result: W=" 
              << quat.W << " X=" << quat.X << " Y=" << quat.Y << " Z=" << quat.Z << std::endl;
    assert(std::abs(quat.W - 1.0f) < 1e-4f);
    assert(std::abs(quat.X) < 1e-4f);
    assert(std::abs(quat.Y) < 1e-4f);
    assert(std::abs(quat.Z) < 1e-4f);

    // 6. Test Quaternion back to Matrix
    FMatrix outMat = {};
    math->QuaternionToMatrix(outMat, quat);
    assert(std::abs(outMat.D[0][0] - 1.0f) < 1e-4f);
    assert(std::abs(outMat.D[1][1] - 1.0f) < 1e-4f);
    assert(std::abs(outMat.D[2][2] - 1.0f) < 1e-4f);
    std::cout << "[PASS] QuaternionToMatrix reconstruction verified" << std::endl;

    // 7. Test Affine Transform (Rotation + Translation)
    FTransform xform = {};
    xform.Rotation = identity;
    xform.Translation = {5.0f, -10.0f, 15.0f};

    FVector xformOut = {};
    math->TransformXform(xformOut, xform, vec);
    assert(std::abs(xformOut.X - 15.0f) < 1e-4f);
    assert(std::abs(xformOut.Y - 10.0f) < 1e-4f);
    assert(std::abs(xformOut.Z - 45.0f) < 1e-4f);
    std::cout << "[PASS] Affine TransformXform verified (" 
              << xformOut.X << ", " << xformOut.Y << ", " << xformOut.Z << ")" << std::endl;

    math->Release();

    std::cout << ">>> ALL TESTS PASSED SUCCESSFULLY! <<<" << std::endl;
    return 0;
}
