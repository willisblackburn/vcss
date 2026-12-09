#pragma once

#include <cstdint>
#include <array>

// VC83 VCSS Modulation Matrix
// Evaluates the 4 timbre-defined mod matrix entries sequentially in signed 17-bit Q2.15
// Standard Potentiometer space (32768 = 1.0 exact).
class VcssModMatrix {
public:
    struct Sources {
        uint32_t rate = 0;         // 24-bit UQ0.24
        uint8_t  velocity = 0;     // 7-bit (0..127)
        int16_t  random = 0;       // Q1.15
        uint16_t eg1 = 0;          // 15-bit UQ1.14 (0..16384)
        uint16_t eg2 = 0;          // 15-bit UQ1.14 (0..16384)
        int16_t  lfo1 = 0;         // Q1.15
        int16_t  lfo2 = 0;         // Q1.15
        int16_t  osc2 = 0;         // Q1.15
        int16_t  noise = 0;        // Q1.15
        int8_t   voice_mod = 0;    // Signed 8-bit (-128..+127)
        int8_t   mod_control1 = 0; // Signed 8-bit (-128..+127)
        int8_t   mod_control2 = 0; // Signed 8-bit (-128..+127)
        int8_t   mod_control3 = 0; // Signed 8-bit (-128..+127)
        int8_t   mod_control4 = 0; // Signed 8-bit (-128..+127)
    };

    struct InitialDestinations {
        uint8_t  osc1_level = 0;          // 7-bit DUF4.3+8 (0..64)
        uint8_t  osc2_level = 0;          // 7-bit DUF4.3+8 (0..64)
        uint8_t  osc1_shape = 0;          // 4-bit (0..15)
        uint8_t  osc2_shape = 0;          // 4-bit (0..15)
        uint16_t freq_mod_depth = 0;      // 9-bit DUF4.5+6 (0..256)
        uint16_t feedback_depth = 0;      // 9-bit DUF4.5+7 (0..256)
        uint8_t  filter_cutoff = 0;       // 8-bit DUF3.5+8 (0..255)
        uint8_t  filter_resonance = 0;    // 8-bit DUF1.7+1 (0..255)
        uint8_t  filter_drive = 0;        // 7-bit DUF4.3+8 (0..127, capped at 96)
        int16_t  initial_osc2_detune = 0; // 16-bit signed Q1.15 (-32768..+32767)
    };

    struct MatrixEntries {
        uint8_t entry1_route = 0;
        int8_t  entry1_depth = 0;
        uint8_t entry2_route = 0;
        int8_t  entry2_depth = 0;
        uint8_t entry3_route = 0;
        int8_t  entry3_depth = 0;
        uint8_t entry4_route = 0;
        int8_t  entry4_depth = 0;
    };

    struct Outputs {
        uint16_t voice_level = 0;      // 11-bit DUF4.7+8 (0..1024)
        uint8_t  osc1_level = 0;       // 7-bit DUF4.3+8 (0..64)
        uint8_t  osc2_level = 0;       // 7-bit DUF4.3+8 (0..64)
        uint8_t  osc1_shape = 0;       // 8-bit (0..255)
        uint8_t  osc2_shape = 0;       // 8-bit (0..255)
        uint16_t freq_mod_depth = 0;   // 9-bit DUF4.5+6 (0..256)
        uint16_t feedback_depth = 0;   // 9-bit DUF4.5+7 (0..256)
        uint8_t  filter_cutoff = 0;    // 8-bit DUF3.5+8 (0..255)
        uint8_t  filter_resonance = 0; // 8-bit DUF1.7+1 (0..255)
        uint8_t  filter_drive = 0;     // 7-bit DUF4.3+8 (0..96)
        int32_t  pitch = 0;            // Signed 17-bit Q2.15 (-32768..+32768)
        int32_t  osc1_detune = 0;      // Signed 17-bit Q2.15 (-32768..+32768)
        int32_t  osc2_detune = 0;      // Signed 17-bit Q2.15 (-32768..+32768)
    };

