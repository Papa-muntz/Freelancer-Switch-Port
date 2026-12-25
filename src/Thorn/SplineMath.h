// Freelancer Decomp: a reimplementation of the Freelancer (2003) game client and engine,
// faithful to the behaviour of the original game.
// This file was reconstructed by reverse engineering the binaries of Freelancer 1.1,
// developed by Digital Anvil.
// Author: Giperion.

#pragma once

#include <cmath>

namespace ThornSplineMath
{
    inline void Scale(float* Dst, const float* Src, float Factor)
    {
        Dst[0] = Src[0] * Factor;
        Dst[1] = Src[1] * Factor;
        Dst[2] = Src[2] * Factor;
    }

    inline void Add(float* Dst, const float* A, const float* B)
    {
        Dst[0] = A[0] + B[0];
        Dst[1] = A[1] + B[1];
        Dst[2] = A[2] + B[2];
    }

    inline void SubtractVector(float* Dst, const float* A, const float* B)
    {
        Dst[0] = A[0] - B[0];
        Dst[1] = A[1] - B[1];
        Dst[2] = A[2] - B[2];
    }

    inline void DoubleStored(float* Dst, const float* Src)
    {
        Dst[0] = Src[0] + Src[0];
        Dst[1] = Src[1] + Src[1];
        Dst[2] = Src[2] + Src[2];
    }

    inline void Subtract(float* Dst, const float* A, const float* B)
    {
        SubtractVector(Dst, A, B);
    }

    inline void AddStored(float* Dst, const float* A, const float* B)
    {
        Add(Dst, A, B);
    }

    inline void Negate(float* Dst, const float* Src)
    {
        Dst[0] = -Src[0];
        Dst[1] = -Src[1];
        Dst[2] = -Src[2];
    }

    inline void ScaleStored(float* Dst, const float* Src, float Factor)
    {
        Scale(Dst, Src, Factor);
    }

    inline void NegateStored(float* Dst, const float* Src)
    {
        Negate(Dst, Src);
    }

    inline void CatmullRom3D(const float* P0, const float* P1, const float* P2,
                             const float* P3, float U, float* ResultVector)
    {
        const double U2 = static_cast<double>(U) * U;
        const double U3 = U2 * U;
        for (int i = 0; i < 3; ++i)
        {
            const double p0 = P0[i], p1 = P1[i], p2 = P2[i], p3 = P3[i];
            const double val = 0.5 * ((2.0 * p1) +
                                      (-p0 + p2) * U +
                                      (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * U2 +
                                      (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * U3);
            ResultVector[i] = static_cast<float>(val);
        }
    }

    inline float SampleParameter(int Index, float Step)
    {
        return static_cast<float>(static_cast<unsigned int>(Index)) * Step;
    }

    inline void Lerp3D(const float* A, const float* B, float Fraction, float* ResultVector)
    {
        ResultVector[0] = A[0] + (B[0] - A[0]) * Fraction;
        ResultVector[1] = A[1] + (B[1] - A[1]) * Fraction;
        ResultVector[2] = A[2] + (B[2] - A[2]) * Fraction;
    }

    inline void CatmullRomTangent3D(const float* P0, const float* P1, const float* P2,
                                    const float* P3, float U, float* ResultVector)
    {
        const double U2 = static_cast<double>(U) * U;
        double out[3];
        for (int i = 0; i < 3; ++i)
        {
            const double p0 = P0[i], p1 = P1[i], p2 = P2[i], p3 = P3[i];
            out[i] = 0.5 * ((-p0 + p2) +
                            2.0 * (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * U +
                            3.0 * (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * U2);
        }
        const double len = std::sqrt(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);
        const double inv = (len > 0.0) ? (1.0 / len) : 0.0;
        ResultVector[0] = static_cast<float>(out[0] * inv);
        ResultVector[1] = static_cast<float>(out[1] * inv);
        ResultVector[2] = static_cast<float>(out[2] * inv);
    }
}
