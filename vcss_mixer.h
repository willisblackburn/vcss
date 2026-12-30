#pragma once

#include <cstdint>
#include <array>
#include "vcss_log_to_linear.h"
#include "vcss_soft_clipper.h"
#include "vcss_decimation_filter.h"

// VC83 VCSS Mixer (192 kHz Master Stereo Decimator + Droop Compensation + Soft Clipper)
// Accumulates 8 audio channels across 4 oversampled sub-samples at 192 kHz.
// Scales each channel by per-voice Left/Right levels (ULQ4.3+8, valid range 0..72 = 2.0X max, decoded to UQ2.10).
// Scales the sums by Master Left/Right levels (ULQ4.3+8, valid range 0..72 = 2.0X max, decoded to UQ2.10)
// to Q6.15, decimates 4x through the 7-tap 2nd-order CIC filter ([1, 2, 3, 4, 3, 2, 1]/16) to 48 kHz,
// applies causal 3-tap droop compensation ([-1/8, 5/4, -1/8]), and soft-clips to 16-bit Q1.15 stereo audio.
class VcssMixer {
public:
    struct StereoSample {
        int16_t left;
        int16_t right;
    };

    VcssMixer() {
        reset();
    }

    void reset() {
        decimation_filter.reset();
        comp_z1.fill(0);
        comp_z2.fill(0);
    }

    static int32_t decode_mixer_level(uint8_t lvl) {
        return static_cast<int32_t>(VcssLogToLinear<4, 3, 8, 12, 10, 2, true, true>::convert(lvl & 0x7Fu));
    }

    StereoSample mix(const std::array<std::array<int16_t, 4>, 8>& voice_samples,
                     const std::array<uint8_t, 8>& left_levels,
                     const std::array<uint8_t, 8>& right_levels,
                     uint8_t master_left_level,
                     uint8_t master_right_level) {
        std::array<int32_t, 4> macc_left = {0, 0, 0, 0};
        std::array<int32_t, 4> macc_right = {0, 0, 0, 0};

        for (int ch = 0; ch < 8; ++ch) {
            int32_t lvl_l = decode_mixer_level(left_levels[ch]);
            int32_t lvl_r = decode_mixer_level(right_levels[ch]);

            for (int k = 0; k < 4; ++k) {
                macc_left[k] += static_cast<int32_t>(voice_samples[ch][k]) * lvl_l;
                macc_right[k] += static_cast<int32_t>(voice_samples[ch][k]) * lvl_r;
            }
        }

        int32_t master_l_fixed = decode_mixer_level(master_left_level);
        int32_t master_r_fixed = decode_mixer_level(master_right_level);

        int32_t dec_left = 0;
        int32_t dec_right = 0;

        // Process Left channel (channel = 0) through master decimation filter (Q6.15)
        for (int k = 0; k < 4; ++k) {
            // Shift right 11 (>> 10 for UQ2.10 + >> 1 for -6 dB summing headroom) to 20-bit Q5.15
            int32_t sum_l = macc_left[k] >> 11;
            // Multiply by master level (UQ2.10, max 2048): fits in signed 32-bit int32_t
            int32_t master_prod_l = sum_l * master_l_fixed;
            // Shift right 10 to align fraction bits to 21-bit Q6.15 (CLIP_WIDTH = 21)
            int32_t scaled_l = master_prod_l >> 10;
            decimation_filter.step(0, k, scaled_l, dec_left);
        }

        // Causal 3-tap droop compensation [-1/8, 5/4, -1/8] at 48 kHz, then soft clip
        int32_t comp_l = comp_z1[0] + (comp_z1[0] >> 2) - ((dec_left + comp_z2[0]) >> 3);
        comp_z2[0] = comp_z1[0];
        comp_z1[0] = dec_left;
        int16_t left_out = static_cast<int16_t>(VcssSoftClipper<21, 15, 16>::clip(comp_l));

        // Process Right channel (channel = 1) through master decimation filter (Q6.15)
        for (int k = 0; k < 4; ++k) {
            int32_t sum_r = macc_right[k] >> 11;
            int32_t master_prod_r = sum_r * master_r_fixed;
            int32_t scaled_r = master_prod_r >> 10;
            decimation_filter.step(1, k, scaled_r, dec_right);
        }

        // Causal 3-tap droop compensation [-1/8, 5/4, -1/8] at 48 kHz, then soft clip
        int32_t comp_r = comp_z1[1] + (comp_z1[1] >> 2) - ((dec_right + comp_z2[1]) >> 3);
        comp_z2[1] = comp_z1[1];
        comp_z1[1] = dec_right;
        int16_t right_out = static_cast<int16_t>(VcssSoftClipper<21, 15, 16>::clip(comp_r));

        StereoSample out;
        out.left = left_out;
        out.right = right_out;
        return out;
    }

private:
    VcssDecimationFilter decimation_filter;
    std::array<int32_t, 2> comp_z1;
    std::array<int32_t, 2> comp_z2;
};
