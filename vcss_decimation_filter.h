#pragma once

#include <cstdint>
#include <array>

// VC83 VCSS Decimation Filter (2nd-Order CIC / Cascaded Boxcar Decimator)
// Implements Option 4E: H(z) = ((1 - z^-4) / (1 - z^-1))^2 = 1/16 * [1, 2, 3, 4, 3, 2, 1]
// Multiplier-free, uses symmetrical additions and shifts with 3 historical samples per channel.
class VcssDecimationFilter {
public:
    VcssDecimationFilter() {
        reset();
    }

    void reset() {
        for (auto& h : history) {
            h.fill(0);
        }
        for (auto& s : staged_sample) {
            s.fill(0);
        }
    }

    // Step input sample at oversample_count (0..3), in Q6.15 (21-bit signed).
    // Returns true when 4th sub-sample (count == 3) is processed and signal_o (Q6.15) is ready.
    bool step(uint8_t channel, uint8_t oversample_count, int32_t signal_i, int32_t& signal_o) {
        channel &= 1;

        if (oversample_count < 3) {
            staged_sample[channel][oversample_count] = signal_i;
            return false;
        }

        // Sub-sample 3: evaluate 7-tap triangular FIR
        // Inputs: history[channel][0..2] (x_-3, x_-2, x_-1), staged_sample[channel][0..2] (x_0, x_1, x_2), signal_i (x_3)
        int32_t p0 = history[channel][0] + signal_i;
        int32_t p1 = history[channel][1] + staged_sample[channel][2];
        int32_t p2 = history[channel][2] + staged_sample[channel][1];
        int32_t center = staged_sample[channel][0];

        int32_t weighted_sum = p0 + (p1 << 1) + (p2 << 1) + p2 + (center << 2) + 8;
        signal_o = weighted_sum >> 4;

        // Update history for next frame
        history[channel][0] = staged_sample[channel][1];
        history[channel][1] = staged_sample[channel][2];
        history[channel][2] = signal_i;

        return true;
    }

private:
    std::array<std::array<int32_t, 3>, 2> history;
    std::array<std::array<int32_t, 3>, 2> staged_sample;
};
