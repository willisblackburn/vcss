#pragma once

#include <cstdint>
#include "vcss_log_to_linear.h"

// VC83 Sound Synthesizer Drive and Wavefolder Stage
// Applies input drive amplification and wavefolding.
// Input: signal_i (Q3.18, 21-bit signed)
// Drive: drive (ULQ4.3+8, 7-bit unsigned, valid range 0..96; 64 = 1.0X, 96 = 16.0X)
// Output: signal_o (Q1.15, 16-bit signed)
class VcssDrive {
public:
    static int16_t drive_fold(int32_t signal_i, uint8_t drive) {
        // Sign-extend signal_i to 21 bits (Q3.18), then shift to 18-bit Q3.15
        int32_t sig21 = (signal_i << 11) >> 11;
        int32_t sig_q3_15 = sig21 >> 3;

        // Decode 7-bit ULQ4.3+8 drive (valid range 0..96) to UQ5.8 (0..4096) via ULQ4.7+8 -> UQ5.14 slice
        uint32_t d7 = drive & 0x7Fu;
        int32_t drive_fixed = static_cast<int32_t>(
            (VcssLogToLinear<4, 7, 8, 19, 14, 2, true, true>::convert(d7 << 4) >> 6) & 0x1FFFu);

        // Multiply: Q3.15 * Q6.8 -> Q9.23 format (32-bit signed product)
        int32_t drive_prod = sig_q3_15 * drive_fixed;

        int32_t folded_val;
        if (drive_prod > 8388608) {
            if (drive_prod <= 25165824) {
                folded_val = 16777216 - drive_prod;
            } else {
                folded_val = drive_prod - 33554432;
            }
        } else if (drive_prod < -8388608) {
            if (drive_prod >= -25165824) {
                folded_val = -16777216 - drive_prod;
            } else {
                folded_val = drive_prod + 33554432;
            }
        } else {
            folded_val = drive_prod;
        }

        // Round Q9.23 to Q1.15 (adding 2^7 = 128, shifting right by 8)
        int32_t folded_rounded = folded_val + 128;
        int32_t folded_shifted = folded_rounded >> 8;

        // Saturating clamp to signed 16-bit range [-32768, 32767]
        if (folded_shifted > 32767) {
            return 32767;
        } else if (folded_shifted < -32768) {
            return -32768;
        } else {
            return static_cast<int16_t>(folded_shifted);
        }
    }
};
