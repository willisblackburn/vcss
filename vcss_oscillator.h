#pragma once

#include <cstdint>
#include <array>
#include "vcss_waveform_generator.h"

// VC83 Audio Oscillator
// Generates built-in morphable waveforms (Sine, Triangle, Saw, Square)
// and reads from 4 KB RAM-based waveforms (256, 512, 1024, 2048, or 4096 bytes).
// Supports phase modulation, hard sync, and single-pass one-shot playback.
// Uses a 30-bit UQ6.24 phase accumulator (4-bit page index + UQ2.24 256-byte cycle phase).
class VcssOscillator {
public:
    VcssOscillator() {
        reset();
    }

    void reset() {
        phase.fill(0);
        done.fill(false);
    }

    int16_t step(uint8_t voice,
                 uint32_t rate,
                 uint8_t wave,
                 uint8_t shape,
                 int16_t mod_in,
                 bool sync_in,
                 const uint8_t* wave_ram,
                 bool& sync_out,
                 bool& half_sync_out,
                 bool reset_in = false,
                 bool one_shot = false,
                 bool load_rand = false,
                 uint32_t rand_bits = 0) {
        voice &= 7;
        uint32_t current_phase = phase[voice] & 0x3FFFFFFFu; // 30-bit UQ6.24
        bool reset_zero = reset_in || sync_in;
        bool phase_override = reset_zero || load_rand;
        uint32_t stepped_phase = (current_phase + (rate & 0xFFFFFFu)) & 0x3FFFFFFFu;

        uint8_t page_mask = 0;
        uint32_t wrap_bit_mask = 1u << 25;
        if ((wave & 0x0Cu) == 0x0Cu) {
            switch (wave & 0x03u) {
                case 0:
                    page_mask = 0x1u;
                    wrap_bit_mask = 1u << 26;
                    break;
                case 1:
                    page_mask = 0x3u;
                    wrap_bit_mask = 1u << 27;
                    break;
                case 2:
                    page_mask = 0x7u;
                    wrap_bit_mask = 1u << 28;
                    break;
                case 3:
                    page_mask = 0xFu;
                    wrap_bit_mask = 1u << 29;
                    break;
            }
        }

        bool current_done = done[voice];
        bool wrap_detected = ((current_phase & wrap_bit_mask) != 0) && ((stepped_phase & wrap_bit_mask) == 0);
        bool next_done = one_shot && !phase_override && (current_done || wrap_detected);
        uint32_t random_phase = ((((rand_bits >> 13) & 0x0Fu) & page_mask) << 26) | ((rand_bits & 0xFFFFu) << 10);
        uint32_t next_phase = reset_zero ? 0u : (load_rand ? random_phase : stepped_phase);

        // Sync out when bit 25 falls from 1 to 0 (256-byte phase 1.0 crossing)
        sync_out = !phase_override && !next_done &&
                   ((current_phase & 0x02000000u) != 0) && ((stepped_phase & 0x02000000u) == 0);
        // Half sync out when bit 25 rises from 0 to 1 (256-byte phase 0.5 crossing)
        half_sync_out = !phase_override && !next_done &&
                        ((current_phase & 0x02000000u) == 0) && ((stepped_phase & 0x02000000u) != 0);

        phase[voice] = next_phase;
        done[voice] = next_done;

        if (next_done) {
            return 0;
        }

        // Mod input is signed Q3.13 (+/- 4.0 cycles), sign-extended to 30-bit UQ6.24 resolution (<<< 13)
        uint32_t phase_mod = (static_cast<uint32_t>(static_cast<int32_t>(mod_in)) << 13) & 0x3FFFFFFFu;
        uint32_t phase_modulated = (next_phase + phase_mod) & 0x3FFFFFFFu;

        if ((wave & 0x08u) == 0) {
            // Built-in waveform (phase[25:2] = UQ0.24 single-cycle phase, full 8-bit shape)
            uint32_t wave_phase = (phase_modulated >> 2) & 0xFFFFFFu;
            return VcssWaveformGenerator::generate(wave_phase, wave & 3u, shape);
        } else {
            // RAM waveform (shape[7:4] selects start_page)
            if (!wave_ram) {
                return 0;
            }
            uint8_t page = (((shape >> 4) & 0x0Fu) + ((phase_modulated >> 26) & page_mask)) & 0x0Fu;
            uint16_t wram_adr = (static_cast<uint16_t>(page) << 8) |
                                static_cast<uint16_t>((phase_modulated >> 18) & 0xFFu);
            uint8_t b = wave_ram[wram_adr & 0xFFFu];
            // Sign-expand 8-bit signed (Q1.7) by repeating fraction bits:
            // {b[7], b[6:0], b[6:0], b[6]}
            uint16_t ram_val = ((b & 0x80) ? 0x8000 : 0) |
                               ((b & 0x7F) << 8) |
                               ((b & 0x7F) << 1) |
                               ((b >> 6) & 1);
            return static_cast<int16_t>(ram_val);
        }
    }

    uint32_t get_phase(uint8_t voice) const {
        return phase[voice & 7];
    }

    void set_phase(uint8_t voice, uint32_t val) {
        phase[voice & 7] = val & 0x3FFFFFFFu;
    }

    bool is_done(uint8_t voice) const {
        return done[voice & 7];
    }

    void set_done(uint8_t voice, bool val) {
        done[voice & 7] = val;
    }

private:
    std::array<uint32_t, 8> phase;
    std::array<bool, 8> done;
};
