// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/RenderReadback.h"
#include "WW3D2/RenderTexture.h"

#include <cstring>

namespace RenderReadback
{
bool ConvertTo24Bit(const Image &source, unsigned char *destination, std::size_t capacity,
                    bool bottomUp, bool bgr, const unsigned char *gamma, std::size_t destinationPitch)
{
    if (!destination || !SupportsCapture(source.format))
        return false;

    RenderTextures::MipLayout layout;
    std::uint32_t span = 0;
    if (!RenderTextures::TryMipLayout({source.width, source.height, 1, source.format}, 0, layout) ||
        !RenderTextures::TryRowSpan(layout, source.rowPitch, UINT32_MAX, span) || span > source.bytes.size() ||
        source.width > SIZE_MAX / 3)
        return false;

    const std::size_t rowBytes = std::size_t(source.width) * 3;
    if (!destinationPitch)
        destinationPitch = rowBytes;
    if (destinationPitch < rowBytes || destinationPitch > capacity / source.height)
        return false;

    const unsigned red = bgr ? 2 : 0;
    const unsigned blue = 2 - red;
    const auto channel = [gamma](unsigned char value) { return gamma ? gamma[value] : value; };
    for (unsigned y = 0; y < source.height; ++y)
    {
        const auto *from = source.bytes.data() + std::size_t(y) * source.rowPitch;
        const unsigned outputRow = bottomUp ? source.height - 1 - y : y;
        auto *to = destination + std::size_t(outputRow) * destinationPitch;
        if (source.format == WW3D_FORMAT_R5G6B5)
        {
            for (unsigned x = 0; x < source.width; ++x, from += 2, to += 3)
            {
                std::uint16_t rgb;
                std::memcpy(&rgb, from, sizeof(rgb));
                to[red] = channel(static_cast<unsigned char>((rgb & 0xf800) >> 8));
                to[1] = channel(static_cast<unsigned char>((rgb & 0x07e0) >> 3));
                to[blue] = channel(static_cast<unsigned char>((rgb & 0x001f) << 3));
            }
        }
        else
        {
            for (unsigned x = 0; x < source.width; ++x, from += 4, to += 3)
            {
                to[red] = channel(from[2]);
                to[1] = channel(from[1]);
                to[blue] = channel(from[0]);
            }
        }
        if (destinationPitch > rowBytes)
            std::memset(to, 0, destinationPitch - rowBytes);
    }
    return true;
}
}
