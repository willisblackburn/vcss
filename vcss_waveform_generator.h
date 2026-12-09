#pragma once

#include <cstdint>

// VC83 Audio Waveform Generator
// Computes built-in waveforms (Sine, Triangle, Saw, Square) from a 24-bit phase.
// Supports wavefolding for Sine, trapezoid saturation for Triangle,
// in-phase pulse blending for Saw, and pulse width control for Square.
class VcssWaveformGenerator {
public:
    static constexpr uint16_t SINE_LUT[128] = {
          201,   603,  1005,  1407,  1809,  2210,  2611,  3012,
         3412,  3811,  4244,  4644,  5042,  5439,  5836,  6232,
         6626,  7020,  7412,  7803,  8193,  8582,  8969,  9355,
         9739, 10122, 10503, 10883, 11261, 11637, 12012, 12384,
        12755, 13124, 13490, 13855, 14218, 14578, 14936, 15292,
        15646, 15997, 16346, 16693, 17037, 17378, 17717, 18053,
        18386, 18717, 19045, 19370, 19692, 20011, 20328, 20641,
        20951, 21258, 21562, 21862, 22159, 22453, 22744, 23031,
        23315, 23595, 23872, 24146, 24415, 24681, 24944, 25202,
        25457, 25708, 25955, 26198, 26438, 26673, 26905, 27132,
        27355, 27575, 27790, 28001, 28207, 28410, 28608, 28802,
        28991, 29177, 29358, 29534, 29706, 29873, 30036, 30195,
        30349, 30498, 30643, 30783, 30918, 31049, 31175, 31297,
        31414, 31526, 31633, 31735, 31833, 31926, 32014, 32098,
        32176, 32250, 32318, 32382, 32441, 32495, 32545, 32589,
        32628, 32663, 32692, 32717, 32737, 32752, 32761, 32766
    };

    static int16_t generate(uint32_t phase, uint8_t wave, uint8_t shape) {
        phase &= 0xFFFFFF; // 24-bit phase

        switch (wave & 3) {
            case 0: { // Sine
                uint8_t raw_idx = static_cast<uint8_t>((phase >> 15) & 0x7F);
                uint8_t sine_quad_idx = (phase & 0x400000) ? static_cast<uint8_t>(raw_idx ^ 0x7F) : raw_idx;
                uint32_t sine_quad_val = SINE_LUT[sine_quad_idx];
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
