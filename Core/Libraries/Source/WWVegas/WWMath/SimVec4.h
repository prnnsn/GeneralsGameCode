// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace SimVec4
{
    // The matrix contains sixteen row-major floats. Output may alias input.
    float *TransformPairwise(float *out, const float *input, const float *matrix);
    float DotSequential(const float *left, const float *right);
}
