#pragma once

#include <cstdint>

// VC83 VCSS Digital Filter Soft Clipper
// Implements continuous piecewise quadratic soft-clipping function with
// slope 1.0 at x = 0:
// - |x| <= 0.75: y = x
// - 0.75 < |x| < 1.25: y = sign(x) * (1.0 - (1.25 - |x|)^2)
// - |x| >= 1.25: y = +1.0 - 1 LSB (positive) or -1.0 (negative)
template <int Width, int FracWidth, int MultWidth = 16>
class VcssSoftClipper {
public:
    static int32_t clip(int32_t x) {
        constexpr int sign_shift = 32 - Width;
        int32_t x_ext = (x << sign_shift) >> sign_shift;

        constexpr uint32_t width_mask  = (Width == 32) ? 0xFFFFFFFFu : ((1u << Width) - 1u);
        constexpr uint32_t VAL_0_75    = 3u << (FracWidth - 2);
        constexpr uint32_t VAL_1_25    = 5u << (FracWidth - 2);
        constexpr int32_t  VAL_1_0     = 1 << FracWidth;
        constexpr int32_t  VAL_MAX_POS = VAL_1_0 - 1;

        // Unsigned magnitude of x (matches RTL wire [WIDTH-1:0] abs_x)
        uint32_t abs_x = (x_ext < 0)
            ? (static_cast<uint32_t>(-x_ext) & width_mask)
            : (static_cast<uint32_t>(x_ext) & width_mask);

        constexpr int D_WIDTH        = FracWidth - 1;
        constexpr int EFF_MULT_WIDTH = (MultWidth < D_WIDTH) ? MultWidth : D_WIDTH;
        constexpr int TRUNC_BITS     = D_WIDTH - EFF_MULT_WIDTH;
        constexpr int PRODUCT_SHIFT  = FracWidth - 2 * TRUNC_BITS;

        uint32_t d          = (VAL_1_25 - abs_x) & ((1u << D_WIDTH) - 1u);
        uint32_t d_trunc    = (d >> TRUNC_BITS) & ((1u << EFF_MULT_WIDTH) - 1u);
        uint32_t sq_product = d_trunc * d_trunc;
        int32_t  d_sq       = static_cast<int32_t>((sq_product + (1u << (PRODUCT_SHIFT - 1))) >> PRODUCT_SHIFT);
        d_sq = (d_sq << sign_shift) >> sign_shift;

        int32_t y_sat     = ((VAL_1_0 - d_sq) << sign_shift) >> sign_shift;
        int32_t y_sat_pos = (d_sq == 0) ? VAL_MAX_POS : y_sat;

        int32_t y;
        if (abs_x <= VAL_0_75) {
            y = x_ext;
        } else if (abs_x < VAL_1_25) {
            y = (x_ext < 0) ? -y_sat : y_sat_pos;
        } else {
            y = (x_ext < 0) ? -VAL_1_0 : VAL_MAX_POS;
        }

        return y;
    }
};
