// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/SpatialDDS.h"
#include "WW3D2/RenderTextureSubresources.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <new>
#include <utility>

namespace RenderTextures
{
namespace
{
constexpr unsigned HeaderBytes = 128;
constexpr unsigned CubeFlag = 0x200;
constexpr unsigned AllCubeFaces = 0xfc00;
constexpr unsigned VolumeFlag = 0x200000;
constexpr unsigned BGRA = 4;
constexpr std::uint32_t FourCC(char a, char b, char c, char d)
{
    return static_cast<unsigned>(a) | (static_cast<unsigned>(b) << 8) |
        (static_cast<unsigned>(c) << 16) | (static_cast<unsigned>(d) << 24);
}

std::uint32_t ReadWord(const unsigned char *p)
{
    return p[0] | (std::uint32_t(p[1]) << 8) | (std::uint32_t(p[2]) << 16) | (std::uint32_t(p[3]) << 24);
}

using Color = std::array<unsigned char, BGRA>;

Color Unpack565(unsigned value)
{
    const unsigned blue = value & 31;
    const unsigned green = (value >> 5) & 63;
    const unsigned red = (value >> 11) & 31;
    return {static_cast<unsigned char>((blue << 3) | (blue >> 2)),
            static_cast<unsigned char>((green << 2) | (green >> 4)),
            static_cast<unsigned char>((red << 3) | (red >> 2)), 255};
}

void DecodeBlock(const unsigned char *block, unsigned dxt, Color (&pixels)[16])
{
    const unsigned char *color = block + (dxt == 1 ? 0 : 8);
    const auto endpoints = ReadWord(color);
    const unsigned first = endpoints & 0xffff;
    const unsigned second = endpoints >> 16;
    Color palette[4] = {Unpack565(first), Unpack565(second), {}, {}};
    const bool transparent = dxt == 1 && first <= second;
    const unsigned divisor = transparent ? 2 : 3;
    for (unsigned channel = 0; channel < 3; ++channel)
    {
        palette[2][channel] = static_cast<unsigned char>(
            ((divisor - 1) * palette[0][channel] + palette[1][channel]) / divisor);
        if (!transparent)
            palette[3][channel] = static_cast<unsigned char>((palette[0][channel] + 2 * palette[1][channel]) / 3);
    }
    palette[2][3] = 255;
    palette[3][3] = transparent ? 0 : 255;
    auto indices = ReadWord(color + 4);
    for (auto &pixel : pixels)
    {
        pixel = palette[indices & 3];
        indices >>= 2;
    }

    if (dxt == 2 || dxt == 3)
    {
        for (unsigned i = 0; i < 16; ++i)
            pixels[i][3] = ((block[i / 2] >> ((i % 2) * 4)) & 15) * 17;
    }
    else if (dxt == 4 || dxt == 5)
    {
        unsigned alpha[8] = {block[0], block[1], 0, 0, 0, 0, 0, 255};
        const unsigned steps = alpha[0] > alpha[1] ? 7 : 5;
        for (unsigned i = 1; i < steps; ++i)
            alpha[i + 1] = ((steps - i) * alpha[0] + i * alpha[1]) / steps;
        std::uint64_t selectors = 0;
        for (unsigned i = 0; i < 6; ++i)
            selectors |= std::uint64_t(block[i + 2]) << (8 * i);
        for (auto &pixel : pixels)
        {
            pixel[3] = static_cast<unsigned char>(alpha[selectors & 7]);
            selectors >>= 3;
        }
    }
}

struct SourceFormat
{
    unsigned dxt = 0, pixelBytes = 0;
    bool alpha = false;
};

struct SourceMip
{
    unsigned width, height, depth, rowPitch, slicePitch;
};

void DecodeMip(const unsigned char *input, const SourceMip &mip, const SourceFormat &format, unsigned char *output)
{
    for (unsigned z = 0; z < mip.depth; ++z)
    {
        if (format.dxt)
        {
            const unsigned blockBytes = format.dxt == 1 ? 8 : 16;
            for (unsigned y = 0; y < mip.height; y += 4)
                for (unsigned x = 0; x < mip.width; x += 4)
                {
                    Color block[16];
                    DecodeBlock(input + (y / 4) * mip.rowPitch + (x / 4) * blockBytes, format.dxt, block);
                    for (unsigned row = 0; row < std::min(4u, mip.height - y); ++row)
                        std::memcpy(output + ((y + row) * mip.width + x) * BGRA, &block[row * 4],
                                    std::min(4u, mip.width - x) * BGRA);
                }
        }
        else
        {
            for (unsigned y = 0; y < mip.height; ++y)
                for (unsigned x = 0; x < mip.width; ++x)
                {
                    const auto *src = input + y * mip.rowPitch + x * format.pixelBytes;
                    auto *dst = output + (y * mip.width + x) * BGRA;
                    dst[0] = src[0];
                    dst[1] = src[1];
                    dst[2] = src[2];
                    dst[3] = format.alpha ? src[3] : 255;
                }
        }
        input += mip.slicePitch;
        output += std::size_t(mip.width) * mip.height * BGRA;
    }
}
}

bool DecodeSpatialDDS(const unsigned char *file, std::size_t bytes, bool cube,
                      unsigned reduction, unsigned requestedMipLevels, SpatialTextureData &output)
{
    if (!file || bytes < HeaderBytes || ReadWord(file) != FourCC('D', 'D', 'S', ' ') ||
        ReadWord(file + 4) != 124 || ReadWord(file + 76) != 32)
        return false;
    const unsigned height = ReadWord(file + 12), width = ReadWord(file + 16);
    const unsigned caps = ReadWord(file + 112);
    const unsigned depth = cube ? 1 : ReadWord(file + 24);
    const unsigned levels = std::max(1u, ReadWord(file + 28));
    // D3D11 texture-cube and volume dimensions are bounded before computing pitches.
    const unsigned limit = cube ? 16384 : 2048;
    if (!width || !height || !depth || std::max({width, height, depth}) > limit ||
        levels > MaxMipLevels(std::max({width, height, depth})) ||
        (cube ? (width != height || (caps & (AllCubeFaces | CubeFlag | VolumeFlag)) != (AllCubeFaces | CubeFlag)) :
                (caps & (CubeFlag | VolumeFlag)) != VolumeFlag))
        return false;

    const unsigned flags = ReadWord(file + 80);
    SourceFormat format;
    if (flags & 4)
    {
        const auto fourcc = ReadWord(file + 84);
        if (fourcc < FourCC('D', 'X', 'T', '1') || fourcc > FourCC('D', 'X', 'T', '5') ||
            (fourcc & 0xffffff) != (FourCC('D', 'X', 'T', '1') & 0xffffff))
            return false;
        format.dxt = (fourcc >> 24) - '0';
    }
    else
    {
        const unsigned bits = ReadWord(file + 88);
        const unsigned alphaMask = ReadWord(file + 104);
        if (!(flags & 0x40) || (bits != 24 && bits != 32) || ReadWord(file + 92) != 0xff0000 ||
            ReadWord(file + 96) != 0xff00 || ReadWord(file + 100) != 0xff ||
            (alphaMask && (bits != 32 || alphaMask != 0xff000000)))
            return false;
        format.pixelBytes = bits / 8;
        format.alpha = alphaMask != 0;
    }

    const unsigned first = std::min(reduction, levels - 1);
    const unsigned count = requestedMipLevels ? std::min(requestedMipLevels, levels - first) : levels - first;
    const unsigned faces = cube ? 6 : 1;
    std::array<SourceMip, 15> chain{};
    std::uint64_t faceBytes = 0, outputBytes = 0;

    // Legacy writers may pad RGB rows to four bytes. Select a layout only
    // when the complete file confirms it, including small mip levels.
    for (const bool pad : {false, true})
    {
        faceBytes = outputBytes = 0;
        for (unsigned level = 0; level < levels; ++level)
        {
            const unsigned w = MipExtent(width, level), h = MipExtent(height, level), d = MipExtent(depth, level);
            const unsigned row = format.dxt ? ((w + 3) / 4) * (format.dxt == 1 ? 8 : 16) : w * format.pixelBytes;
            const unsigned pitch = pad && !format.dxt ? (row + 3) & ~3u : row;
            const unsigned slice = pitch * (format.dxt ? (h + 3) / 4 : h);
            chain[level] = {w, h, d, pitch, slice};
            faceBytes += std::uint64_t(slice) * d;
            if (level >= first && level < first + count)
                outputBytes += std::uint64_t(w) * h * d * BGRA;
        }
        if (faceBytes * faces == bytes - HeaderBytes)
            break;
    }
    if (faceBytes * faces != bytes - HeaderBytes || outputBytes * faces > UINT32_MAX)
        return false;

    SpatialTextureData decoded{cube, MipExtent(width, first), MipExtent(height, first), MipExtent(depth, first), count, {}};
    if (outputBytes * faces > decoded.pixels.max_size())
        return false;
    try
    {
        decoded.pixels.resize(static_cast<std::size_t>(outputBytes * faces));
    }
    catch (const std::bad_alloc &)
    {
        return false;
    }
    const auto *input = file + HeaderBytes;
    auto *dest = decoded.pixels.data();
    for (unsigned face = 0; face < faces; ++face)
        for (unsigned level = 0; level < levels; ++level)
        {
            const auto &mip = chain[level];
            if (level >= first && level < first + count)
            {
                DecodeMip(input, mip, format, dest);
                dest += std::size_t(mip.width) * mip.height * mip.depth * BGRA;
            }
            input += std::size_t(mip.slicePitch) * mip.depth;
        }
    output = std::move(decoded);
    return true;
}
}

