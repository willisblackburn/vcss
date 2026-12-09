# VCSS — Vintage Computer Sound Synthesizer (C++ Header-Only Library)

Header-only C++11 implementation of the **Vintage Computer Sound Synthesizer (VCSS)**, bit-for-bit verified against the FPGA SystemVerilog RTL in `vc83computer`.

## Architecture

VCSS is an 8-voice, 4-timbre digital hybrid synthesizer running at 48 kHz stereo output (192 kHz 4x oversampled internal oscillators, filter, and drive):

- **2 Oscillators per voice**: Built-in Sine, Triangle, Sawtooth, and Square waveforms with continuous 4-bit shape (PWM / wavefolding), plus 4 KB Wave RAM support (16 × 256-byte pages, 256 B–4096 B looping or one-shot)
- **2 ADSR Envelope Generators (EG1 / EG2)**: Logarithmic `UF4.2` rates, `DUF4.3+8` sustain, Gated / One-Shot Release / Auto-Release / One-Shot Cut modes, and EG2 cycling
- **FM, Self-Feedback, Hard Sync, White Noise, and Ring Modulation**
- **Chamberlin State-Variable Filter**: 1-stage / 2-stage tap, LPF / HPF / BPF / Notch / All-Pass / Peak modes, and post-filter soft-clipping Drive
- **4-Slot Modulation Matrix**: Unified `Q2.15` potentiometer space with quadratic depth taper, linear depth chaining (`MOD2_DEPTH`, `MOD4_DEPTH`), 2 global LFOs, 4 global mod controllers, and per-voice modulation
- **Stereo Mixer**: Per-voice and master left/right `DUF4.3+8` levels with 4x decimation and soft clipping

## Files

Each header mirrors the corresponding RTL module:

| Header | Description |
| --- | --- |
| `vcss_synthesizer.h` | Top-level 256-byte register interface, global LFOs, 8-voice stepping, and stereo mix (`VcssSynthesizer`) |
| `vcss_control_latch.h` | Register unpacking and `(+1)` logarithmic latching helpers (`VcssControlLatch`) |
| `vcss_voice.h` | Complete per-voice DSP pipeline (`VcssVoice`) |
| `vcss_oscillator.h` | Phase accumulator, FM/feedback, hard sync, and Wave RAM addressing (`VcssOscillator`) |
| `vcss_waveform_generator.h` | Built-in waveforms and shape/wavefolding (`VcssWaveformGenerator`) |
| `vcss_envelope_generator.h` | ADSR state machine and curve generator (`VcssEnvelopeGenerator`) |
| `vcss_mod_matrix.h` | 4-slot modulation matrix (`VcssModMatrix`) |
| `vcss_filter.h` | 2-stage Chamberlin state-variable filter (`VcssFilter`) |
| `vcss_drive.h` | Post-filter drive and wavefolder (`VcssDrive`) |
| `vcss_amplifier.h` | VCA multiplier (`VcssAmplifier`) |
| `vcss_lfo.h` | Global LFO (`VcssLfo`) |
| `vcss_mixer.h` | 8-voice stereo mixer and decimation (`VcssMixer`) |
| `vcss_decimation_filter.h` | 4x decimation FIR filter (`VcssDecimationFilter`) |
| `vcss_soft_clipper.h` | Soft saturation / clipping (`VcssSoftClipper`) |
| `vcss_float_to_fixed.h` | Fixed/floating-point (`DUF`/`UF`) converters (`VcssFloatToFixed`) |

## Usage

Zero external dependencies beyond the C++11 standard library (`<array>`, `<cstdint>`):

```cpp
#include "vcss_synthesizer.h"

VcssSynthesizer synth;

// Master volume unity (63 = 1.0x)
synth.write(0x00, 63);
synth.write(0x01, 63);

// Voice 0: Timbre 0, unity L/R mix
synth.write(0x42, 0x00);
synth.write(0x44, 63);
synth.write(0x45, 63);

// Timbre 0: Sine wave, fast attack, full sustain
synth.write(0x80, 0x00);
synth.write(0x81, 60);
synth.write(0x82, 40);
synth.write(0x83, 63);
synth.write(0x84, 40);
synth.write(0x85, 63);

// Pitch = A4 (440 Hz -> 2403 = 0x0963), Velocity = 127
synth.write(0x40, 0x63);
synth.write(0x41, 0x09);
synth.write(0x43, 127);

// Generate 48 kHz stereo PCM samples
auto sample = synth.step_frame(); // sample.left, sample.right (int16_t)
```