    static int32_t taper_depth(int8_t d) {
        int32_t m = (d < 0) ? -static_cast<int32_t>(d) : static_cast<int32_t>(d);
        int32_t q = (m == 0) ? 0 : (m >= 127) ? 32768 : ((m * (m + 2)) << 1);
        return (d < 0) ? -q : q;
    }

    static int32_t scale_ctrl8(int8_t c) {
        int32_t m = (c < 0) ? -static_cast<int32_t>(c) : static_cast<int32_t>(c);
        int32_t mag = (m >= 127) ? 32768 : (((m & 0x7F) << 8) | ((m & 0x7F) << 1) | ((m >> 6) & 1));
        return (c < 0) ? -mag : mag;
    }

    static int32_t scale_signal16(int16_t sig) {
        return (sig == 32767) ? 32768 : static_cast<int32_t>(sig);
    }

    static int32_t scale_pitch_rate(uint32_t r) {
        r &= 0xFFFFFFu;
        if (r == 0u) {
            return 0;
        }
        int k = 0;
        for (int i = 0; i < 24; ++i) {
            if ((r >> i) & 1u) {
                k = i;
            }
        }
        uint32_t norm = (r << (23 - k)) & 0xFFFFFFu;
        int32_t log2_raw = (k << 13) + static_cast<int32_t>((norm >> 10) & 0x1FFFu);
        int32_t diff = log2_raw - 134312;
        if (diff < -32768) return -32768;
        if (diff > 32768)  return 32768;
        return diff;
    }

    static int32_t scale_velocity(uint8_t vel) {
        uint32_t v = vel & 0x7Fu;
        return (v == 127u) ? 32768 : static_cast<int32_t>((v << 8) | (v << 1) | (v >> 6));
    }

    static int32_t scale_vel_inv(uint8_t vel) {
        uint32_t v = vel & 0x7Fu;
        if (v == 0u || v == 127u) return 0;
        if (v == 1u) return 32768;
        uint32_t inv = 127u - v;
        return static_cast<int32_t>((inv << 8) + (inv << 2) + (inv >> 4));
    }

    static int32_t expand_u8(uint8_t val) {
        return (val == 255u) ? 32768 : static_cast<int32_t>((static_cast<uint32_t>(val) << 7) | (val >> 1));
    }

    static int32_t expand_drive(uint8_t val) {
        uint32_t drv = val & 0x7Fu;
        if (drv > 96u) drv = 96u;
        return (drv == 96u) ? 32768 : static_cast<int32_t>((drv * 683u) >> 1);
    }

