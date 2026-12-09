#pragma once

#include <cstdint>
#include "vcss_voice.h"

// Vintage Computer Sound Synthesizer (VCSS) Control Latch & Register Decoder
// Mirrors rtl/vcss_control_latch.sv: applies (+1) logarithmic register
// latching/clamping and unpacks the 256-byte VCSS register file into
// VcssVoice::VoiceConfig and VcssVoice::TimbreConfig structures.
class VcssControlLatch {
public:
    static inline uint8_t latch_level6(uint8_t raw) {
        uint8_t val = raw & 0x3F;
        return (val == 0) ? 0 : static_cast<uint8_t>(val + 1);
    }

    static inline uint8_t latch_mixer8(uint8_t val) {
        if (val == 0) return 0;
        if (val >= 71) return 72;
        return static_cast<uint8_t>(val + 1);
    }

    static inline uint8_t latch_drive7(uint8_t raw) {
        uint8_t val = raw & 0x7F;
        if (val == 0) return 0;
        if (val == 127) return 127;
        return static_cast<uint8_t>(val + 1);
    }

    static inline uint16_t latch_depth8(uint8_t val) {
        return (val == 0) ? 0u : (static_cast<uint16_t>(val) + 1u);
    }

    static inline void decode_voice(
        const uint8_t* regs,
        uint8_t voice,
        VcssVoice::VoiceConfig& vcfg,
        uint8_t& timbre_select,
        uint8_t& left_level,
        uint8_t& right_level
    ) {
        uint16_t vbase = 0x40 + ((voice & 7) * 8);
        vcfg.pitch = regs[vbase + 0] | (static_cast<uint16_t>(regs[vbase + 1]) << 8);
        timbre_select = regs[vbase + 2] & 0x03;
        vcfg.portamento = (regs[vbase + 2] >> 2) & 0x3F;
        vcfg.velocity = regs[vbase + 3] & 0x7F;
        vcfg.legato = (regs[vbase + 3] & 0x80) != 0;
        vcfg.voice_mod = static_cast<int8_t>(regs[vbase + 7]);

        left_level = latch_mixer8(regs[vbase + 4]);
        right_level = latch_mixer8(regs[vbase + 5]);
    }

    static inline void decode_timbre(
        const uint8_t* regs,
        uint8_t timbre_select,
        VcssVoice::TimbreConfig& tcfg
    ) {
        uint16_t tbase = 0x80 + ((timbre_select & 0x03) * 32);

        tcfg.osc1_shape = regs[tbase + 0] & 0x0F;
        tcfg.osc1_wave = (regs[tbase + 0] >> 4) & 0x0F;
        tcfg.osc1_attack = regs[tbase + 1] & 0x3F;
        tcfg.osc1_decay = regs[tbase + 2] & 0x3F;
        tcfg.osc1_sustain = latch_level6(regs[tbase + 3]);
        tcfg.osc1_eg_mode = (regs[tbase + 3] >> 6) & 0x03;
        tcfg.osc1_release = regs[tbase + 4] & 0x3F;
        tcfg.osc1_level = latch_level6(regs[tbase + 5]);
        tcfg.osc1_mode = (regs[tbase + 5] >> 6) & 0x03;

        tcfg.osc2_detune = static_cast<int16_t>(regs[tbase + 6] | (static_cast<uint16_t>(regs[tbase + 7]) << 8));
        tcfg.osc2_shape = regs[tbase + 8] & 0x0F;
        tcfg.osc2_wave = (regs[tbase + 8] >> 4) & 0x0F;
        tcfg.osc2_attack = regs[tbase + 9] & 0x3F;
        tcfg.osc2_decay = regs[tbase + 10] & 0x3F;
        tcfg.osc2_sustain = latch_level6(regs[tbase + 11]);
        tcfg.osc2_eg_mode = (regs[tbase + 11] >> 6) & 0x03;
        tcfg.osc2_release = regs[tbase + 12] & 0x3F;
        tcfg.osc2_level = latch_level6(regs[tbase + 13]);
        tcfg.osc2_mode = (regs[tbase + 13] >> 6) & 0x03;

        tcfg.freq_mod_depth = latch_depth8(regs[tbase + 14]);
        tcfg.feedback_depth = latch_depth8(regs[tbase + 15]);
        tcfg.noise_level = latch_level6(regs[tbase + 16]);
        tcfg.ring_level = latch_level6(regs[tbase + 17]);

        tcfg.hard_sync = (regs[tbase + 18] & 0x01) != 0;
        tcfg.eg2_cycle = (regs[tbase + 18] & 0x02) != 0;
        tcfg.noise_mode = (regs[tbase + 18] & 0x04) != 0;
        tcfg.ring_mode = (regs[tbase + 18] & 0x08) != 0;
        tcfg.osc2_octave = static_cast<int8_t>(static_cast<int8_t>(regs[tbase + 18] & 0xF0) >> 4);

        tcfg.filter_type = regs[tbase + 19] & 0x07;
        tcfg.filter_enable = (regs[tbase + 19] & 0x80) != 0;
        tcfg.filter_stage = (regs[tbase + 19] & 0x40) != 0 ? 1 : 0;
        tcfg.filter_cutoff = regs[tbase + 20];
        tcfg.filter_resonance = regs[tbase + 21];
        tcfg.filter_drive = latch_drive7(regs[tbase + 22]);
        tcfg.eg2_dest = regs[tbase + 23];

        tcfg.entry1_route = regs[tbase + 24];
        tcfg.entry1_depth = static_cast<int8_t>(regs[tbase + 25]);
        tcfg.entry2_route = regs[tbase + 26];
        tcfg.entry2_depth = static_cast<int8_t>(regs[tbase + 27]);
        tcfg.entry3_route = regs[tbase + 28];
        tcfg.entry3_depth = static_cast<int8_t>(regs[tbase + 29]);
        tcfg.entry4_route = regs[tbase + 30];
        tcfg.entry4_depth = static_cast<int8_t>(regs[tbase + 31]);
    }

    static inline uint8_t encode_voice_status(
        uint16_t eg1_level,
        uint8_t eg1_stage,
        uint8_t timbre_select
    ) {
        uint8_t level_nibble = static_cast<uint8_t>((eg1_level >> 7) & 0x0F);
        uint8_t stage = eg1_stage & 0x03;
        uint8_t timbre = timbre_select & 0x03;
        return static_cast<uint8_t>((level_nibble << 4) | (stage << 2) | timbre);
    }
};
