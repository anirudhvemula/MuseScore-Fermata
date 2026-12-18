// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <algorithm>
#include <complex>
#include <vector>

namespace mu::fermata::detail {
inline constexpr double PI = 3.14159265358979323846;

// In-place radix-2 transform for both the reusable float analysis buffer
// and double-precision Fourier reconstruction. Callers validate the size.
template<typename T>
void fft(std::vector<std::complex<T>>& data, bool inverse = false)
{
    const size_t n = data.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            std::swap(data[i], data[j]);
        }
    }
    for (size_t length = 2; length <= n; length <<= 1) {
        const auto step = std::polar(T(1), T((inverse ? 2 : -2) * PI / length));
        for (size_t start = 0; start < n; start += length) {
            std::complex<T> phase(1, 0);
            for (size_t j = 0; j < length / 2; ++j) {
                const auto even = data[start + j];
                const auto odd = data[start + j + length / 2] * phase;
                data[start + j] = even + odd;
                data[start + j + length / 2] = even - odd;
                phase *= step;
            }
        }
        if (length == n) {
            break;
        }
    }
    if (inverse) {
        for (auto& value : data) {
            value /= T(n);
        }
    }
}
}
