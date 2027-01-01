#pragma once

#include <cstdint>
#include <array>
#include "vcss_drive.h"
#include "vcss_filter.h"
#include "vcss_envelope_generator.h"
#include "vcss_oscillator.h"
#include "vcss_mod_matrix.h"
#include "vcss_log_to_linear.h"

// VC83 Sound Synthesizer Single Voice Channel
// Implements complete voice signal processing pipeline:
// - ADSR Envelope Generators (EG1 amplitude, EG2 modulation)
// - Smooth polynomial exponential detuning approximation
// - Portamento frequency transition
// - 4-entry dynamic Modulation Matrix
// - 4x oversampled audio core (Osc1, Osc2, Noise LFSR, Ring Modulator, Chamberlin SVF, Drive)
// - Decimation and Post-filter VCA
class VcssVoice {
public:
    struct VoiceConfig {
        uint16_t pitch = 0;          // 16-bit phase step
        uint8_t  portamento = 0;     // 4-bit portamento rate
        uint8_t  velocity = 0;       // 7-bit velocity (0 = release/gate low)
        bool     legato = false;     // Legato note trigger
        int8_t   voice_mod = 0;      // Signed 8-bit per-voice controller (Voice +7)
    };

    struct TimbreConfig {
        uint8_t osc1_wave;           // 4-bit wave select
        uint8_t osc1_shape;          // 4-bit shape
        uint8_t osc1_attack;
        uint8_t osc1_decay;
        uint8_t osc1_eg_mode = 0;    // 0=Gated, 1=One-Shot Release, 2=Auto-Release, 3=One-Shot Cut
        uint8_t osc1_sustain;        // 7-bit
        uint8_t osc1_release;
        uint8_t osc1_level;          // 7-bit UQ0.7
        uint8_t osc1_mode = 0;       // 0=Sync, 1=One-shot, 2=Random, 3=Free run

        int16_t osc2_detune;         // 16-bit signed Q1.15
        int8_t  osc2_octave;         // 4-bit signed
        uint8_t osc2_wave;           // 4-bit wave select
        uint8_t osc2_shape;          // 4-bit shape
        uint8_t osc2_attack;
        uint8_t osc2_decay;
        uint8_t osc2_eg_mode = 0;    // 0=Gated, 1=One-Shot Release, 2=Auto-Release, 3=One-Shot Cut
        uint8_t osc2_sustain;        // 7-bit
        uint8_t osc2_release;
        uint8_t osc2_level;          // 7-bit UQ0.7
        uint8_t osc2_mode = 0;       // 0=Sync, 1=One-shot, 2=Random, 3=Free run

        uint16_t freq_mod_depth;     // 9-bit ULQ4.5+6 (0..256)
        uint16_t feedback_depth;     // 9-bit ULQ4.5+7 (0..256)
        uint8_t noise_level;         // 7-bit ULQ4.3+8
        uint8_t ring_level;          // 7-bit ULQ4.3+8

        uint8_t filter_type;         // 3-bit
        bool    filter_enable;
        uint8_t filter_stage;        // 1-bit (0 = first stage, 1 = second stage)
        uint8_t filter_cutoff;       // 8-bit
        uint8_t filter_resonance;    // 8-bit
        uint8_t filter_drive;        // 8-bit UQ2.6

        bool    hard_sync;
        uint8_t eg2_dest;            // 8-bit routing flags
        bool    eg2_cycle;
        bool    noise_mode = false;  // 0 = 48 kHz tick, 1 = Osc 2 rollover
        bool    ring_mode = false;   // 0 = Osc 1 * Osc 2, 1 = Osc 1 * Noise

        uint8_t entry1_route;
        int8_t  entry1_depth;
        uint8_t entry2_route;
        int8_t  entry2_depth;
        uint8_t entry3_route;
        int8_t  entry3_depth;
        uint8_t entry4_route;
        int8_t  entry4_depth;
    };

    struct ModInputs {
        int16_t lfo1 = 0;
        int16_t lfo2 = 0;
        int8_t  mod_control1 = 0;
        int8_t  mod_control2 = 0;
        int8_t  mod_control3 = 0;
        int8_t  mod_control4 = 0;
    };

    VcssVoice() {
        reset();
    }