    static Outputs evaluate(const Sources& src,
                            const InitialDestinations& init_dest,
                            const MatrixEntries& entries) {
        std::array<int32_t, 16> destinations{};
        destinations[0]  = 0;
        destinations[1]  = 32768;
        destinations[2]  = static_cast<int32_t>(init_dest.osc1_level & 0x7Fu) << 9;
        destinations[3]  = static_cast<int32_t>(init_dest.osc2_level & 0x7Fu) << 9;
        destinations[4]  = static_cast<int32_t>(init_dest.osc1_shape & 0x0Fu) << 11;
        destinations[5]  = static_cast<int32_t>(init_dest.osc2_shape & 0x0Fu) << 11;
        destinations[6]  = static_cast<int32_t>(init_dest.freq_mod_depth & 0x1FFu) << 7;
        destinations[7]  = static_cast<int32_t>(init_dest.feedback_depth & 0x1FFu) << 7;
        destinations[8]  = expand_u8(init_dest.filter_cutoff);
        destinations[9]  = expand_u8(init_dest.filter_resonance);
        destinations[10] = expand_drive(init_dest.filter_drive);
        destinations[11] = taper_depth(entries.entry2_depth);
        destinations[12] = taper_depth(entries.entry4_depth);
        destinations[13] = 0;
        destinations[14] = 0;
        destinations[15] = static_cast<int32_t>(init_dest.initial_osc2_detune);

        auto get_source = [&](uint8_t idx) -> int32_t {
            switch (idx & 0x0F) {
                case 0:  return 0;
                case 1:  return scale_pitch_rate(src.rate);
                case 2:  return scale_velocity(src.velocity);
                case 3:  return scale_vel_inv(src.velocity);
                case 4:  return scale_signal16(src.random);
                case 5:  return static_cast<int32_t>(src.eg1 & 0x7FFFu) << 1;
                case 6:  return static_cast<int32_t>(src.eg2 & 0x7FFFu) << 1;
                case 7:  return scale_signal16(src.lfo1);
                case 8:  return scale_signal16(src.lfo2);
                case 9:  return scale_signal16(src.osc2);
                case 10: return scale_signal16(src.noise);
                case 11: return scale_ctrl8(src.voice_mod);
                case 12: return scale_ctrl8(src.mod_control1);
                case 13: return scale_ctrl8(src.mod_control2);
                case 14: return scale_ctrl8(src.mod_control3);
                case 15: return scale_ctrl8(src.mod_control4);
                default: return 0;
            }
        };

        for (int step = 0; step < 4; ++step) {
            uint8_t route;
            int32_t active_depth;

            switch (step) {
                case 0:
                    route = entries.entry1_route;
                    active_depth = taper_depth(entries.entry1_depth);
                    break;
                case 1:
                    route = entries.entry2_route;
                    active_depth = destinations[11];
                    break;
                case 2:
                    route = entries.entry3_route;
                    active_depth = taper_depth(entries.entry3_depth);
                    break;
                case 3:
                default:
                    route = entries.entry4_route;
                    active_depth = destinations[12];
                    break;
            }

            uint8_t src_idx = route & 0x0F;
            uint8_t dest_idx = (route >> 4) & 0x0F;

            int32_t S = get_source(src_idx);
            int32_t P = destinations[dest_idx];

            // S * active_depth in [-32768, +32768]^2 fits within signed 32-bit int32_t (max +2^30)
            int32_t mod_delta = (S * active_depth) >> 15;
            int32_t P_sum = P + mod_delta;

            int32_t P_new;
            if (dest_idx >= 1 && dest_idx <= 10) {
                if (P_sum < 0) {
                    P_new = 0;
                } else if (P_sum > 32768) {
                    P_new = 32768;
                } else {
                    P_new = P_sum;
                }
            } else {
                if (P_sum < -32768) {
                    P_new = -32768;
                } else if (P_sum > 32768) {
                    P_new = 32768;
                } else {
                    P_new = P_sum;
                }
            }

            destinations[dest_idx] = P_new;
        }

        Outputs out;
        out.voice_level      = static_cast<uint16_t>((destinations[1] >> 5) & 0x7FFu);
        out.osc1_level       = static_cast<uint8_t>((destinations[2] >> 9) & 0x7Fu);
        out.osc2_level       = static_cast<uint8_t>((destinations[3] >> 9) & 0x7Fu);
        out.osc1_shape       = (destinations[4] >= 32768) ? 255u : static_cast<uint8_t>((destinations[4] >> 7) & 0xFFu);
        out.osc2_shape       = (destinations[5] >= 32768) ? 255u : static_cast<uint8_t>((destinations[5] >> 7) & 0xFFu);
        out.freq_mod_depth   = static_cast<uint16_t>((destinations[6] >> 7) & 0x1FFu);
        out.feedback_depth   = static_cast<uint16_t>((destinations[7] >> 7) & 0x1FFu);
        out.filter_cutoff    = (destinations[8] >= 32768) ? 255u : static_cast<uint8_t>((destinations[8] >> 7) & 0xFFu);
        out.filter_resonance = (destinations[9] >= 32768) ? 255u : static_cast<uint8_t>((destinations[9] >> 7) & 0xFFu);
        uint32_t drive_scaled = static_cast<uint32_t>(destinations[10] & 0xFFFF) * 3u + 2u;
        out.filter_drive     = static_cast<uint8_t>((drive_scaled >> 10) & 0x7Fu);
        out.pitch            = destinations[13];
        out.osc1_detune      = destinations[14];
        out.osc2_detune      = destinations[15];

        return out;
    }
};
