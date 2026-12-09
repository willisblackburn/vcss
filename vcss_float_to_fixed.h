#pragma once

#include <cstdint>

// VC83 Floating-Point to Fixed-Point Decoder
// Converts a floating-point/logarithmic style format (with or without
// subnormal support) into a scaled fixed-point output.
template <int ExpWidth, int SigWidth, int Bias, int OutputWidth, int OutputFracWidth, bool EnableSubnormal>
class VcssFloatToFixed {
public:
    static uint32_t convert(uint32_t ctrl_in) {
        uint32_t sig_mask = (1u << SigWidth) - 1;
        uint32_t exp_mask = (1u << ExpWidth) - 1;
        uint32_t significand_bits = ctrl_in & sig_mask;
        uint32_t exponent = (ctrl_in >> SigWidth) & exp_mask;

        bool is_subnormal = EnableSubnormal && (exponent == 0);
        uint32_t significand = (is_subnormal ? 0 : (1u << SigWidth)) | significand_bits;

        int32_t base_shift = OutputFracWidth - SigWidth - Bias;
        uint8_t shift_amount = static_cast<uint8_t>(is_subnormal ? (base_shift + 1) : (base_shift + exponent));

        uint32_t result = (significand << shift_amount);
        uint32_t out_mask = (OutputWidth >= 32) ? 0xFFFFFFFFu : ((1u << OutputWidth) - 1);
        return result & out_mask;
    }
};
