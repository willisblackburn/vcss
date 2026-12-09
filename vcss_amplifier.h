#pragma once

#include <cstdint>

// VC83 VCSS Digital Audio Amplifier
// Applies UQ2.8 level scaling (256 = 1.0, 0 to ~4.0 / +12 dB) to a Q1.15 audio signal
// with saturating clamping to [-32768, 32767].
class VcssAmplifier {
public:
    static int16_t amplify(int16_t signal_i, uint16_t level) {
        // Q1.15 * UQ2.8 = Q3.23 (signed 27-bit product in 32-bit signed space)
        int32_t prod = static_cast<int32_t>(signal_i) * static_cast<int32_t>(level & 0x3FF);
        // Arithmetic shift right by 8 to align 23 frac bits to 15 frac bits
        int32_t scaled = prod >> 8;
        // Saturating clamp to signed 16-bit range [-32768, 32767]
        if (scaled > 32767) {
            return 32767;
        } else if (scaled < -32768) {
            return -32768;
        } else {
            return static_cast<int16_t>(scaled);
        }
    }
};
