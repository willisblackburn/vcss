#pragma once

#include <cstdint>
#include <array>
#include "vcss_log_to_linear.h"

// VC83 Envelope Generator
// Logarithmic ULQ4.23+8 ADSR envelope with 6-bit ULQ4.2 rates, octave-boosted
// linear-amplitude attack, constant-dB/sec decay/release, auto-release, and legato.
class VcssEnvelopeGenerator {
public:
    enum State : uint8_t {
        ST_IDLE = 0,
        ST_RELEASE = 1,
        ST_DECAY_SUSTAIN = 2,
        ST_ATTACK = 3
    };

    VcssEnvelopeGenerator() {
        reset();
    }

    void reset() {
        state.fill(ST_IDLE);
        accumulator.fill(0);
    }

    uint16_t step(uint8_t voice,
                  bool note_start,
                  bool note_off,
                  bool cycle,
                  uint8_t eg_mode,
                  bool oneshots_done,
                  bool force_idle,
                  uint8_t attack_rate,
                  uint8_t decay_rate,
                  uint8_t sustain_level,
                  uint8_t release_rate) {
        voice &= 7;
        eg_mode &= 0x03;

        uint8_t active_rate;
        switch (state[voice]) {
            case ST_ATTACK:        active_rate = attack_rate & 0x3F; break;
            case ST_DECAY_SUSTAIN: active_rate = decay_rate & 0x3F; break;
            default:               active_rate = release_rate & 0x3F; break;
        }

        uint32_t cur_exp = (accumulator[voice] >> 23) & 0xFu;
        uint32_t attack_shift;
        if (state[voice] == ST_ATTACK) {
            if (cur_exp <= 1) {
                attack_shift = 6;
            } else if (cur_exp >= 7) {
                attack_shift = 0;
            } else {
                attack_shift = 7 - cur_exp;
            }
        } else {
            attack_shift = 2;
        }

        uint32_t rate_step_raw = VcssLogToLinear<4, 2, 0, 22, 4, 2, false, true>::convert(active_rate);
        int32_t step_mag = static_cast<int32_t>(rate_step_raw << attack_shift);
        int32_t next_acc = (state[voice] == ST_ATTACK)
            ? (static_cast<int32_t>(accumulator[voice]) + step_mag)
            : (static_cast<int32_t>(accumulator[voice]) - step_mag);
        uint32_t sustain_target = (static_cast<uint32_t>(sustain_level & 0x7F) << 20) & 0x7FFFFFFu;

        if (note_start) {
            state[voice] = ST_ATTACK;
        } else if (force_idle || (eg_mode == 3 && oneshots_done)) {
            state[voice] = ST_IDLE;
            accumulator[voice] = 0;
        } else {
            switch (state[voice]) {
                case ST_IDLE:
                    accumulator[voice] = 0;
                    break;

                case ST_ATTACK:
                    if (note_off || (eg_mode == 1 && oneshots_done)) {
                        state[voice] = ST_RELEASE;
                    } else if (next_acc >= 0x4000000) {
                        accumulator[voice] = 0x4000000u;
                        state[voice] = ST_DECAY_SUSTAIN;
                    } else {
                        accumulator[voice] = static_cast<uint32_t>(next_acc) & 0x7FFFFFFu;
                    }
                    break;

                case ST_DECAY_SUSTAIN:
                    if (note_off || (eg_mode == 1 && oneshots_done)) {
                        state[voice] = ST_RELEASE;
                    } else if (next_acc < 0 || static_cast<uint32_t>(next_acc) <= sustain_target) {
                        if ((sustain_level & 0x7F) == 0 && !cycle) {
                            accumulator[voice] = 0;
                            state[voice] = ST_IDLE;
                        } else {
                            accumulator[voice] = sustain_target;
                            if (eg_mode == 2) {
                                state[voice] = ST_RELEASE;
                            } else if (cycle) {
                                state[voice] = ST_ATTACK;
                            }
                        }
                    } else {
                        accumulator[voice] = static_cast<uint32_t>(next_acc) & 0x7FFFFFFu;
                    }
                    break;

                case ST_RELEASE:
                    if (next_acc <= 0) {
                        accumulator[voice] = 0;
                        state[voice] = ST_IDLE;
                    } else {
                        accumulator[voice] = static_cast<uint32_t>(next_acc) & 0x7FFFFFFu;
                    }
                    break;

                default:
                    state[voice] = ST_IDLE;
                    accumulator[voice] = 0;
                    break;
            }
        }

        // Level output is 11 MSBs of 27-bit accumulator in ULQ4.7+8 format (0..1024)
        return static_cast<uint16_t>(accumulator[voice] >> 16);
    }

    uint16_t get_level(uint8_t voice) const {
        return static_cast<uint16_t>(accumulator[voice & 7] >> 16);
    }

    State get_state(uint8_t voice) const {
        return state[voice & 7];
    }

    void set_state(uint8_t voice, State s) {
        state[voice & 7] = s;
    }

    void set_accumulator(uint8_t voice, uint32_t acc) {
        accumulator[voice & 7] = acc & 0x7FFFFFFu;
    }

private:
    std::array<State, 8> state;
    std::array<uint32_t, 8> accumulator;
};
