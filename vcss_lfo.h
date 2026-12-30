#pragma once

#include <cstdint>
#include "vcss_log_to_linear.h"
#include "vcss_waveform_generator.h"

// VC83 VCSS Low Frequency Oscillator (LFO)
// Generates global modulation waveforms (Sine, Triangle, Saw, Square)
// updating its 24-bit phase accumulator on every audio frame tick from a ULQ4.12 rate.
class VcssLfo {
public:
    VcssLfo() : phase(0) {}

    void reset() {
        phase = 0;
    }

    void tick(uint16_t log_rate) {
        uint32_t rate_lin = VcssLogToLinear<4, 12, 0, 24, 6, 4, true, true>::convert(log_rate);
        uint32_t phase_step = (rate_lin >> 4) >> 2;
        phase = (phase + phase_step) & 0xFFFFFF;
    }

    int16_t get_output(uint8_t wave) const {
        return VcssWaveformGenerator::generate(phase, wave & 3, 0);
    }

    uint32_t get_phase() const {
        return phase;
    }

    void set_phase(uint32_t p) {
        phase = p & 0xFFFFFF;
    }

private:
    uint32_t phase;
};
