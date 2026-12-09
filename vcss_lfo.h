#pragma once

#include <cstdint>
#include "vcss_waveform_generator.h"

// VC83 VCSS Low Frequency Oscillator (LFO)
// Generates global modulation waveforms (Sine, Triangle, Saw, Square)
// updating its 24-bit phase accumulator on every audio frame tick.
class VcssLfo {
public:
    VcssLfo() : phase(0) {}

    void reset() {
        phase = 0;
    }

    void tick(uint16_t rate) {
        phase = (phase + rate) & 0xFFFFFF;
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
