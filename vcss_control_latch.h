#pragma once

#include <cstdint>
#include "vcss_registers.h"
#include "vcss_voice.h"

// Vintage Computer Sound Synthesizer (VCSS) Control Latch & Register Decoder
// Mirrors rtl/vcss_control_latch.sv: applies (+1) logarithmic register
// latching/clamping and unpacks the 256-byte VCSS register file into
// VcssVoice::VoiceConfig and VcssVoice::TimbreConfig structures.
class VcssControlLatch {
public:
    static inline uint8_t latch_level6(uint8_t raw) {
        uint8_t val = raw & vcss::TIMBRE_LEVEL_MASK;
        return (val == 0) ? 0 : static_cast<uint8_t>(val + 1);
    }

    static inline uint8_t latch_mixer8(uint8_t val) {
        if (val == 0) return 0;
        if (val >= vcss::MIXER_LEVEL_MAX) return vcss::MIXER_LEVEL_LATCHED_MAX;
        return static_cast<uint8_t>(val + 1);
    }

    static inline uint8_t latch_drive7(uint8_t raw) {
        uint8_t val = raw & vcss::FILTER_DRIVE_MASK;
        if (val == 0) return 0;
        if (val == vcss::FILTER_DRIVE_MASK) return vcss::FILTER_DRIVE_MASK;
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
        const uint8_t vbase = vcss::voice_base_addr(voice);
        vcfg.pitch = regs[vbase + vcss::VOICE_PITCH_LO_OFFSET.offset]
                   | (static_cast<uint16_t>(regs[vbase + vcss::VOICE_PITCH_HI_OFFSET.offset]) << 8);
        const uint8_t style = regs[vbase + vcss::VOICE_TIMBRE_STYLE_OFFSET.offset];
        timbre_select = style & vcss::VOICE_TIMBRE_MASK;
        vcfg.portamento = (style >> vcss::VOICE_PORTAMENTO_SHIFT) & vcss::VOICE_PORTAMENTO_MASK;
        const uint8_t vel = regs[vbase + vcss::VOICE_VELOCITY_OFFSET.offset];
        vcfg.velocity = vel & vcss::VOICE_VELOCITY_MASK;
        vcfg.legato = (vel & vcss::VOICE_LEGATO_BIT) != 0;
        vcfg.voice_mod = static_cast<int8_t>(regs[vbase + vcss::VOICE_MOD_OFFSET.offset]);

        left_level = latch_mixer8(regs[vbase + vcss::VOICE_LEFT_LEVEL_OFFSET.offset]);
        right_level = latch_mixer8(regs[vbase + vcss::VOICE_RIGHT_LEVEL_OFFSET.offset]);
    }

