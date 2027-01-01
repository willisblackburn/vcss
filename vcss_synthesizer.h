#pragma once

#include <array>
#include <cstdint>
#include "vcss_control_latch.h"
#include "vcss_lfo.h"
#include "vcss_mixer.h"
#include "vcss_registers.h"
#include "vcss_voice.h"

// Vintage Computer Sound Synthesizer (VCSS) Top-Level Synthesizer
// Bit-exact header-only C++ implementation of rtl/vcss_synthesizer.sv and
// rtl/wb_vcss_control.v. Provides the 512-byte register interface, global LFOs,
// 8-voice TDM evaluation, and 4x-oversampled stereo mixing at 48 kHz.
class VcssSynthesizer {
public:
    static constexpr uint8_t NUM_VOICES = vcss::NUM_VOICES;
    static constexpr uint8_t NUM_TIMBRES = vcss::NUM_TIMBRES;
    static constexpr uint16_t REG_COUNT = vcss::REG_COUNT;
    static constexpr uint32_t SAMPLE_RATE = vcss::SAMPLE_RATE;

    explicit VcssSynthesizer(const uint8_t* wave_ram_ptr = nullptr)
        : wave_ram(wave_ram_ptr) {
        reset();
    }

    void reset() {
        regs.fill(0);
        pending_note_trigger.fill(false);
        for (auto& vs : voice_samples) {
            vs.fill(0);
        }
        voice_left_levels.fill(0);
        voice_right_levels.fill(0);

        latched_master_left = 0;
        latched_master_right = 0;
        latched_lfo1 = 0;
        latched_lfo2 = 0;
        latched_mod_control1 = 0;
        latched_mod_control2 = 0;
        latched_mod_control3 = 0;
        latched_mod_control4 = 0;

        voice_engine.reset();
        mixer.reset();
        lfo1.reset();
        lfo2.reset();
    }

    void set_wave_ram(const uint8_t* ptr) {
        wave_ram = ptr;
    }

    uint8_t read(uint16_t addr) const {
        addr &= vcss::REG_ADDR_MASK;
        if (addr == vcss::GLOBAL_IRQ_STATUS_ADDR.addr) {
            return regs[vcss::GLOBAL_IRQ_STATUS_ADDR.addr] & vcss::IRQ_STATUS_MASK;
        }

        if ((addr >= vcss::UNMAPPED_START_ADDR) && (addr < vcss::UNMAPPED_END_ADDR)) {
            return 0;
        }

        if ((addr >= vcss::VOICE0_ADDR) && (addr < vcss::VOICE_END_ADDR)
            && ((addr & vcss::VOICE_OFFSET_MASK) == vcss::VOICE_STATUS_OFFSET.offset)) {
            uint8_t v = static_cast<uint8_t>((addr - vcss::VOICE0_ADDR) / vcss::VOICE_STRIDE);
            return VcssControlLatch::encode_voice_status(
                voice_engine.get_eg1_level(v),
                voice_engine.get_eg1_stage(v)
            );
        }

        return regs[addr];
    }

    void write(uint16_t addr, uint8_t data) {
        addr &= vcss::REG_ADDR_MASK;
        if (addr == vcss::GLOBAL_IRQ_STATUS_ADDR.addr) {
            // Write-1-to-Clear (W1C) for VCSS_IRQ_STATUS
            regs[vcss::GLOBAL_IRQ_STATUS_ADDR.addr] &= static_cast<uint8_t>(~(data & vcss::IRQ_STATUS_MASK));
            return;
        }
        if ((addr >= vcss::UNMAPPED_START_ADDR) && (addr < vcss::UNMAPPED_END_ADDR)) {
            return;
        }
        regs[addr] = data;

        // Detect write to voice velocity register
        if ((addr >= vcss::VOICE0_ADDR) && (addr < vcss::VOICE_END_ADDR)
            && ((addr & vcss::VOICE_OFFSET_MASK) == vcss::VOICE_VELOCITY_OFFSET.offset)) {
            uint8_t voice = static_cast<uint8_t>((addr - vcss::VOICE0_ADDR) / vcss::VOICE_STRIDE);
            pending_note_trigger[voice] = true;
        }
    }

