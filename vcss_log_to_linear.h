#pragma once

#include <cstdint>

// VC83 Unsigned Biased Log2-to-Linear Converter (ULQi.f[+/-b] -> Fixed-Point)
// Bit-exact C++ model of rtl/vcss_log_to_linear.sv using DSP48E1-matching
// Horner polynomials with c0 = 1.0 exact (zero lookup tables).
template <int IntWidth, int FracWidth, int Bias, int OutputWidth, int OutputFracWidth,
          int PolyDegree = 4, bool ZeroIsZero = true, bool Saturate = true>
class VcssLogToLinear {
    static_assert(PolyDegree == 2 || PolyDegree == 4, "PolyDegree must be 2 or 4");

public:
    static uint32_t convert(uint32_t raw, bool force_zero = false) {
        const uint32_t in_mask = ((IntWidth + FracWidth) >= 32)
            ? 0xFFFFFFFFu
            : ((1u << (IntWidth + FracWidth)) - 1u);
        raw &= in_mask;

        if (force_zero || (ZeroIsZero && raw == 0u)) {
            return 0u;
        }

        const uint32_t exp = (raw >> FracWidth) & ((1u << IntWidth) - 1u);
        const uint32_t frac = (FracWidth == 0) ? 0u : (raw & ((1u << FracWidth) - 1u));
        uint32_t frac12;
        if (FracWidth == 0) {
            frac12 = 0u;
        } else if (FracWidth < 12) {
            frac12 = frac << ((FracWidth < 12) ? (12 - FracWidth) : 0);
        } else {
            frac12 = frac >> ((FracWidth > 12) ? (FracWidth - 12) : 0);
        }

        const int64_t f12 = static_cast<int64_t>(frac12);
        int64_t mant;
        constexpr int MantFrac = (PolyDegree == 4) ? 18 : 16;

        if (PolyDegree == 2) {
            constexpr int64_t C0 = 65536;
            constexpr int64_t C1 = 44882;
            constexpr int64_t C2 = 20005;
            const int64_t p1 = C1 + ((C2 * f12) >> 12);
            mant = C0 + ((p1 * f12) >> 12);
        } else {
            constexpr int64_t C0 = 262144;
            constexpr int64_t C1 = 181701;
            constexpr int64_t C2 = 63084;
            constexpr int64_t C3 = 14009;
            constexpr int64_t C4 = 3346;
            const int64_t p1 = C3 + ((C4 * f12) >> 12);
            const int64_t p2 = C2 + ((p1 * f12) >> 12);
            const int64_t p3 = C1 + ((p2 * f12) >> 12);
            mant = C0 + ((p3 * f12) >> 12);
        }

        const int32_t shift = (OutputFracWidth - Bias - MantFrac) + static_cast<int32_t>(exp);
        const uint64_t max_out = (OutputWidth >= 64) ? 0xFFFFFFFFFFFFFFFFull : ((1ull << OutputWidth) - 1ull);
        uint64_t shifted;

        if (shift >= 0) {
            if (shift >= OutputWidth) {
                return Saturate ? static_cast<uint32_t>(max_out) : 0u;
            }
            shifted = static_cast<uint64_t>(mant) << shift;
        } else {
            const int32_t rshift = -shift;
            if (rshift > (MantFrac + 1)) {
                return 0u;
            }
            shifted = (static_cast<uint64_t>(mant) + (1ull << (rshift - 1))) >> rshift;
        }

        if (Saturate && shifted > max_out) {
            return static_cast<uint32_t>(max_out);
        }
        return static_cast<uint32_t>(shifted & max_out);
    }
};