    static inline void decode_timbre(
        const uint8_t* regs,
        uint8_t timbre_select,
        VcssVoice::TimbreConfig& tcfg
    ) {
        const uint8_t tbase = vcss::timbre_base_addr(timbre_select);

        const uint8_t osc1_ws = regs[tbase + vcss::TIMBRE_OSC1_WAVE_SHAPE_OFFSET.offset];
        tcfg.osc1_shape = osc1_ws & vcss::TIMBRE_SHAPE_MASK;
        tcfg.osc1_wave = (osc1_ws >> vcss::TIMBRE_WAVE_SHIFT) & vcss::TIMBRE_WAVE_MASK;
        tcfg.osc1_attack = regs[tbase + vcss::TIMBRE_OSC1_ATTACK_OFFSET.offset] & vcss::TIMBRE_EG_RATE_MASK;
        tcfg.osc1_decay = regs[tbase + vcss::TIMBRE_OSC1_DECAY_OFFSET.offset] & vcss::TIMBRE_EG_RATE_MASK;
        const uint8_t osc1_sus = regs[tbase + vcss::TIMBRE_OSC1_SUSTAIN_OFFSET.offset];
        tcfg.osc1_sustain = latch_level6(osc1_sus);
        tcfg.osc1_eg_mode = (osc1_sus >> vcss::TIMBRE_EG_MODE_SHIFT) & vcss::TIMBRE_EG_MODE_MASK;
        tcfg.osc1_release = regs[tbase + vcss::TIMBRE_OSC1_RELEASE_OFFSET.offset] & vcss::TIMBRE_EG_RATE_MASK;
        const uint8_t osc1_lvl = regs[tbase + vcss::TIMBRE_OSC1_LEVEL_OFFSET.offset];
        tcfg.osc1_level = latch_level6(osc1_lvl);
        tcfg.osc1_mode = (osc1_lvl >> vcss::TIMBRE_OSC_MODE_SHIFT) & vcss::TIMBRE_OSC_MODE_MASK;

        tcfg.osc2_detune = static_cast<int16_t>(
            regs[tbase + vcss::TIMBRE_OSC2_DETUNE_LO_OFFSET.offset]
            | (static_cast<uint16_t>(regs[tbase + vcss::TIMBRE_OSC2_DETUNE_HI_OFFSET.offset]) << 8)
        );
        const uint8_t osc2_ws = regs[tbase + vcss::TIMBRE_OSC2_WAVE_SHAPE_OFFSET.offset];
        tcfg.osc2_shape = osc2_ws & vcss::TIMBRE_SHAPE_MASK;
        tcfg.osc2_wave = (osc2_ws >> vcss::TIMBRE_WAVE_SHIFT) & vcss::TIMBRE_WAVE_MASK;
        tcfg.osc2_attack = regs[tbase + vcss::TIMBRE_OSC2_ATTACK_OFFSET.offset] & vcss::TIMBRE_EG_RATE_MASK;
        tcfg.osc2_decay = regs[tbase + vcss::TIMBRE_OSC2_DECAY_OFFSET.offset] & vcss::TIMBRE_EG_RATE_MASK;
        const uint8_t osc2_sus = regs[tbase + vcss::TIMBRE_OSC2_SUSTAIN_OFFSET.offset];
        tcfg.osc2_sustain = latch_level6(osc2_sus);
        tcfg.osc2_eg_mode = (osc2_sus >> vcss::TIMBRE_EG_MODE_SHIFT) & vcss::TIMBRE_EG_MODE_MASK;
        tcfg.osc2_release = regs[tbase + vcss::TIMBRE_OSC2_RELEASE_OFFSET.offset] & vcss::TIMBRE_EG_RATE_MASK;
        const uint8_t osc2_lvl = regs[tbase + vcss::TIMBRE_OSC2_LEVEL_OFFSET.offset];
        tcfg.osc2_level = latch_level6(osc2_lvl);
        tcfg.osc2_mode = (osc2_lvl >> vcss::TIMBRE_OSC_MODE_SHIFT) & vcss::TIMBRE_OSC_MODE_MASK;

        tcfg.freq_mod_depth = latch_depth8(regs[tbase + vcss::TIMBRE_FM_DEPTH_OFFSET.offset]);
        tcfg.feedback_depth = latch_depth8(regs[tbase + vcss::TIMBRE_FEEDBACK_DEPTH_OFFSET.offset]);
        tcfg.noise_level = latch_level6(regs[tbase + vcss::TIMBRE_NOISE_LEVEL_OFFSET.offset]);
        tcfg.ring_level = latch_level6(regs[tbase + vcss::TIMBRE_RING_LEVEL_OFFSET.offset]);

        const uint8_t opts = regs[tbase + vcss::TIMBRE_OPTIONS_OFFSET.offset];
        tcfg.hard_sync = (opts & vcss::OPT_HARD_SYNC_BIT) != 0;
        tcfg.eg2_cycle = (opts & vcss::OPT_EG2_CYCLE_BIT) != 0;
        tcfg.noise_mode = (opts & vcss::OPT_NOISE_MODE_BIT) != 0;
        tcfg.ring_mode = (opts & vcss::OPT_RING_MODE_BIT) != 0;
        tcfg.osc2_octave = static_cast<int8_t>(
            static_cast<int8_t>(opts & vcss::OPT_OSC2_OCTAVE_MASK) >> vcss::OPT_OSC2_OCTAVE_SHIFT
        );

        const uint8_t fmode = regs[tbase + vcss::TIMBRE_FILTER_MODE_OFFSET.offset];
        tcfg.filter_type = fmode & vcss::FILTER_TYPE_MASK;
        tcfg.filter_enable = (fmode & vcss::FILTER_ENABLE_BIT) != 0;
        tcfg.filter_stage = (fmode & vcss::FILTER_STAGE_BIT) != 0 ? 1 : 0;
        tcfg.filter_cutoff = regs[tbase + vcss::TIMBRE_FILTER_CUTOFF_OFFSET.offset];
        tcfg.filter_resonance = regs[tbase + vcss::TIMBRE_FILTER_RESONANCE_OFFSET.offset];
        tcfg.filter_drive = latch_drive7(regs[tbase + vcss::TIMBRE_FILTER_DRIVE_OFFSET.offset]);
        tcfg.eg2_dest = regs[tbase + vcss::TIMBRE_EG2_DEST_OFFSET.offset];

        tcfg.entry1_route = regs[tbase + vcss::TIMBRE_MOD1_ROUTE_OFFSET.offset];
        tcfg.entry1_depth = static_cast<int8_t>(regs[tbase + vcss::TIMBRE_MOD1_DEPTH_OFFSET.offset]);
        tcfg.entry2_route = regs[tbase + vcss::TIMBRE_MOD2_ROUTE_OFFSET.offset];
        tcfg.entry2_depth = static_cast<int8_t>(regs[tbase + vcss::TIMBRE_MOD2_DEPTH_OFFSET.offset]);
        tcfg.entry3_route = regs[tbase + vcss::TIMBRE_MOD3_ROUTE_OFFSET.offset];
        tcfg.entry3_depth = static_cast<int8_t>(regs[tbase + vcss::TIMBRE_MOD3_DEPTH_OFFSET.offset]);
        tcfg.entry4_route = regs[tbase + vcss::TIMBRE_MOD4_ROUTE_OFFSET.offset];
        tcfg.entry4_depth = static_cast<int8_t>(regs[tbase + vcss::TIMBRE_MOD4_DEPTH_OFFSET.offset]);
    }

    static inline uint8_t encode_voice_status(
        uint16_t eg1_level,
        uint8_t eg1_stage,
        uint8_t timbre_select
    ) {
        uint8_t level_nibble = static_cast<uint8_t>((eg1_level >> 7) & 0x0F);
        uint8_t stage = eg1_stage & 0x03;
        uint8_t timbre = timbre_select & vcss::VOICE_TIMBRE_MASK;
        return static_cast<uint8_t>((level_nibble << 4) | (stage << 2) | timbre);
    }
};
