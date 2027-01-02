#pragma once

#include "d3d8.h"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace rpsdl {

// Decoded 2D image in RGBA8 (4 bytes per pixel, top-down).
struct DecodedImage {
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<uint8_t> rgba;
};

// Decoded DDS cubemap (6 square faces in D3D order: +X, -X, +Y, -Y, +Z, -Z), RGBA8.
struct DecodedCubemap {
    uint32_t size = 0;
    std::vector<uint8_t> faces[6];
};

// Inspects TGA or DDS image in memory and fills D3DXIMAGE_INFO.
// Returns true if recognized and valid.
bool InspectImageFromMemory(const void* data, size_t size, D3DXIMAGE_INFO* outInfo);

// Decodes TGA or uncompressed/DXT1/DXT3/DXT5 DDS image in memory to RGBA8.
bool DecodeImageFromMemory(const void* data, size_t size, DecodedImage* outImage, D3DXIMAGE_INFO* outInfo = nullptr);

// Decodes a 6-face DDS cubemap (mip 0 of each face) in memory to RGBA8.
bool DecodeDdsCubemap(const void* data, size_t size, DecodedCubemap* outCube, D3DXIMAGE_INFO* outInfo = nullptr);

// Converts Freelancer / D3D8 pixel format data (A8R8G8B8, X8R8G8B8, R5G6B5, A1R5G5B5, A4R4G4B4, DXT1/3/5)
// into RGBA8 for OpenGL upload.
bool ConvertPixelsToRgba8(uint32_t d3dFormatOrFlFormat,
                          uint32_t width,
                          uint32_t height,
                          uint32_t srcPitch,
                          const void* srcPixels,
                          std::vector<uint8_t>* outRgba,
                          const void* srcPaletteRgb24 = nullptr);

uint32_t BytesPerPixelForFormat(uint32_t d3dFormatOrFlFormat);

} // namespace rpsdl
