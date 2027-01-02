#include "TexDecode.h"

#include <algorithm>
#include <cstring>

namespace rpsdl {

namespace {

constexpr uint32_t kFourCcDds  = 0x20534444u; // "DDS "
constexpr uint32_t kFourCcDxt1 = 0x31545844u; // "DXT1"
constexpr uint32_t kFourCcDxt2 = 0x32545844u; // "DXT2"
constexpr uint32_t kFourCcDxt3 = 0x33545844u; // "DXT3"
constexpr uint32_t kFourCcDxt4 = 0x34545844u; // "DXT4"
constexpr uint32_t kFourCcDxt5 = 0x35545844u; // "DXT5"

// D3D8 format constants (subset used by Freelancer)
constexpr uint32_t kD3dFmtR8G8B8   = 20;
constexpr uint32_t kD3dFmtA8R8G8B8 = 21;
constexpr uint32_t kD3dFmtX8R8G8B8 = 22;
constexpr uint32_t kD3dFmtR5G6B5   = 23;
constexpr uint32_t kD3dFmtX1R5G5B5 = 24;
constexpr uint32_t kD3dFmtA1R5G5B5 = 25;
constexpr uint32_t kD3dFmtA4R4G4B4 = 26;
constexpr uint32_t kD3dFmtA8       = 28;
constexpr uint32_t kD3dFmtP8       = 41;
constexpr uint32_t kD3dFmtL8       = 50;
constexpr uint32_t kD3dFmtA8L8     = 51;

uint32_t NormalizeFlOrD3dFormat(uint32_t fmt) {
    // Retail Freelancer PixelFormat IDs (DAT_00615e70 / ximage kFormatIds / Shading TextureLibrary):
    switch (fmt) {
    case 1:  return kD3dFmtP8;       // 8-bit paletted
    case 2:  return kD3dFmtR8G8B8;   // 24-bit BGR
    case 3:  return kD3dFmtR5G6B5;   // 16-bit 5:6:5
    case 4:  return kD3dFmtX1R5G5B5; // 16-bit X:5:5:5
    case 5:  return kD3dFmtA4R4G4B4; // 16-bit 4:4:4:4
    case 6:  return kD3dFmtA1R5G5B5; // 16-bit 1:5:5:5 (used by FontAtlas)
    case 7:  return kD3dFmtA8R8G8B8; // 32-bit BGRA
    case 8:  return kD3dFmtX8R8G8B8; // 32-bit BGRX
    case 10: return kFourCcDxt1;
    case 11: return kFourCcDxt2;
    case 12: return kFourCcDxt3;
    case 13: return kFourCcDxt4;
    case 14: return kFourCcDxt5;
    default: return fmt;
    }
}

inline uint16_t ReadU16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

inline uint32_t ReadU32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

inline void UnpackRgb565(uint16_t c, uint8_t& r, uint8_t& g, uint8_t& b) {
    uint8_t r5 = static_cast<uint8_t>((c >> 11) & 0x1F);
    uint8_t g6 = static_cast<uint8_t>((c >> 5) & 0x3F);
    uint8_t b5 = static_cast<uint8_t>(c & 0x1F);
    r = static_cast<uint8_t>((r5 << 3) | (r5 >> 2));
    g = static_cast<uint8_t>((g6 << 2) | (g6 >> 4));
    b = static_cast<uint8_t>((b5 << 3) | (b5 >> 2));
}

void DecodeDxtColorBlock(const uint8_t* block, uint8_t colors[4][4], bool allowTransparent) {
    uint16_t c0 = ReadU16(block);
    uint16_t c1 = ReadU16(block + 2);
    UnpackRgb565(c0, colors[0][0], colors[0][1], colors[0][2]);
    colors[0][3] = 255;
    UnpackRgb565(c1, colors[1][0], colors[1][1], colors[1][2]);
    colors[1][3] = 255;

    if (!allowTransparent || c0 > c1) {
        for (int i = 0; i < 3; ++i) {
            colors[2][i] = static_cast<uint8_t>((2 * colors[0][i] + colors[1][i]) / 3);
            colors[3][i] = static_cast<uint8_t>((colors[0][i] + 2 * colors[1][i]) / 3);
        }
        colors[2][3] = 255;
        colors[3][3] = 255;
    } else {
        for (int i = 0; i < 3; ++i) {
            colors[2][i] = static_cast<uint8_t>((colors[0][i] + colors[1][i]) / 2);
            colors[3][i] = 0;
        }
        colors[2][3] = 255;
        colors[3][3] = 0;
    }
}

// AGENT-NOTE: Software DXT1/3/5 & 16-bit decoder; keep as fallback when Tegra X1 GL_EXT_texture_compression_s3tc is unavailable.
// TODO(T-017): Use compressed texture upload path in RPSDL where supported to avoid 4x-8x RGBA expansion (see docs/ROADMAP.md).
void DecodeDxt1(uint32_t width, uint32_t height, const uint8_t* src, uint8_t* dstRgba) {
    const uint32_t bw = (width + 3) / 4;
    const uint32_t bh = (height + 3) / 4;
    for (uint32_t by = 0; by < bh; ++by) {
        for (uint32_t bx = 0; bx < bw; ++bx) {
            const uint8_t* block = src + (by * bw + bx) * 8;
            uint8_t colors[4][4];
            DecodeDxtColorBlock(block, colors, true);
            uint32_t indices = ReadU32(block + 4);
            for (uint32_t py = 0; py < 4; ++py) {
                uint32_t y = by * 4 + py;
                if (y >= height) continue;
                for (uint32_t px = 0; px < 4; ++px) {
                    uint32_t x = bx * 4 + px;
                    if (x >= width) continue;
                    uint32_t idx = (indices >> (2 * (py * 4 + px))) & 0x3;
                    uint8_t* dst = dstRgba + (y * width + x) * 4;
                    dst[0] = colors[idx][0];
                    dst[1] = colors[idx][1];
                    dst[2] = colors[idx][2];
                    dst[3] = colors[idx][3];
                }
            }
        }
    }
}

void DecodeDxt3(uint32_t width, uint32_t height, const uint8_t* src, uint8_t* dstRgba) {
    const uint32_t bw = (width + 3) / 4;
    const uint32_t bh = (height + 3) / 4;
    for (uint32_t by = 0; by < bh; ++by) {
        for (uint32_t bx = 0; bx < bw; ++bx) {
            const uint8_t* block = src + (by * bw + bx) * 16;
            uint8_t colors[4][4];
            DecodeDxtColorBlock(block + 8, colors, false);
            uint32_t indices = ReadU32(block + 12);
            for (uint32_t py = 0; py < 4; ++py) {
                uint32_t y = by * 4 + py;
                if (y >= height) continue;
                uint16_t aRow = ReadU16(block + py * 2);
                for (uint32_t px = 0; px < 4; ++px) {
                    uint32_t x = bx * 4 + px;
                    if (x >= width) continue;
                    uint32_t idx = (indices >> (2 * (py * 4 + px))) & 0x3;
                    uint8_t a4 = static_cast<uint8_t>((aRow >> (px * 4)) & 0xF);
                    uint8_t* dst = dstRgba + (y * width + x) * 4;
                    dst[0] = colors[idx][0];
                    dst[1] = colors[idx][1];
                    dst[2] = colors[idx][2];
                    dst[3] = static_cast<uint8_t>((a4 << 4) | a4);
                }
            }
        }
    }
}

void DecodeDxt5(uint32_t width, uint32_t height, const uint8_t* src, uint8_t* dstRgba) {
    const uint32_t bw = (width + 3) / 4;
    const uint32_t bh = (height + 3) / 4;
    for (uint32_t by = 0; by < bh; ++by) {
        for (uint32_t bx = 0; bx < bw; ++bx) {
            const uint8_t* block = src + (by * bw + bx) * 16;
            uint8_t alphas[8];
            alphas[0] = block[0];
            alphas[1] = block[1];
            if (alphas[0] > alphas[1]) {
                for (int i = 0; i < 6; ++i)
                    alphas[2 + i] = static_cast<uint8_t>(((6 - i) * alphas[0] + (1 + i) * alphas[1]) / 7);
            } else {
                for (int i = 0; i < 4; ++i)
                    alphas[2 + i] = static_cast<uint8_t>(((4 - i) * alphas[0] + (1 + i) * alphas[1]) / 5);
                alphas[6] = 0;
                alphas[7] = 255;
            }
            uint64_t aBits = 0;
            for (int i = 0; i < 6; ++i)
                aBits |= (static_cast<uint64_t>(block[2 + i]) << (8 * i));

            uint8_t colors[4][4];
            DecodeDxtColorBlock(block + 8, colors, false);
            uint32_t indices = ReadU32(block + 12);
            for (uint32_t py = 0; py < 4; ++py) {
                uint32_t y = by * 4 + py;
                if (y >= height) continue;
                for (uint32_t px = 0; px < 4; ++px) {
                    uint32_t x = bx * 4 + px;
                    if (x >= width) continue;
                    uint32_t pIdx = py * 4 + px;
                    uint32_t cIdx = (indices >> (2 * pIdx)) & 0x3;
                    uint32_t aIdx = static_cast<uint32_t>((aBits >> (3 * pIdx)) & 0x7);
                    uint8_t* dst = dstRgba + (y * width + x) * 4;
                    dst[0] = colors[cIdx][0];
                    dst[1] = colors[cIdx][1];
                    dst[2] = colors[cIdx][2];
                    dst[3] = alphas[aIdx];
                }
            }
        }
    }
}

bool IsDds(const uint8_t* bytes, size_t size) {
    return size >= 128 && ReadU32(bytes) == kFourCcDds && ReadU32(bytes + 4) == 124;
}

bool InspectDds(const uint8_t* bytes, size_t size, D3DXIMAGE_INFO* outInfo) {
    if (!IsDds(bytes, size)) return false;
    uint32_t height = ReadU32(bytes + 12);
    uint32_t width = ReadU32(bytes + 16);
    uint32_t mips = ReadU32(bytes + 28);
    if (mips == 0) mips = 1;
    uint32_t pfFlags = ReadU32(bytes + 80);
    uint32_t fourCc = ReadU32(bytes + 84);
    uint32_t rgbBitCount = ReadU32(bytes + 88);

    D3DFORMAT fmt = kD3dFmtA8R8G8B8;
    if (pfFlags & 0x4) { // DDPF_FOURCC
        fmt = fourCc;
    } else if (rgbBitCount == 32) {
        fmt = (pfFlags & 0x1) ? kD3dFmtA8R8G8B8 : kD3dFmtX8R8G8B8;
    } else if (rgbBitCount == 24) {
        fmt = kD3dFmtR8G8B8;
    } else if (rgbBitCount == 16) {
        uint32_t rMask = ReadU32(bytes + 92);
        uint32_t aMask = ReadU32(bytes + 104);
        if (aMask == 0xF000) fmt = kD3dFmtA4R4G4B4;
        else if (aMask == 0x8000) fmt = kD3dFmtA1R5G5B5;
        else if (rMask == 0xF800) fmt = kD3dFmtR5G6B5;
        else fmt = kD3dFmtX1R5G5B5;
    }

    if (outInfo) {
        std::memset(outInfo, 0, sizeof(*outInfo));
        outInfo->Width = width;
        outInfo->Height = height;
        outInfo->Depth = 1;
        outInfo->MipLevels = mips;
        outInfo->Format = fmt;
        outInfo->ResourceType = 3; // D3DRTYPE_TEXTURE
        outInfo->ImageFileFormat = D3DXIFF_DDS;
    }
    return width > 0 && height > 0;
}

bool InspectTga(const uint8_t* bytes, size_t size, D3DXIMAGE_INFO* outInfo) {
    if (size < 18) return false;
    uint8_t colorMapType = bytes[1];
    uint8_t imageType = bytes[2];
    if (colorMapType > 1) return false;
    if (imageType != 1 && imageType != 2 && imageType != 3 &&
        imageType != 9 && imageType != 10 && imageType != 11) {
        return false;
    }
    uint16_t width = ReadU16(bytes + 12);
    uint16_t height = ReadU16(bytes + 14);
    uint8_t bpp = bytes[16];
    if (width == 0 || height == 0) return false;
    if (bpp != 8 && bpp != 16 && bpp != 24 && bpp != 32) return false;

    if (outInfo) {
        std::memset(outInfo, 0, sizeof(*outInfo));
        outInfo->Width = width;
        outInfo->Height = height;
        outInfo->Depth = 1;
        outInfo->MipLevels = 1;
        outInfo->Format = (bpp == 32) ? kD3dFmtA8R8G8B8 : (bpp == 16 ? kD3dFmtA1R5G5B5 : kD3dFmtR8G8B8);
        outInfo->ResourceType = 3;
        outInfo->ImageFileFormat = 2; // TGA
    }
    return true;
}

bool DecodeTga(const uint8_t* bytes, size_t size, DecodedImage* outImage, D3DXIMAGE_INFO* outInfo) {
    if (!InspectTga(bytes, size, outInfo)) return false;

    const uint8_t idLen = bytes[0];
    const uint8_t colorMapType = bytes[1];
    const uint8_t imageType = bytes[2];
    const uint16_t cmLength = ReadU16(bytes + 5);
    const uint8_t cmBpp = bytes[7];
    const uint16_t width = ReadU16(bytes + 12);
    const uint16_t height = ReadU16(bytes + 14);
    const uint8_t bpp = bytes[16];
    const uint8_t descriptor = bytes[17];
    const bool topToBottom = (descriptor & 0x20) != 0;
    const bool rightToLeft = (descriptor & 0x10) != 0;

    size_t offset = 18 + idLen;
    if (colorMapType == 1) {
        offset += static_cast<size_t>(cmLength) * ((cmBpp + 7) / 8);
    }
    if (offset > size) return false;

    const uint32_t bytesPerPixel = bpp / 8;
    const size_t totalPixels = static_cast<size_t>(width) * height;
    std::vector<uint8_t> raw(totalPixels * bytesPerPixel, 0);

    const bool isRle = (imageType >= 9);
    if (!isRle) {
        size_t need = totalPixels * bytesPerPixel;
        if (offset + need > size) return false;
        std::memcpy(raw.data(), bytes + offset, need);
    } else {
        size_t p = 0;
        while (p < totalPixels && offset < size) {
            uint8_t hdr = bytes[offset++];
            uint32_t count = (hdr & 0x7Fu) + 1u;
            if (p + count > totalPixels) count = static_cast<uint32_t>(totalPixels - p);
            if (hdr & 0x80u) {
                if (offset + bytesPerPixel > size) return false;
                const uint8_t* px = bytes + offset;
                offset += bytesPerPixel;
                for (uint32_t i = 0; i < count; ++i) {
                    std::memcpy(&raw[(p + i) * bytesPerPixel], px, bytesPerPixel);
                }
            } else {
                size_t chunkBytes = static_cast<size_t>(count) * bytesPerPixel;
                if (offset + chunkBytes > size) return false;
                std::memcpy(&raw[p * bytesPerPixel], bytes + offset, chunkBytes);
                offset += chunkBytes;
            }
            p += count;
        }
    }

    outImage->width = width;
    outImage->height = height;
    outImage->rgba.resize(totalPixels * 4);

    for (uint32_t y = 0; y < height; ++y) {
        uint32_t dstY = topToBottom ? y : (height - 1 - y);
        for (uint32_t x = 0; x < width; ++x) {
            uint32_t dstX = rightToLeft ? (width - 1 - x) : x;
            const uint8_t* src = &raw[(static_cast<size_t>(y) * width + x) * bytesPerPixel];
            uint8_t* dst = &outImage->rgba[(static_cast<size_t>(dstY) * width + dstX) * 4];
            if (bytesPerPixel == 4) {
                dst[0] = src[2];
                dst[1] = src[1];
                dst[2] = src[0];
                dst[3] = src[3];
            } else if (bytesPerPixel == 3) {
                dst[0] = src[2];
                dst[1] = src[1];
                dst[2] = src[0];
                dst[3] = 255;
            } else if (bytesPerPixel == 2) {
                uint16_t v = ReadU16(src);
                uint8_t r5 = static_cast<uint8_t>((v >> 10) & 0x1F);
                uint8_t g5 = static_cast<uint8_t>((v >> 5) & 0x1F);
                uint8_t b5 = static_cast<uint8_t>(v & 0x1F);
                dst[0] = static_cast<uint8_t>((r5 << 3) | (r5 >> 2));
                dst[1] = static_cast<uint8_t>((g5 << 3) | (g5 >> 2));
                dst[2] = static_cast<uint8_t>((b5 << 3) | (b5 >> 2));
                dst[3] = (v & 0x8000u) ? 255 : 0;
            } else {
                dst[0] = src[0];
                dst[1] = src[0];
                dst[2] = src[0];
                dst[3] = 255;
            }
        }
    }
    return true;
}

} // namespace

bool InspectImageFromMemory(const void* data, size_t size, D3DXIMAGE_INFO* outInfo) {
    if (!data || size == 0) return false;
    const auto* bytes = static_cast<const uint8_t*>(data);
    if (IsDds(bytes, size)) {
        return InspectDds(bytes, size, outInfo);
    }
    return InspectTga(bytes, size, outInfo);
}

bool DecodeImageFromMemory(const void* data, size_t size, DecodedImage* outImage, D3DXIMAGE_INFO* outInfo) {
    if (!data || !outImage || size == 0) return false;
    const auto* bytes = static_cast<const uint8_t*>(data);
    if (IsDds(bytes, size)) {
        D3DXIMAGE_INFO info{};
        if (!InspectDds(bytes, size, &info)) return false;
        if (outInfo) *outInfo = info;
        outImage->width = info.Width;
        outImage->height = info.Height;
        uint32_t pitch = 0;
        if (info.Format == kFourCcDxt1) {
            pitch = ((info.Width + 3) / 4) * 8;
        } else if (info.Format == kFourCcDxt2 || info.Format == kFourCcDxt3 ||
                   info.Format == kFourCcDxt4 || info.Format == kFourCcDxt5) {
            pitch = ((info.Width + 3) / 4) * 16;
        } else if (info.Format == kD3dFmtR8G8B8) {
            pitch = info.Width * 3;
        } else if (info.Format == kD3dFmtR5G6B5 || info.Format == kD3dFmtA1R5G5B5 ||
                   info.Format == kD3dFmtA4R4G4B4 || info.Format == kD3dFmtX1R5G5B5) {
            pitch = info.Width * 2;
        } else {
            pitch = info.Width * 4;
        }
        return ConvertPixelsToRgba8(info.Format, info.Width, info.Height, pitch, bytes + 128, &outImage->rgba);
    }
    return DecodeTga(bytes, size, outImage, outInfo);
}

uint32_t BytesPerPixelForFormat(uint32_t d3dFormatOrFlFormat) {
    const uint32_t fmt = NormalizeFlOrD3dFormat(d3dFormatOrFlFormat);
    switch (fmt) {
    case kD3dFmtP8:
    case kD3dFmtA8:
    case kD3dFmtL8:
        return 1;
    case kD3dFmtR5G6B5:
    case kD3dFmtX1R5G5B5:
    case kD3dFmtA1R5G5B5:
    case kD3dFmtA4R4G4B4:
    case kD3dFmtA8L8:
        return 2;
    case kD3dFmtR8G8B8:
        return 3;
    default:
        return 4;
    }
}

bool ConvertPixelsToRgba8(uint32_t rawFmt,
                          uint32_t width,
                          uint32_t height,
                          uint32_t srcPitch,
                          const void* srcPixels,
                          std::vector<uint8_t>* outRgba,
                          const void* srcPaletteRgb24) {
    if (!srcPixels || !outRgba || width == 0 || height == 0) return false;
    const uint32_t fmt = NormalizeFlOrD3dFormat(rawFmt);
    outRgba->assign(static_cast<size_t>(width) * height * 4, 255);
    const auto* src = static_cast<const uint8_t*>(srcPixels);
    uint8_t* dst = outRgba->data();

    if (fmt == kFourCcDxt1) {
        DecodeDxt1(width, height, src, dst);
        return true;
    }
    if (fmt == kFourCcDxt2 || fmt == kFourCcDxt3) {
        DecodeDxt3(width, height, src, dst);
        return true;
    }
    if (fmt == kFourCcDxt4 || fmt == kFourCcDxt5) {
        DecodeDxt5(width, height, src, dst);
        return true;
    }

    if (fmt == kD3dFmtP8) {
        uint32_t stride = srcPitch ? srcPitch : width;
        const auto* pal = static_cast<const uint8_t*>(srcPaletteRgb24);
        for (uint32_t y = 0; y < height; ++y) {
            const uint8_t* row = src + static_cast<size_t>(y) * stride;
            uint8_t* outRow = dst + static_cast<size_t>(y) * width * 4;
            for (uint32_t x = 0; x < width; ++x) {
                uint8_t idx = row[x];
                if (pal) {
                    outRow[x * 4 + 0] = pal[idx * 3 + 0];
                    outRow[x * 4 + 1] = pal[idx * 3 + 1];
                    outRow[x * 4 + 2] = pal[idx * 3 + 2];
                } else {
                    outRow[x * 4 + 0] = idx;
                    outRow[x * 4 + 1] = idx;
                    outRow[x * 4 + 2] = idx;
                }
                outRow[x * 4 + 3] = 255;
            }
        }
        return true;
    }

    if (fmt == kD3dFmtA8R8G8B8 || fmt == kD3dFmtX8R8G8B8) {
        uint32_t stride = srcPitch ? srcPitch : width * 4;
        const bool forceOpaque = (fmt == kD3dFmtX8R8G8B8);
        for (uint32_t y = 0; y < height; ++y) {
            const uint8_t* row = src + static_cast<size_t>(y) * stride;
            uint8_t* outRow = dst + static_cast<size_t>(y) * width * 4;
            for (uint32_t x = 0; x < width; ++x) {
                outRow[x * 4 + 0] = row[x * 4 + 2];
                outRow[x * 4 + 1] = row[x * 4 + 1];
                outRow[x * 4 + 2] = row[x * 4 + 0];
                outRow[x * 4 + 3] = forceOpaque ? 255 : row[x * 4 + 3];
            }
        }
        return true;
    }
    if (fmt == kD3dFmtR8G8B8) {
        uint32_t stride = srcPitch ? srcPitch : width * 3;
        for (uint32_t y = 0; y < height; ++y) {
            const uint8_t* row = src + static_cast<size_t>(y) * stride;
            uint8_t* outRow = dst + static_cast<size_t>(y) * width * 4;
            for (uint32_t x = 0; x < width; ++x) {
                outRow[x * 4 + 0] = row[x * 3 + 2];
                outRow[x * 4 + 1] = row[x * 3 + 1];
                outRow[x * 4 + 2] = row[x * 3 + 0];
                outRow[x * 4 + 3] = 255;
            }
        }
        return true;
    }
    if (fmt == kD3dFmtR5G6B5) {
        uint32_t stride = srcPitch ? srcPitch : width * 2;
        for (uint32_t y = 0; y < height; ++y) {
            const uint8_t* row = src + static_cast<size_t>(y) * stride;
            uint8_t* outRow = dst + static_cast<size_t>(y) * width * 4;
            for (uint32_t x = 0; x < width; ++x) {
                uint16_t v = ReadU16(row + x * 2);
                UnpackRgb565(v, outRow[x * 4 + 0], outRow[x * 4 + 1], outRow[x * 4 + 2]);
                outRow[x * 4 + 3] = 255;
            }
        }
        return true;
    }
    if (fmt == kD3dFmtA1R5G5B5 || fmt == kD3dFmtX1R5G5B5) {
        uint32_t stride = srcPitch ? srcPitch : width * 2;
        const bool forceOpaque = (fmt == kD3dFmtX1R5G5B5);
        for (uint32_t y = 0; y < height; ++y) {
            const uint8_t* row = src + static_cast<size_t>(y) * stride;
            uint8_t* outRow = dst + static_cast<size_t>(y) * width * 4;
            for (uint32_t x = 0; x < width; ++x) {
                uint16_t v = ReadU16(row + x * 2);
                uint8_t r5 = static_cast<uint8_t>((v >> 10) & 0x1F);
                uint8_t g5 = static_cast<uint8_t>((v >> 5) & 0x1F);
                uint8_t b5 = static_cast<uint8_t>(v & 0x1F);
                outRow[x * 4 + 0] = static_cast<uint8_t>((r5 << 3) | (r5 >> 2));
                outRow[x * 4 + 1] = static_cast<uint8_t>((g5 << 3) | (g5 >> 2));
                outRow[x * 4 + 2] = static_cast<uint8_t>((b5 << 3) | (b5 >> 2));
                outRow[x * 4 + 3] = (forceOpaque || (v & 0x8000u)) ? 255 : 0;
            }
        }
        return true;
    }
    if (fmt == kD3dFmtA4R4G4B4) {
        uint32_t stride = srcPitch ? srcPitch : width * 2;
        for (uint32_t y = 0; y < height; ++y) {
            const uint8_t* row = src + static_cast<size_t>(y) * stride;
            uint8_t* outRow = dst + static_cast<size_t>(y) * width * 4;
            for (uint32_t x = 0; x < width; ++x) {
                uint16_t v = ReadU16(row + x * 2);
                uint8_t a4 = static_cast<uint8_t>((v >> 12) & 0xF);
                uint8_t r4 = static_cast<uint8_t>((v >> 8) & 0xF);
                uint8_t g4 = static_cast<uint8_t>((v >> 4) & 0xF);
                uint8_t b4 = static_cast<uint8_t>(v & 0xF);
                outRow[x * 4 + 0] = static_cast<uint8_t>((r4 << 4) | r4);
                outRow[x * 4 + 1] = static_cast<uint8_t>((g4 << 4) | g4);
                outRow[x * 4 + 2] = static_cast<uint8_t>((b4 << 4) | b4);
                outRow[x * 4 + 3] = static_cast<uint8_t>((a4 << 4) | a4);
            }
        }
        return true;
    }
    if (fmt == kD3dFmtL8 || fmt == kD3dFmtA8) {
        uint32_t stride = srcPitch ? srcPitch : width;
        for (uint32_t y = 0; y < height; ++y) {
            const uint8_t* row = src + static_cast<size_t>(y) * stride;
            uint8_t* outRow = dst + static_cast<size_t>(y) * width * 4;
            for (uint32_t x = 0; x < width; ++x) {
                uint8_t v = row[x];
                outRow[x * 4 + 0] = (fmt == kD3dFmtA8) ? 255 : v;
                outRow[x * 4 + 1] = (fmt == kD3dFmtA8) ? 255 : v;
                outRow[x * 4 + 2] = (fmt == kD3dFmtA8) ? 255 : v;
                outRow[x * 4 + 3] = (fmt == kD3dFmtA8) ? v : 255;
            }
        }
        return true;
    }
    if (fmt == kD3dFmtA8L8) {
        uint32_t stride = srcPitch ? srcPitch : width * 2;
        for (uint32_t y = 0; y < height; ++y) {
            const uint8_t* row = src + static_cast<size_t>(y) * stride;
            uint8_t* outRow = dst + static_cast<size_t>(y) * width * 4;
            for (uint32_t x = 0; x < width; ++x) {
                uint8_t l = row[x * 2 + 0];
                uint8_t a = row[x * 2 + 1];
                outRow[x * 4 + 0] = l;
                outRow[x * 4 + 1] = l;
                outRow[x * 4 + 2] = l;
                outRow[x * 4 + 3] = a;
            }
        }
        return true;
    }

    // Fallback: treat as 32-bit BGRA
    uint32_t stride = srcPitch ? srcPitch : width * 4;
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t* row = src + static_cast<size_t>(y) * stride;
        uint8_t* outRow = dst + static_cast<size_t>(y) * width * 4;
        for (uint32_t x = 0; x < width; ++x) {
            outRow[x * 4 + 0] = row[x * 4 + 2];
            outRow[x * 4 + 1] = row[x * 4 + 1];
            outRow[x * 4 + 2] = row[x * 4 + 0];
            outRow[x * 4 + 3] = row[x * 4 + 3];
        }
    }
    return true;
}