    // Typed 8-bit and 16-bit (little-endian, low byte first) register accessors
    uint8_t read_global(vcss::GlobalReg8 reg) const {
        return read(reg.addr);
    }
    uint16_t read_global(vcss::GlobalReg16 reg) const {
        uint8_t lo = read(reg.addr);
        uint8_t hi = read(static_cast<uint8_t>(reg.addr + 1));
        return static_cast<uint16_t>(lo | (static_cast<uint16_t>(hi) << 8));
    }
    void write_global(vcss::GlobalReg8 reg, uint8_t data) {
        write(reg.addr, data);
    }
    void write_global(vcss::GlobalReg16 reg, uint16_t data) {
        write(reg.addr, static_cast<uint8_t>(data & 0xFF));
        write(static_cast<uint8_t>(reg.addr + 1), static_cast<uint8_t>((data >> 8) & 0xFF));
    }

    uint8_t read_voice(uint8_t voice, vcss::VoiceReg8 reg) const {
        return read(vcss::voice_addr(voice, reg));
    }
    uint16_t read_voice(uint8_t voice, vcss::VoiceReg16 reg) const {
        uint8_t base = vcss::voice_addr(voice, reg);
        uint8_t lo = read(base);
        uint8_t hi = read(static_cast<uint8_t>(base + 1));
        return static_cast<uint16_t>(lo | (static_cast<uint16_t>(hi) << 8));
    }
    void write_voice(uint8_t voice, vcss::VoiceReg8 reg, uint8_t data) {
        write(vcss::voice_addr(voice, reg), data);
    }
    void write_voice(uint8_t voice, vcss::VoiceReg16 reg, uint16_t data) {
        uint8_t base = vcss::voice_addr(voice, reg);
        write(base, static_cast<uint8_t>(data & 0xFF));
        write(static_cast<uint8_t>(base + 1), static_cast<uint8_t>((data >> 8) & 0xFF));
    }

    uint8_t read_timbre(uint8_t timbre, vcss::TimbreReg8 reg) const {
        return read(vcss::timbre_addr(timbre, reg));
    }
    uint16_t read_timbre(uint8_t timbre, vcss::TimbreReg16 reg) const {
        uint16_t base = vcss::timbre_addr(timbre, reg);
        uint8_t lo = read(base);
        uint8_t hi = read(static_cast<uint16_t>(base + 1));
        return static_cast<uint16_t>(lo | (static_cast<uint16_t>(hi) << 8));
    }
    void write_timbre(uint8_t timbre, vcss::TimbreReg8 reg, uint8_t data) {
        write(vcss::timbre_addr(timbre, reg), data);
    }
    void write_timbre(uint8_t timbre, vcss::TimbreReg16 reg, uint16_t data) {
        uint16_t base = vcss::timbre_addr(timbre, reg);
        write(base, static_cast<uint8_t>(data & 0xFF));
        write(static_cast<uint16_t>(base + 1), static_cast<uint8_t>((data >> 8) & 0xFF));
    }

    bool is_irq_pending() const {
        bool v0_irq = ((regs[vcss::GLOBAL_IRQ_ENABLE_ADDR.addr] & vcss::IRQ_ENABLE_V0_BIT) != 0)
                   && ((regs[vcss::GLOBAL_IRQ_STATUS_ADDR.addr] & vcss::IRQ_STATUS_V0_MASK) != 0);
        bool v1_irq = ((regs[vcss::GLOBAL_IRQ_ENABLE_ADDR.addr] & vcss::IRQ_ENABLE_V1_BIT) != 0)
                   && ((regs[vcss::GLOBAL_IRQ_STATUS_ADDR.addr] & vcss::IRQ_STATUS_V1_MASK) != 0);
        return v0_irq || v1_irq;
    }

