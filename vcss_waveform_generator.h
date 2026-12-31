#pragma once

#include <cstdint>

// VC83 Audio Waveform Generator
// Computes built-in waveforms (Sine, Triangle, Saw, Square) from a 24-bit phase.
// Supports wavefolding for Sine, trapezoid saturation for Triangle,
// in-phase pulse blending for Saw, and pulse width control for Square.
class VcssWaveformGenerator {
public:
    static constexpr int32_t SINE_C0 =  102944; // Q2.16
    static constexpr int32_t SINE_C1 = -42331;  // Q2.16
    static constexpr int32_t SINE_C2 =  5210;   // Q2.16
    static constexpr int32_t SINE_C3 = -286;    // Q2.16

    // Quarter-wave sine evaluator matching rtl/vcss_waveform_generator.sv bit-for-bit.
    static uint16_t eval_sine_quad(uint16_t xq) {
        int64_t xq_s = static_cast<int64_t>(xq & 0x7FFF);
        int64_t u_s  = (xq_s * xq_s) >> 15;
        int64_t p1   = SINE_C2 + ((SINE_C3 * u_s) >> 15);
        int64_t p2   = SINE_C1 + ((p1 * u_s) >> 15);
        int64_t p3   = SINE_C0 + ((p2 * u_s) >> 15);
        int64_t val  = (p3 * xq_s) >> 16;
        if (val <= 0) return 0;
        if (val >= 32767) return 32767;
        return static_cast<uint16_t>(val);
    }

    static int16_t generate(uint32_t phase, uint8_t wave, uint8_t shape) {
        phase &= 0xFFFFFF; // 24-bit phase

        switch (wave & 3) {
            case 0: { // Sine
                uint16_t raw_xq = static_cast<uint16_t>((phase >> 7) & 0x7FFF);
                uint16_t sine_xq = (phase & 0x400000) ? static_cast<uint16_t>(raw_xq ^ 0x7FFF) : raw_xq;
                uint32_t sine_quad_val = eval_sine_quad(sine_xq);
                uint32_t sine_scaled = ((sine_quad_val * (256u + shape)) >> 8) & 0xFFFF;
                uint16_t sine_folded = (sine_scaled & 0x8000)
                    ? static_cast<uint16_t>((~sine_scaled) & 0x7FFF)
                    : static_cast<uint16_t>(sine_scaled & 0x7FFF);
                int16_t signed_folded = static_cast<int16_t>(sine_folded);
                return (phase & 0x800000) ? static_cast<int16_t>(-signed_folded) : signed_folded;
            }
            case 1: { // Triangle
                uint8_t phase_tri = static_cast<uint8_t>((phase >> 16) + 64);
                int32_t tri_base;
                if (phase_tri < 128) {
                    tri_base = -32768 + (static_cast<int32_t>(phase_tri) << 9);
                } else {
                    uint8_t diff = phase_tri - 128;
                    tri_base = 32767 - (static_cast<int32_t>(diff) << 9);
                }
                int32_t tri_scaled = (tri_base * static_cast<int32_t>(128 + shape)) >> 7;
                if (tri_scaled > 32767) return 32767;
                if (tri_scaled < -32768) return -32768;
                return static_cast<int16_t>(tri_scaled);
            }
            case 2: { // Saw
                int16_t saw_base = static_cast<int16_t>(phase >> 8);
                uint8_t saw_ramp_pos = static_cast<uint8_t>(((phase >> 16) ^ 0x80) & 0xFF);
                return (saw_ramp_pos < shape) ? -32768 : saw_base;
            }
            case 3: { // Square
                uint8_t sqr_thresh_val = static_cast<uint8_t>(128 - (shape >> 1));
                uint32_t sqr_thresh = static_cast<uint32_t>(sqr_thresh_val) << 16;
                return (phase < sqr_thresh) ? 32767 : -32768;
            }
        }
        return 0;
    }
};