namespace {

size_t DdsLevelByteSize(uint32_t fmt, uint32_t w, uint32_t h) {
    if (w == 0) w = 1;
    if (h == 0) h = 1;
    if (fmt == kFourCcDxt1) {
        return static_cast<size_t>((w + 3) / 4) * ((h + 3) / 4) * 8;
    }
    if (fmt == kFourCcDxt2 || fmt == kFourCcDxt3 || fmt == kFourCcDxt4 || fmt == kFourCcDxt5) {
        return static_cast<size_t>((w + 3) / 4) * ((h + 3) / 4) * 16;
    }
    if (fmt == kD3dFmtA8R8G8B8 || fmt == kD3dFmtX8R8G8B8) return static_cast<size_t>(w) * h * 4;
    if (fmt == kD3dFmtR8G8B8) return static_cast<size_t>(w) * h * 3;
    if (fmt == kD3dFmtR5G6B5 || fmt == kD3dFmtX1R5G5B5 || fmt == kD3dFmtA1R5G5B5 ||
        fmt == kD3dFmtA4R4G4B4 || fmt == kD3dFmtA8L8) {
        return static_cast<size_t>(w) * h * 2;
    }
    if (fmt == kD3dFmtP8 || fmt == kD3dFmtL8 || fmt == kD3dFmtA8) return static_cast<size_t>(w) * h;
    return static_cast<size_t>(w) * h * 4;
}

} // namespace