    // Per-stage TDM helpers (matching RTL frame schedule: latch_globals -> step_voice(0..7) -> step_mix)
    void latch_globals() {
        latched_master_left = VcssControlLatch::latch_mixer8(regs[vcss::GLOBAL_MASTER_LEFT_ADDR.addr]);
        latched_master_right = VcssControlLatch::latch_mixer8(regs[vcss::GLOBAL_MASTER_RIGHT_ADDR.addr]);
        latched_mod_control1 = static_cast<int8_t>(regs[vcss::GLOBAL_MOD_CONTROL1_ADDR.addr]);
        latched_mod_control2 = static_cast<int8_t>(regs[vcss::GLOBAL_MOD_CONTROL2_ADDR.addr]);
        latched_mod_control3 = static_cast<int8_t>(regs[vcss::GLOBAL_MOD_CONTROL3_ADDR.addr]);
        latched_mod_control4 = static_cast<int8_t>(regs[vcss::GLOBAL_MOD_CONTROL4_ADDR.addr]);

        uint16_t lfo1_rate = regs[vcss::GLOBAL_LFO1_RATE_LO_ADDR.addr]
                           | (static_cast<uint16_t>(regs[vcss::GLOBAL_LFO1_RATE_HI_ADDR.addr]) << 8);
        uint8_t lfo1_wave = regs[vcss::GLOBAL_LFO1_WAVE_ADDR.addr] & vcss::LFO_WAVE_MASK;
        lfo1.tick(lfo1_rate);
        latched_lfo1 = lfo1.get_output(lfo1_wave);

        uint16_t lfo2_rate = regs[vcss::GLOBAL_LFO2_RATE_LO_ADDR.addr]
                           | (static_cast<uint16_t>(regs[vcss::GLOBAL_LFO2_RATE_HI_ADDR.addr]) << 8);
        uint8_t lfo2_wave = regs[vcss::GLOBAL_LFO2_WAVE_ADDR.addr] & vcss::LFO_WAVE_MASK;
        lfo2.tick(lfo2_rate);
        latched_lfo2 = lfo2.get_output(lfo2_wave);
    }

    void step_voice(uint8_t voice) {
        voice &= 7;

        VcssVoice::VoiceConfig vcfg;
        uint8_t timbre_select = 0;
        VcssControlLatch::decode_voice(
            regs.data(),
            voice,
            vcfg,
            timbre_select,
            voice_left_levels[voice],
            voice_right_levels[voice]
        );

        VcssVoice::TimbreConfig tcfg;
        VcssControlLatch::decode_timbre(regs.data(), timbre_select, tcfg);

        VcssVoice::ModInputs minp;
        minp.lfo1 = latched_lfo1;
        minp.lfo2 = latched_lfo2;
        minp.mod_control1 = latched_mod_control1;
        minp.mod_control2 = latched_mod_control2;
        minp.mod_control3 = latched_mod_control3;
        minp.mod_control4 = latched_mod_control4;

        bool note_trigger = pending_note_trigger[voice];
        pending_note_trigger[voice] = false;

        uint8_t irq_events = 0;
        voice_samples[voice] = voice_engine.step(voice, note_trigger, vcfg, tcfg, minp, wave_ram, irq_events);
        regs[vcss::GLOBAL_IRQ_STATUS_ADDR.addr] =
            (regs[vcss::GLOBAL_IRQ_STATUS_ADDR.addr] | irq_events) & vcss::IRQ_STATUS_MASK;
    }

    VcssMixer::StereoSample step_mix() {
        return mixer.mix(
            voice_samples,
            voice_left_levels,
            voice_right_levels,
            latched_master_left,
            latched_master_right
        );
    }

    // Evaluates one complete 48 kHz audio frame (globals + all 8 voices + stereo mix)
    VcssMixer::StereoSample step_frame() {
        latch_globals();
        for (uint8_t v = 0; v < NUM_VOICES; ++v) {
            step_voice(v);
        }
        return step_mix();
    }

    // Inspection helpers for debuggers, trackers, and oscilloscopes
    const std::array<uint8_t, REG_COUNT>& registers() const { return regs; }
    const std::array<int16_t, 4>& get_voice_samples(uint8_t voice) const { return voice_samples[voice & 7]; }
    uint8_t get_voice_eg1_stage(uint8_t voice) const { return voice_engine.get_eg1_stage(voice & 7); }
    uint16_t get_voice_eg1_level(uint8_t voice) const { return voice_engine.get_eg1_level(voice & 7); }

private:
    const uint8_t* wave_ram;

    std::array<uint8_t, REG_COUNT> regs;
    std::array<bool, NUM_VOICES> pending_note_trigger;

    VcssVoice voice_engine;
    VcssMixer mixer;
    VcssLfo lfo1;
    VcssLfo lfo2;

    uint8_t latched_master_left = 0;
    uint8_t latched_master_right = 0;
    int16_t latched_lfo1 = 0;
    int16_t latched_lfo2 = 0;
    int8_t latched_mod_control1 = 0;
    int8_t latched_mod_control2 = 0;
    int8_t latched_mod_control3 = 0;
    int8_t latched_mod_control4 = 0;

    std::array<std::array<int16_t, 4>, NUM_VOICES> voice_samples;
    std::array<uint8_t, NUM_VOICES> voice_left_levels;
    std::array<uint8_t, NUM_VOICES> voice_right_levels;
};
