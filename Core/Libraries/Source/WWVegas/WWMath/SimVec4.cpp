// SPDX-License-Identifier: GPL-3.0-or-later
#include "SimVec4.h"
#include <xmmintrin.h>

namespace SimVec4
{
    float *TransformPairwise(float *out, const float *input, const float *matrix)
    {
        const __m128 vector = _mm_loadu_ps(input);
        const __m128 x = _mm_shuffle_ps(vector, vector, _MM_SHUFFLE(0, 0, 0, 0));
        const __m128 y = _mm_shuffle_ps(vector, vector, _MM_SHUFFLE(1, 1, 1, 1));
        const __m128 z = _mm_shuffle_ps(vector, vector, _MM_SHUFFLE(2, 2, 2, 2));
        const __m128 w = _mm_shuffle_ps(vector, vector, _MM_SHUFFLE(3, 3, 3, 3));

        const __m128 a = _mm_mul_ps(x, _mm_loadu_ps(matrix));
        const __m128 b = _mm_mul_ps(y, _mm_loadu_ps(matrix + 4));
        const __m128 c = _mm_mul_ps(z, _mm_loadu_ps(matrix + 8));
        const __m128 d = _mm_mul_ps(w, _mm_loadu_ps(matrix + 12));
        const __m128 ab = _mm_add_ps(a, b);
        const __m128 cd = _mm_add_ps(c, d);
        _mm_storeu_ps(out, _mm_add_ps(ab, cd));
        return out;
    }

    float DotSequential(const float *left, const float *right)
    {
        const __m128 a = _mm_mul_ss(_mm_load_ss(left), _mm_load_ss(right));
        const __m128 b = _mm_mul_ss(_mm_load_ss(left + 1), _mm_load_ss(right + 1));
        const __m128 c = _mm_mul_ss(_mm_load_ss(left + 2), _mm_load_ss(right + 2));
        const __m128 d = _mm_mul_ss(_mm_load_ss(left + 3), _mm_load_ss(right + 3));
        const __m128 ab = _mm_add_ss(b, a);
        const __m128 abc = _mm_add_ss(ab, c);
        return _mm_cvtss_f32(_mm_add_ss(abc, d));
    }
}
