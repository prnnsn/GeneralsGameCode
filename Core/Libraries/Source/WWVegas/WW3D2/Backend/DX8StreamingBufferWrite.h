// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstring>

#include "WW3D2/Backend/DX8ManagedBufferWrite.h"

namespace DX8StreamingBufferWrite
{
template <typename NativeBuffer, typename Fill>
bool Write(NativeBuffer * buffer, unsigned capacity, unsigned stride, unsigned first,
           unsigned count, unsigned extra_flags, const Fill & fill)
{
    RenderBuffers::ByteRange range;
    if (!buffer || !RenderBuffers::TryByteRange(capacity, stride, first, count, range))
        return false;

    const unsigned mode = first == 0 ? D3DLOCK_DISCARD : D3DLOCK_NOOVERWRITE;
    unsigned char * data = DX8ManagedBufferWrite::Lock_Native(*buffer, range.offset, range.length, mode | extra_flags);
    if (!data)
        return false;
    fill(data, range.length);
    return DX8ManagedBufferWrite::Unlock(*buffer);
}

template <typename NativeBuffer>
bool Upload(NativeBuffer * buffer, unsigned capacity, unsigned stride, unsigned first,
            unsigned count, const void * source, unsigned extra_flags)
{
    return source && Write(buffer, capacity, stride, first, count, extra_flags,
        [source](unsigned char * destination, unsigned bytes) { std::memcpy(destination, source, bytes); });
}
}