    void reset() {
        current_pitch.fill(0);
        target_note.fill(0);
        latched_velocity.fill(0);
        latched_random.fill(0);
        porta_armed.fill(false);
        osc_free_seeded.fill(false);
        lfsr = {
            0x0DF3Au, 0x139D8u, 0x1B6F9u, 0x0A114u,
            0x06753u, 0x1CB7Au, 0x0F299u, 0x0FD70u
        };
        osc2_signal_latched.fill(0);
        osc2_mod_in.fill(0);
        ring_dc_acc.fill(0);
        last_ring_raw.fill(0);
        osc1.reset();
        osc2.reset();
        eg1.reset();
        eg2.reset();
        filter.reset();
    }

    static inline int16_t clamp16(int32_t val) {
        if (val > 32767) {
            return 32767;
        } else if (val < -32768) {
            return -32768;
        }
        return static_cast<int16_t>(val);
    }

    // Evaluates a single voice channel for one audio frame, returning 4 sub-samples at 192 kHz
    std::array<int16_t, 4> step(uint8_t voice,
                                bool note_trigger,
                                const VoiceConfig& vcfg,
                                const TimbreConfig& tcfg,
                                const ModInputs& minp,
                                const uint8_t* wave_ram,
                                uint8_t& phase_irq_events_out) {
        voice &= 7;
        bool note_on = note_trigger && ((vcfg.velocity & 0x7F) != 0);
        bool note_off = note_trigger && ((vcfg.velocity & 0x7F) == 0);
        if (note_on) {
            target_note[voice] = vcfg.pitch;
            latched_velocity[voice] = vcfg.velocity & 0x7F;
        }
        uint16_t eff_target_note = target_note[voice];
        uint8_t eff_velocity = latched_velocity[voice];

        // 1. Portamento arming and ULQ4.20 log-pitch slide calculation
        if (vcfg.portamento == 0) {
            porta_armed[voice] = false;
            current_pitch[voice] = static_cast<uint32_t>(eff_target_note) << 8;
        } else if (note_on && !porta_armed[voice]) {
            porta_armed[voice] = true;
            current_pitch[voice] = static_cast<uint32_t>(eff_target_note) << 8;
        } else {
            int64_t porta_power = 1LL << (vcfg.portamento & 0x0F);
            int64_t target_q20 = static_cast<int64_t>(eff_target_note) << 8;
            int64_t cur_q20 = static_cast<int64_t>(current_pitch[voice]);
            int64_t next_full = (cur_q20 << 16) + (target_q20 - cur_q20) * porta_power;
            current_pitch[voice] = static_cast<uint32_t>((next_full >> 16) & 0xFFFFFFLL);
        }

        // 2. Advance Envelope Generators (EG1 for amplitude, EG2 for modulation)
        VcssEnvelopeGenerator::State prev_eg1_state = eg1.get_state(voice);
        bool note_start = note_on &&
                          (!vcfg.legato ||
                           prev_eg1_state == VcssEnvelopeGenerator::ST_IDLE ||
                           prev_eg1_state == VcssEnvelopeGenerator::ST_RELEASE);
        if (note_start) {
            osc1.set_done(voice, false);
            osc2.set_done(voice, false);
            latched_random[voice] = static_cast<int16_t>((lfsr[voice] >> 1) & 0xFFFF);
        }
        uint8_t osc1_mode = tcfg.osc1_mode & 0x03;
        uint8_t osc2_mode = tcfg.osc2_mode & 0x03;
        bool osc1_one_shot = (osc1_mode == 1);
        bool osc2_one_shot = (osc2_mode == 1);
        bool oneshots_done = !note_start && (osc1_one_shot || osc2_one_shot) &&
                             (!osc1_one_shot || osc1.is_done(voice)) &&
                             (!osc2_one_shot || osc2.is_done(voice));

        uint16_t eg1_level = eg1.step(voice, note_start, note_off, false,
                                      tcfg.osc1_eg_mode & 0x03, oneshots_done, false,
                                      tcfg.osc1_attack & 0x3F, tcfg.osc1_decay & 0x3F,
                                      tcfg.osc1_sustain & 0x7F,
                                      tcfg.osc1_release & 0x3F);

        bool eg1_idle = (eg1.get_state(voice) == VcssEnvelopeGenerator::ST_IDLE);
        uint16_t eg2_level = eg2.step(voice, note_start, note_off, tcfg.eg2_cycle,
                                      tcfg.osc2_eg_mode & 0x03, oneshots_done, eg1_idle,
                                      tcfg.osc2_attack & 0x3F, tcfg.osc2_decay & 0x3F,
                                      tcfg.osc2_sustain & 0x7F,
                                      tcfg.osc2_release & 0x3F);

        // 3. Current per-voice LFSR noise and linear-decoded EGs for modulation matrix
        int16_t mod_noise_signal = static_cast<int16_t>((lfsr[voice] >> 1) & 0xFFFF);
        uint16_t eg1_src_fixed = static_cast<uint16_t>(
            VcssLogToLinear<4, 7, 8, 19, 14, 2, true, true>::convert(eg1_level & 0x7FFu) & 0x7FFFu);
        uint16_t eg2_src_fixed = static_cast<uint16_t>(
            VcssLogToLinear<4, 7, 8, 19, 14, 2, true, true>::convert(eg2_level & 0x7FFu) & 0x7FFFu);

        // 4. Evaluate Modulation Matrix in Q2.15 Standard Potentiometer space
        VcssModMatrix::Sources m_src;
        uint16_t cur_pitch16 = static_cast<uint16_t>((current_pitch[voice] >> 8) & 0xFFFFu);
        m_src.log_pitch = cur_pitch16;
        m_src.velocity = eff_velocity;
        m_src.random = latched_random[voice];
        m_src.eg1 = eg1_src_fixed;
        m_src.eg2 = eg2_src_fixed;
        m_src.lfo1 = minp.lfo1;
        m_src.lfo2 = minp.lfo2;
        m_src.osc2 = osc2_signal_latched[voice];
        m_src.noise = mod_noise_signal;
        m_src.voice_mod = vcfg.voice_mod;
        m_src.mod_control1 = minp.mod_control1;
        m_src.mod_control2 = minp.mod_control2;
        m_src.mod_control3 = minp.mod_control3;
        m_src.mod_control4 = minp.mod_control4;

        VcssModMatrix::InitialDestinations m_init;
        m_init.osc1_level = tcfg.osc1_level & 0x7F;
        m_init.osc2_level = tcfg.osc2_level & 0x7F;
        m_init.osc1_shape = tcfg.osc1_shape & 0x0F;
        m_init.osc2_shape = tcfg.osc2_shape & 0x0F;
        m_init.freq_mod_depth = tcfg.freq_mod_depth & 0x1FFu;
        m_init.feedback_depth = tcfg.feedback_depth & 0x1FFu;
        m_init.filter_cutoff = tcfg.filter_cutoff;
        m_init.filter_resonance = tcfg.filter_resonance;
        m_init.filter_drive = tcfg.filter_drive & 0x7F;
        m_init.initial_osc2_detune = tcfg.osc2_detune;

        VcssModMatrix::MatrixEntries m_entries;
        m_entries.entry1_route = tcfg.entry1_route;
        m_entries.entry1_depth = tcfg.entry1_depth;
        m_entries.entry2_route = tcfg.entry2_route;
        m_entries.entry2_depth = tcfg.entry2_depth;
        m_entries.entry3_route = tcfg.entry3_route;
        m_entries.entry3_depth = tcfg.entry3_depth;
        m_entries.entry4_route = tcfg.entry4_route;
        m_entries.entry4_depth = tcfg.entry4_depth;

        auto mod_out = VcssModMatrix::evaluate(m_src, m_init, m_entries);

        // 5. Log-domain VOICE_LEVEL VCA attenuation (idle-safe) and EG2 operator VCA routing
        uint16_t voice_atten11 = static_cast<uint16_t>(1024u - (mod_out.voice_level & 0x7FFu));
        uint16_t eff_eg1_level = (eg1_level == 0u || mod_out.voice_level == 0u || eg1_level <= voice_atten11)
            ? 0u
            : static_cast<uint16_t>(eg1_level - voice_atten11);

        uint8_t eg2_lvl7 = static_cast<uint8_t>((eg2_level >> 4) & 0x7F);
        uint8_t eg2_atten7 = static_cast<uint8_t>(64u - eg2_lvl7);
        auto scale_level7 = [&](bool enable, uint8_t lvl) -> uint8_t {
            lvl &= 0x7F;
            if (!enable) return lvl;
            if (lvl == 0 || eg2_lvl7 == 0 || lvl <= eg2_atten7) return 0;
            return static_cast<uint8_t>(lvl - eg2_atten7);
        };

        uint16_t eg2_lvl9 = (eg2_level >> 2) & 0x1FFu;
        uint16_t eg2_atten9 = static_cast<uint16_t>(256u - eg2_lvl9);
        auto scale_depth9 = [&](bool enable, uint16_t depth9) -> uint16_t {
            depth9 &= 0x1FFu;
            if (!enable) return depth9;
            if (depth9 == 0 || eg2_lvl9 == 0 || depth9 <= eg2_atten9) return 0u;
            return static_cast<uint16_t>(depth9 - eg2_atten9);
        };

        uint8_t eff_osc1_level = scale_level7((tcfg.eg2_dest & 0x01) != 0, mod_out.osc1_level);
        uint8_t eff_osc2_level = scale_level7((tcfg.eg2_dest & 0x02) != 0, mod_out.osc2_level);
        uint16_t eff_freq_mod_depth = scale_depth9((tcfg.eg2_dest & 0x04) != 0, mod_out.freq_mod_depth);
        uint16_t eff_feedback_depth = scale_depth9((tcfg.eg2_dest & 0x08) != 0, mod_out.feedback_depth);
        uint8_t eff_noise_level = scale_level7((tcfg.eg2_dest & 0x10) != 0, tcfg.noise_level);
        uint8_t eff_ring_level = scale_level7((tcfg.eg2_dest & 0x20) != 0, tcfg.ring_level);

        // 6. Combine shared PITCH + individual detunes in log domain (ULQ5.12) and convert via 4-stage DSP
        auto clamp_q2_15 = [](int32_t v) -> int32_t {
            if (v < -32768) return -32768;
            if (v > 32768)  return 32768;
            return v;
        };

        auto clamp_log_pitch = [](int32_t v) -> uint32_t {
            if (v < 1) return 1u;
            if (v > 73728) return 73728u;
            return static_cast<uint32_t>(v);
        };

        int32_t eff_osc1_detune = clamp_q2_15(mod_out.pitch + mod_out.osc1_detune);
        int32_t eff_osc2_detune = clamp_q2_15(mod_out.pitch + mod_out.osc2_detune);

        int32_t osc1_log_sum = static_cast<int32_t>(cur_pitch16) + (eff_osc1_detune >> 3);
        int32_t osc2_log_sum = static_cast<int32_t>(cur_pitch16) + (eff_osc2_detune >> 3) +
                               (static_cast<int32_t>(tcfg.osc2_octave) << 12);

        bool pitch_zero = (cur_pitch16 == 0u);
        uint32_t osc1_target_rate = VcssLogToLinear<5, 12, 0, 24, 6, 4, true, true>::convert(
            clamp_log_pitch(osc1_log_sum), pitch_zero);
        uint32_t osc2_target_rate = VcssLogToLinear<5, 12, 0, 24, 6, 4, true, true>::convert(
            clamp_log_pitch(osc2_log_sum), pitch_zero);

        // Decode 9-bit ULQ4.5+6 FM depth (UQ3.11) and ULQ4.5+7 Feedback depth (UQ2.12) via ULQ4.7+8 -> UQ5.14 slice
        uint32_t fm_depth_fixed = (VcssLogToLinear<4, 7, 8, 19, 14, 2, true, true>::convert(eff_freq_mod_depth << 2) >> 1) & 0x3FFFu;
        uint32_t fb_depth_fixed = (VcssLogToLinear<4, 7, 8, 19, 14, 2, true, true>::convert(eff_feedback_depth << 2) >> 1) & 0x3FFFu;

        // Decode 7-bit ULQ4.3+8 audio levels to UQ1.10 (0..1024) and 11-bit EG1 ULQ4.7+8 to UQ1.14 (0..16384)
        int32_t osc1_lvl_fixed  = static_cast<int32_t>((VcssLogToLinear<4, 7, 8, 19, 14, 2, true, true>::convert(eff_osc1_level << 4) >> 4) & 0x7FFu);
        int32_t osc2_lvl_fixed  = static_cast<int32_t>((VcssLogToLinear<4, 7, 8, 19, 14, 2, true, true>::convert(eff_osc2_level << 4) >> 4) & 0x7FFu);
        int32_t noise_lvl_fixed = static_cast<int32_t>((VcssLogToLinear<4, 7, 8, 19, 14, 2, true, true>::convert(eff_noise_level << 4) >> 4) & 0x7FFu);
        int32_t ring_lvl_fixed  = static_cast<int32_t>((VcssLogToLinear<4, 7, 8, 19, 14, 2, true, true>::convert(eff_ring_level << 4) >> 4) & 0x7FFu);
        int32_t eg1_vca_fixed   = static_cast<int32_t>(VcssLogToLinear<4, 7, 8, 19, 14, 2, true, true>::convert(eff_eg1_level & 0x7FFu) & 0x7FFFu);

        // 7. 4x Oversampling audio loop (192 kHz)
        std::array<int16_t, 4> sub_samples{};

        for (int step_idx = 0; step_idx < 4; ++step_idx) {
            // q0: Evaluate Osc 2 and advance noise LFSR
            bool osc2_sync_out = false;
            bool osc2_half_sync_out = false;
            bool osc2_reset = (step_idx == 0) && note_start && ((osc2_mode & 2) == 0);
            bool osc2_load_rand = (step_idx == 0) && note_start &&
                                  (osc2_mode == 2 || (osc2_mode == 3 && !osc_free_seeded[8 + voice]));
            int16_t osc2_prev = osc2_signal_latched[voice];
            int16_t osc2_sig = osc2.step(voice, osc2_target_rate, tcfg.osc2_wave, mod_out.osc2_shape,
                                         osc2_mod_in[voice], false, wave_ram,
                                         osc2_sync_out, osc2_half_sync_out,
                                         osc2_reset, osc2_one_shot, osc2_load_rand, lfsr[voice]);
            if (step_idx == 0 && note_start) {
                osc_free_seeded[8 + voice] = ((osc2_mode & 2) != 0);
            }

            if (((!tcfg.noise_mode || note_start) && step_idx == 0) || (tcfg.noise_mode && osc2_sync_out)) {
                uint32_t cur = lfsr[voice];
                uint32_t b16 = cur & 1u;
                uint32_t b15_2 = (cur ^ (cur >> 3)) & 0x3FFFu;
                uint32_t b1_0 = ((cur >> 1) ^ (cur >> 12) ^ (cur >> 15)) & 0x3u;
                lfsr[voice] = (b16 << 16) | (b15_2 << 2) | b1_0;
            }
            int16_t noise_signal = static_cast<int16_t>((lfsr[voice] >> 1) & 0xFFFF);

            // q1: Compute FM and feedback modulation, latch Osc 2 output, and evaluate Osc 1
            int16_t osc2_fb_signal = static_cast<int16_t>((static_cast<int32_t>(osc2_sig) + static_cast<int32_t>(osc2_prev)) >> 1);
            int32_t prod_mod1 = static_cast<int32_t>(osc2_sig) * static_cast<int32_t>(fm_depth_fixed);
            int32_t prod_mod2 = static_cast<int32_t>(osc2_fb_signal) * static_cast<int32_t>(fb_depth_fixed);
            int16_t osc1_fm_mod = static_cast<int16_t>((prod_mod1 >> 13) & 0xFFFF);
            osc2_mod_in[voice] = static_cast<int16_t>((prod_mod2 >> 14) & 0xFFFF);
            osc2_signal_latched[voice] = osc2_sig;

            bool sync_in = tcfg.hard_sync && osc2_sync_out;
            bool osc1_reset = (step_idx == 0) && note_start && ((osc1_mode & 2) == 0);
            bool osc1_load_rand = (step_idx == 0) && note_start &&
                                  (osc1_mode == 2 || (osc1_mode == 3 && !osc_free_seeded[voice]));
            bool osc1_sync_out = false;
            bool osc1_half_sync_out = false;
            int16_t osc1_sig = osc1.step(voice, osc1_target_rate, tcfg.osc1_wave, mod_out.osc1_shape,
                                         osc1_fm_mod, sync_in, wave_ram,
                                         osc1_sync_out, osc1_half_sync_out,
                                         osc1_reset, osc1_one_shot, osc1_load_rand, lfsr[voice]);
            if (step_idx == 0 && note_start) {
                osc_free_seeded[voice] = ((osc1_mode & 2) != 0);
            }

            // q2: Phase IRQ toggles, ring modulation update, and 4-DSP cascaded level sum
            if (voice == 0) {
                if (osc1_half_sync_out) phase_irq_events_out |= 0x01;
                if (osc1_sync_out)      phase_irq_events_out |= 0x02;
            } else if (voice == 1) {
                if (osc1_half_sync_out) phase_irq_events_out |= 0x04;
                if (osc1_sync_out)      phase_irq_events_out |= 0x08;
            }

            int16_t ring_filt = get_ring_filtered(voice);
            int16_t ring_mod_in = tcfg.ring_mode ? ((lfsr[voice] & 1) ? 32767 : -32767) : osc2_sig;
            int32_t ring_prod = static_cast<int32_t>(osc1_sig) * static_cast<int32_t>(ring_mod_in);
            int32_t ring_shifted = ring_prod >> 15;
            int16_t ring_raw = static_cast<int16_t>((ring_shifted > 32767) ? 32767 : ring_shifted);
            update_ring_dc(voice, ring_raw);

            // Full-precision 4-DSP cascaded level sum with -12dB headroom shift (>> 12)
            int32_t level_sum = static_cast<int32_t>(osc1_sig) * osc1_lvl_fixed +
                                static_cast<int32_t>(osc2_sig) * osc2_lvl_fixed +
                                static_cast<int32_t>(noise_signal) * noise_lvl_fixed +
                                static_cast<int32_t>(ring_filt) * ring_lvl_fixed;
            int16_t summed_signal = static_cast<int16_t>(level_sum >> 12);

            // Filter always runs; when disabled, q7 selects the bypass sum latched in q3
            int32_t filter_out = filter.step(voice, summed_signal, mod_out.filter_cutoff,
                                             mod_out.filter_resonance, tcfg.filter_type, tcfg.filter_stage);
            int16_t sub_in = tcfg.filter_enable
                ? VcssDrive::drive_fold(filter_out, mod_out.filter_drive)
                : summed_signal;

            // 9. Apply EG1 as post-filter VCA (1 DSP) for each sub-sample
            sub_samples[step_idx] = static_cast<int16_t>((static_cast<int32_t>(sub_in) * eg1_vca_fixed) >> 14);
        }

        return sub_samples;
    }

