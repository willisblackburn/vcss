#pragma once

#include <cstdint>
#include <array>
#include "vcss_log_to_linear.h"
#include "vcss_soft_clipper.h"

// VC83 VCSS Digital Filter (Chamberlin SVF)
// Implements a 2-stage Chamberlin State Variable Filter with soft-clipping in the feedback path.
// Maintains state independently for each of the 8 voice channels in Q3.18 format.
class VcssFilter {
public:
    VcssFilter() {
        reset();
    }

    void reset() {
        lp_state[0].fill(0);
        lp_state[1].fill(0);
        bp_state[0].fill(0);
        bp_state[1].fill(0);
    }

    static inline int32_t clamp21(int32_t val) {
        if (val > 1048575) {
            return 1048575;
        } else if (val < -1048576) {
            return -1048576;
        }
        return val;
    }

    static inline int32_t select_tap(int32_t lp,
                                     int32_t bp,
                                     int32_t hp,
                                     uint8_t filter_type,
                                     bool is_final_stage) {
        switch (filter_type & 7) {
            case 0: // Lowpass
                return lp;
            case 1: // Highpass
                return hp;
            case 2: // Bandpass
                return bp;
            case 3: // Notch (LP + HP)
                return clamp21(lp + hp);
            case 4: // Allpass (LP - BP + HP)
                return clamp21(lp - bp + hp);
            case 5: // Peak (2 * BP on final stage, unity BP when feeding Stage 1)
                return is_final_stage ? clamp21(bp << 1) : bp;
            default:
                return 0;
        }
    }

    int32_t step(uint8_t voice,
                 int16_t signal_i,
                 uint8_t cutoff,
                 uint8_t resonance,
                 uint8_t filter_type,
                 uint8_t stage_select = 1) {
        voice &= 7;

        // Cutoff coefficient: ULQ3.5+8 mapped to UQ0.11 via 2-stage DSP polynomial
        uint16_t a_val = static_cast<uint16_t>(
            VcssLogToLinear<3, 5, 8, 11, 11, 2, true, true>::convert(cutoff) & 0x7FFu);

        // Resonance coefficient: linear UQ1.7 shifted left 1 to UQ1.8, d = 2.0 - resonance_val
        uint16_t d_val = static_cast<uint16_t>(512 - ((static_cast<uint16_t>(resonance) << 1) & 0x1FFu));

        // --- Stage 0 ---
        // Input converted from Q1.15 to Q3.18 format by shifting left by 3 bits
        int32_t stage_0_in = clamp21(static_cast<int32_t>(signal_i) << 3);

        // Soft-clipping in the bandpass feedback path
        int32_t bp_feedback_0 = VcssSoftClipper<21, 18, 16>::clip(bp_state[0][voice]);

        // Sub-cycle 0:
        int32_t bp_scaled_full_0 = static_cast<int32_t>(d_val) * bp_feedback_0;
        int32_t bp_scaled_wide_0 = (bp_scaled_full_0 + 128) >> 8;
        int32_t bp_scaled_0 = clamp21(bp_scaled_wide_0);

        int32_t highpass_wide_0 = stage_0_in - lp_state[0][voice] - bp_scaled_0;
        int32_t highpass_0 = clamp21(highpass_wide_0);

        // Sub-cycle 1:
        int32_t hp_to_bp_full_0 = static_cast<int32_t>(a_val) * highpass_0;
        int32_t hp_to_bp_wide_0 = (hp_to_bp_full_0 + 1024) >> 11;
        int32_t hp_to_bp_0 = clamp21(hp_to_bp_wide_0);

        int32_t next_bandpass_0 = clamp21(bp_state[0][voice] + hp_to_bp_0);

        // Sub-cycle 2:
        int32_t bp_to_lp_full_0 = static_cast<int32_t>(a_val) * next_bandpass_0;
        int32_t bp_to_lp_wide_0 = (bp_to_lp_full_0 + 1024) >> 11;
        int32_t bp_to_lp_0 = clamp21(bp_to_lp_wide_0);

        int32_t next_lowpass_0 = clamp21(lp_state[0][voice] + bp_to_lp_0);

        // --- Stage 1 ---
        // Input to stage 1 is stage 0's post-update mode-selected tap output
        bool final_is_stage0 = ((stage_select & 1) == 0);
        int32_t stage_0_tap = select_tap(next_lowpass_0, next_bandpass_0, highpass_0,
                                         filter_type, final_is_stage0);
        int32_t stage_1_in = stage_0_tap;

        int32_t bp_feedback_1 = VcssSoftClipper<21, 18, 16>::clip(bp_state[1][voice]);

        // Sub-cycle 0:
        int32_t bp_scaled_full_1 = static_cast<int32_t>(d_val) * bp_feedback_1;
        int32_t bp_scaled_wide_1 = (bp_scaled_full_1 + 128) >> 8;
        int32_t bp_scaled_1 = clamp21(bp_scaled_wide_1);

        int32_t highpass_wide_1 = stage_1_in - lp_state[1][voice] - bp_scaled_1;
        int32_t highpass_1 = clamp21(highpass_wide_1);

        // Sub-cycle 1:
        int32_t hp_to_bp_full_1 = static_cast<int32_t>(a_val) * highpass_1;
        int32_t hp_to_bp_wide_1 = (hp_to_bp_full_1 + 1024) >> 11;
        int32_t hp_to_bp_1 = clamp21(hp_to_bp_wide_1);

        int32_t next_bandpass_1 = clamp21(bp_state[1][voice] + hp_to_bp_1);

        // Sub-cycle 2:
        int32_t bp_to_lp_full_1 = static_cast<int32_t>(a_val) * next_bandpass_1;
        int32_t bp_to_lp_wide_1 = (bp_to_lp_full_1 + 1024) >> 11;
        int32_t bp_to_lp_1 = clamp21(bp_to_lp_wide_1);

        int32_t next_lowpass_1 = clamp21(lp_state[1][voice] + bp_to_lp_1);

        // Update state registers
        lp_state[0][voice] = next_lowpass_0;
        bp_state[0][voice] = next_bandpass_0;
        lp_state[1][voice] = next_lowpass_1;
        bp_state[1][voice] = next_bandpass_1;

        if (final_is_stage0) {
            return stage_0_tap;
        }
        return select_tap(next_lowpass_1, next_bandpass_1, highpass_1, filter_type, true);
    }

    int32_t get_lowpass(uint8_t voice, uint8_t stage = 0) const {
        return lp_state[stage & 1][voice & 7];
    }

    int32_t get_bandpass(uint8_t voice, uint8_t stage = 0) const {
        return bp_state[stage & 1][voice & 7];
    }

    void set_state(uint8_t voice, int32_t lp, int32_t bp, uint8_t stage = 0) {
        lp_state[stage & 1][voice & 7] = clamp21(lp);
        bp_state[stage & 1][voice & 7] = clamp21(bp);
    }

private:
    std::array<std::array<int32_t, 8>, 2> lp_state;
    std::array<std::array<int32_t, 8>, 2> bp_state;
};