bool DecodeDdsCubemap(const void* data, size_t size, DecodedCubemap* outCube, D3DXIMAGE_INFO* outInfo) {
    if (!data || !outCube || size < 128) return false;
    const auto* bytes = static_cast<const uint8_t*>(data);
    D3DXIMAGE_INFO info{};
    if (!InspectDds(bytes, size, &info)) return false;

    const uint32_t caps2 = ReadU32(bytes + 112);
    if ((caps2 & 0x200u /*DDSCAPS2_CUBEMAP*/) == 0) return false;
    if (info.Width == 0 || info.Width != info.Height) return false;

    const uint32_t faceSize = info.Width;
    const uint32_t mips = (info.MipLevels > 0) ? info.MipLevels : 1u;
    const size_t mip0Bytes = DdsLevelByteSize(info.Format, faceSize, faceSize);
    size_t faceChainBytes = 0;
    uint32_t lw = faceSize;
    uint32_t lh = faceSize;
    for (uint32_t m = 0; m < mips; ++m) {
        faceChainBytes += DdsLevelByteSize(info.Format, lw, lh);
        lw = (lw > 1u) ? (lw >> 1) : 1u;
        lh = (lh > 1u) ? (lh >> 1) : 1u;
    }

    size_t offset = 128;
    outCube->size = faceSize;
    for (int f = 0; f < 6; ++f) {
        if (offset + mip0Bytes > size) return false;
        if (!ConvertPixelsToRgba8(info.Format, faceSize, faceSize, 0, bytes + offset, &outCube->faces[f])) {
            return false;
        }
        offset += faceChainBytes;
    }
    if (outInfo) {
        *outInfo = info;
        outInfo->ResourceType = 4; // D3DRTYPE_CUBETEXTURE
    }
    return true;
}

} // namespace rpsdl