    uint16_t get_eg1_level(uint8_t voice) const {
        return eg1.get_level(voice);
    }

    uint8_t get_eg1_stage(uint8_t voice) const {
        return static_cast<uint8_t>(eg1.get_state(voice));
    }

private:
    void update_ring_dc(uint8_t voice, int16_t ring_raw) {
        int32_t diff = static_cast<int32_t>(ring_raw) - static_cast<int32_t>(last_ring_raw[voice]);
        int32_t diff_term = diff << 15;
        int32_t decay_term = ring_dc_acc[voice] - (ring_dc_acc[voice] >> 10);

        if (diff_term > 0 && decay_term > (0x7FFFFFFF - diff_term)) {
            ring_dc_acc[voice] = 0x7FFFFFFF;
        } else if (diff_term < 0 && decay_term < (-0x7FFFFFFF - 1 - diff_term)) {
            ring_dc_acc[voice] = -0x7FFFFFFF - 1;
        } else {
            ring_dc_acc[voice] = decay_term + diff_term;
        }
        last_ring_raw[voice] = ring_raw;
    }

    int16_t get_ring_filtered(uint8_t voice) const {
        int32_t ring_dc_shifted = ring_dc_acc[voice] >> 15;
        return clamp16(ring_dc_shifted);
    }

    std::array<uint32_t, 8> current_pitch;
    std::array<uint16_t, 8> target_note;
    std::array<uint8_t, 8> latched_velocity;
    std::array<int16_t, 8> latched_random;
    std::array<bool, 8> porta_armed;
    std::array<bool, 16> osc_free_seeded;
    std::array<uint32_t, 8> lfsr;
    std::array<int16_t, 8> osc2_signal_latched;
    std::array<int16_t, 8> osc2_mod_in;
    std::array<int32_t, 8> ring_dc_acc;
    std::array<int16_t, 8> last_ring_raw;

    VcssOscillator osc1;
    VcssOscillator osc2;
    VcssEnvelopeGenerator eg1;
    VcssEnvelopeGenerator eg2;
    VcssFilter filter;
};
