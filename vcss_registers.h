#pragma once

#include <cstdint>

// Vintage Computer Sound Synthesizer (VCSS) Register Map & Field Definitions
//
// Typed register descriptors distinguish region (Global / Voice / Timbre),
// representation (absolute address vs. block offset), and width (8-bit vs. 16-bit
// little-endian register pair), enabling type-safe overloaded read/write methods
// on VcssSynthesizer.
namespace vcss {

// Hardware dimensions & audio rate
constexpr uint8_t  NUM_VOICES    = 8;
constexpr uint8_t  NUM_TIMBRES   = 12;
constexpr uint16_t REG_COUNT     = 512;
constexpr uint16_t REG_ADDR_MASK = 0x1FF;
constexpr uint32_t SAMPLE_RATE   = 48000;

constexpr uint8_t  VOICE_STRIDE  = 8;
constexpr uint8_t  TIMBRE_STRIDE = 32;

// Register region base addresses
constexpr uint16_t GLOBAL_BASE_ADDR    = 0x000;
constexpr uint16_t UNMAPPED_START_ADDR = 0x00E;
constexpr uint16_t UNMAPPED_END_ADDR   = 0x040;
constexpr uint16_t VOICE0_ADDR         = 0x040;
constexpr uint16_t VOICE_END_ADDR      = 0x080;
constexpr uint16_t TIMBRE0_ADDR        = 0x080;

// -----------------------------------------------------------------------------
// Strongly-Typed Register Descriptors (8-bit and 16-bit little-endian pairs)
// -----------------------------------------------------------------------------
struct GlobalReg8  { uint8_t addr; };
struct GlobalReg16 { uint8_t addr; };

struct VoiceReg8   { uint8_t offset; };
struct VoiceReg16  { uint8_t offset; };

struct TimbreReg8  { uint8_t offset; };
struct TimbreReg16 { uint8_t offset; };

// -----------------------------------------------------------------------------
// Global Register Addresses ($00 - $0D)
// -----------------------------------------------------------------------------
constexpr GlobalReg8  GLOBAL_MASTER_LEFT_ADDR   = {0x00};
constexpr GlobalReg8  GLOBAL_MASTER_RIGHT_ADDR  = {0x01};
constexpr GlobalReg8  GLOBAL_IRQ_ENABLE_ADDR    = {0x02};
constexpr GlobalReg8  GLOBAL_IRQ_STATUS_ADDR    = {0x03};
constexpr GlobalReg8  GLOBAL_MOD_CONTROL1_ADDR  = {0x04};
constexpr GlobalReg8  GLOBAL_MOD_CONTROL2_ADDR  = {0x05};
constexpr GlobalReg8  GLOBAL_MOD_CONTROL3_ADDR  = {0x06};
constexpr GlobalReg8  GLOBAL_MOD_CONTROL4_ADDR  = {0x07};
constexpr GlobalReg8  GLOBAL_LFO1_WAVE_ADDR     = {0x08};
constexpr GlobalReg16 GLOBAL_LFO1_RATE_ADDR     = {0x09};
constexpr GlobalReg8  GLOBAL_LFO1_RATE_LO_ADDR  = {0x09};
constexpr GlobalReg8  GLOBAL_LFO1_RATE_HI_ADDR  = {0x0A};
constexpr GlobalReg8  GLOBAL_LFO2_WAVE_ADDR     = {0x0B};
constexpr GlobalReg16 GLOBAL_LFO2_RATE_ADDR     = {0x0C};
constexpr GlobalReg8  GLOBAL_LFO2_RATE_LO_ADDR  = {0x0C};
constexpr GlobalReg8  GLOBAL_LFO2_RATE_HI_ADDR  = {0x0D};

// Global register masks
constexpr uint8_t IRQ_ENABLE_V0_BIT  = 0x01;
constexpr uint8_t IRQ_ENABLE_V1_BIT  = 0x02;
constexpr uint8_t IRQ_STATUS_MASK    = 0x0F;
constexpr uint8_t IRQ_STATUS_V0_MASK = 0x03;
constexpr uint8_t IRQ_STATUS_V1_MASK = 0x0C;
constexpr uint8_t LFO_WAVE_MASK      = 0x03;

// -----------------------------------------------------------------------------
// Voice Register Offsets (relative to VOICE0_ADDR + voice * VOICE_STRIDE)
// -----------------------------------------------------------------------------
constexpr VoiceReg16 VOICE_PITCH_OFFSET        = {0};
constexpr VoiceReg8  VOICE_PITCH_LO_OFFSET     = {0};
constexpr VoiceReg8  VOICE_PITCH_HI_OFFSET     = {1};
constexpr VoiceReg8  VOICE_TIMBRE_STYLE_OFFSET = {2};
constexpr VoiceReg8  VOICE_VELOCITY_OFFSET     = {3};
constexpr VoiceReg8  VOICE_LEFT_LEVEL_OFFSET   = {4};
constexpr VoiceReg8  VOICE_RIGHT_LEVEL_OFFSET  = {5};
constexpr VoiceReg8  VOICE_STATUS_OFFSET       = {6};
constexpr VoiceReg8  VOICE_MOD_OFFSET          = {7};

// Voice register masks & shifts
constexpr uint8_t VOICE_OFFSET_MASK      = 0x07;
constexpr uint8_t VOICE_TIMBRE_MASK      = 0x0F;
constexpr uint8_t VOICE_PORTAMENTO_SHIFT = 4;
constexpr uint8_t VOICE_PORTAMENTO_MASK  = 0x0F;
constexpr uint8_t VOICE_VELOCITY_MASK    = 0x7F;
constexpr uint8_t VOICE_LEGATO_BIT       = 0x80;

// -----------------------------------------------------------------------------
// Timbre Register Offsets (relative to TIMBRE0_ADDR + timbre * TIMBRE_STRIDE)
// -----------------------------------------------------------------------------
constexpr TimbreReg8  TIMBRE_OSC1_WAVE_SHAPE_OFFSET  = {0};
constexpr TimbreReg8  TIMBRE_OSC1_ATTACK_OFFSET      = {1};
constexpr TimbreReg8  TIMBRE_OSC1_DECAY_OFFSET       = {2};
constexpr TimbreReg8  TIMBRE_OSC1_SUSTAIN_OFFSET     = {3};
constexpr TimbreReg8  TIMBRE_OSC1_RELEASE_OFFSET     = {4};
constexpr TimbreReg8  TIMBRE_OSC1_LEVEL_OFFSET       = {5};
constexpr TimbreReg16 TIMBRE_OSC2_DETUNE_OFFSET      = {6};
constexpr TimbreReg8  TIMBRE_OSC2_DETUNE_LO_OFFSET   = {6};
constexpr TimbreReg8  TIMBRE_OSC2_DETUNE_HI_OFFSET   = {7};
constexpr TimbreReg8  TIMBRE_OSC2_WAVE_SHAPE_OFFSET  = {8};
constexpr TimbreReg8  TIMBRE_OSC2_ATTACK_OFFSET      = {9};
constexpr TimbreReg8  TIMBRE_OSC2_DECAY_OFFSET       = {10};
constexpr TimbreReg8  TIMBRE_OSC2_SUSTAIN_OFFSET     = {11};
constexpr TimbreReg8  TIMBRE_OSC2_RELEASE_OFFSET     = {12};
constexpr TimbreReg8  TIMBRE_OSC2_LEVEL_OFFSET       = {13};
constexpr TimbreReg8  TIMBRE_FM_DEPTH_OFFSET         = {14};
constexpr TimbreReg8  TIMBRE_FEEDBACK_DEPTH_OFFSET   = {15};
constexpr TimbreReg8  TIMBRE_NOISE_LEVEL_OFFSET      = {16};
constexpr TimbreReg8  TIMBRE_RING_LEVEL_OFFSET       = {17};
constexpr TimbreReg8  TIMBRE_OPTIONS_OFFSET          = {18};
constexpr TimbreReg8  TIMBRE_FILTER_MODE_OFFSET      = {19};
constexpr TimbreReg8  TIMBRE_FILTER_CUTOFF_OFFSET    = {20};
constexpr TimbreReg8  TIMBRE_FILTER_RESONANCE_OFFSET = {21};
constexpr TimbreReg8  TIMBRE_FILTER_DRIVE_OFFSET     = {22};
constexpr TimbreReg8  TIMBRE_EG2_DEST_OFFSET         = {23};
constexpr TimbreReg8  TIMBRE_MOD1_ROUTE_OFFSET       = {24};
constexpr TimbreReg8  TIMBRE_MOD1_DEPTH_OFFSET       = {25};
constexpr TimbreReg8  TIMBRE_MOD2_ROUTE_OFFSET       = {26};
constexpr TimbreReg8  TIMBRE_MOD2_DEPTH_OFFSET       = {27};
constexpr TimbreReg8  TIMBRE_MOD3_ROUTE_OFFSET       = {28};
constexpr TimbreReg8  TIMBRE_MOD3_DEPTH_OFFSET       = {29};
constexpr TimbreReg8  TIMBRE_MOD4_ROUTE_OFFSET       = {30};
constexpr TimbreReg8  TIMBRE_MOD4_DEPTH_OFFSET       = {31};

// Timbre bitfield masks & shifts
constexpr uint8_t TIMBRE_OFFSET_MASK      = 0x1F;
constexpr uint8_t TIMBRE_SHAPE_MASK       = 0x0F;
constexpr uint8_t TIMBRE_WAVE_SHIFT       = 4;
constexpr uint8_t TIMBRE_WAVE_MASK        = 0x0F;
constexpr uint8_t TIMBRE_EG_RATE_MASK     = 0x3F;
constexpr uint8_t TIMBRE_LEVEL_MASK       = 0x3F;
constexpr uint8_t TIMBRE_EG_MODE_SHIFT    = 6;
constexpr uint8_t TIMBRE_EG_MODE_MASK     = 0x03;
constexpr uint8_t TIMBRE_OSC_MODE_SHIFT   = 6;
constexpr uint8_t TIMBRE_OSC_MODE_MASK    = 0x03;

// Options register (+18) bits
constexpr uint8_t OPT_HARD_SYNC_BIT       = 0x01;
constexpr uint8_t OPT_EG2_CYCLE_BIT       = 0x02;
constexpr uint8_t OPT_NOISE_MODE_BIT      = 0x04;
constexpr uint8_t OPT_RING_MODE_BIT       = 0x08;
constexpr uint8_t OPT_OSC2_OCTAVE_MASK    = 0xF0;
constexpr uint8_t OPT_OSC2_OCTAVE_SHIFT   = 4;

// Filter Mode register (+19) & Drive (+22) bits
constexpr uint8_t FILTER_TYPE_MASK        = 0x07;
constexpr uint8_t FILTER_STAGE_BIT        = 0x40;
constexpr uint8_t FILTER_ENABLE_BIT       = 0x80;
constexpr uint8_t FILTER_DRIVE_MASK       = 0x7F;
constexpr uint8_t FILTER_CUTOFF_MAX       = 237;
constexpr uint8_t FILTER_DRIVE_UNITY      = 63;
constexpr uint8_t FILTER_DRIVE_MAX        = 95;

// Mix level unity / max constants (ULQ4.3+8 (+1))
constexpr uint8_t LEVEL_UNITY             = 63;
constexpr uint8_t MIXER_LEVEL_MAX         = 71;
constexpr uint8_t MIXER_LEVEL_LATCHED_MAX = 72;

// EG2 Destination Mask (+23) bits
constexpr uint8_t EG2_DEST_OSC1_LEVEL_BIT = 0x01;
constexpr uint8_t EG2_DEST_OSC2_LEVEL_BIT = 0x02;
constexpr uint8_t EG2_DEST_FM_DEPTH_BIT   = 0x04;
constexpr uint8_t EG2_DEST_FB_DEPTH_BIT   = 0x08;
constexpr uint8_t EG2_DEST_NOISE_BIT      = 0x10;
constexpr uint8_t EG2_DEST_RING_BIT       = 0x20;

// Built-in oscillator & LFO waveform IDs
constexpr uint8_t WAVE_SINE               = 0;
constexpr uint8_t WAVE_TRIANGLE           = 1;
constexpr uint8_t WAVE_SAWTOOTH           = 2;
constexpr uint8_t WAVE_SQUARE             = 3;

// Envelope generator end modes (bits 7:6 of Sustain register)
constexpr uint8_t EG_MODE_GATED           = 0;
constexpr uint8_t EG_MODE_ONESHOT_RELEASE = 1;
constexpr uint8_t EG_MODE_AUTO_RELEASE    = 2;
constexpr uint8_t EG_MODE_ONESHOT_CUT     = 3;

// Oscillator playback modes (bits 7:6 of Level register)
constexpr uint8_t OSC_MODE_SYNC           = 0;
constexpr uint8_t OSC_MODE_ONESHOT        = 1;
constexpr uint8_t OSC_MODE_RANDOM         = 2;
constexpr uint8_t OSC_MODE_FREE_RUN       = 3;

// Filter types (bits 2:0 of Filter Mode register)
constexpr uint8_t FILTER_LPF              = 0;
constexpr uint8_t FILTER_HPF              = 1;
constexpr uint8_t FILTER_BPF              = 2;
constexpr uint8_t FILTER_NOTCH            = 3;
constexpr uint8_t FILTER_ALLPASS          = 4;
constexpr uint8_t FILTER_PEAK             = 5;

// Modulation Matrix Sources (route bits 3:0)
constexpr uint8_t MOD_SRC_NONE            = 0x0;
constexpr uint8_t MOD_SRC_PITCH           = 0x1;
constexpr uint8_t MOD_SRC_VELOCITY        = 0x2;
constexpr uint8_t MOD_SRC_VEL_INV         = 0x3;
constexpr uint8_t MOD_SRC_RANDOM          = 0x4;
constexpr uint8_t MOD_SRC_EG1             = 0x5;
constexpr uint8_t MOD_SRC_EG2             = 0x6;
constexpr uint8_t MOD_SRC_LFO1            = 0x7;
constexpr uint8_t MOD_SRC_LFO2            = 0x8;
constexpr uint8_t MOD_SRC_OSC2            = 0x9;
constexpr uint8_t MOD_SRC_NOISE           = 0xA;
constexpr uint8_t MOD_SRC_VOICE_MOD       = 0xB;
constexpr uint8_t MOD_SRC_MOD_CTRL1       = 0xC;
constexpr uint8_t MOD_SRC_MOD_CTRL2       = 0xD;
constexpr uint8_t MOD_SRC_MOD_CTRL3       = 0xE;
constexpr uint8_t MOD_SRC_MOD_CTRL4       = 0xF;

// Modulation Matrix Destinations (route bits 7:4)
constexpr uint8_t MOD_DST_NONE            = 0x0;
constexpr uint8_t MOD_DST_VOICE_LEVEL     = 0x1;
constexpr uint8_t MOD_DST_OSC1_LEVEL      = 0x2;
constexpr uint8_t MOD_DST_OSC2_LEVEL      = 0x3;
constexpr uint8_t MOD_DST_OSC1_SHAPE      = 0x4;
constexpr uint8_t MOD_DST_OSC2_SHAPE      = 0x5;
constexpr uint8_t MOD_DST_FM_DEPTH        = 0x6;
constexpr uint8_t MOD_DST_FB_DEPTH        = 0x7;
constexpr uint8_t MOD_DST_FILTER_CUTOFF   = 0x8;
constexpr uint8_t MOD_DST_FILTER_RES      = 0x9;
constexpr uint8_t MOD_DST_FILTER_DRIVE    = 0xA;
constexpr uint8_t MOD_DST_MOD2_DEPTH      = 0xB;
constexpr uint8_t MOD_DST_MOD4_DEPTH      = 0xC;
constexpr uint8_t MOD_DST_PITCH           = 0xD;
constexpr uint8_t MOD_DST_OSC1_DETUNE     = 0xE;
constexpr uint8_t MOD_DST_OSC2_DETUNE     = 0xF;

// -----------------------------------------------------------------------------
// Address & Bitfield Packing Helpers
// -----------------------------------------------------------------------------
constexpr inline uint8_t voice_base_addr(uint8_t voice) {
    return static_cast<uint8_t>(VOICE0_ADDR + ((voice & 0x07) * VOICE_STRIDE));
}

constexpr inline uint8_t voice_addr(uint8_t voice, uint8_t offset) {
    return static_cast<uint8_t>(voice_base_addr(voice) + (offset & VOICE_OFFSET_MASK));
}

constexpr inline uint8_t voice_addr(uint8_t voice, VoiceReg8 reg) {
    return voice_addr(voice, reg.offset);
}

constexpr inline uint8_t voice_addr(uint8_t voice, VoiceReg16 reg) {
    return voice_addr(voice, reg.offset);
}

constexpr inline uint8_t clamp_timbre(uint8_t timbre) {
    return ((timbre & 0x0F) >= NUM_TIMBRES) ? static_cast<uint8_t>(NUM_TIMBRES - 1) : static_cast<uint8_t>(timbre & 0x0F);
}

constexpr inline uint16_t timbre_base_addr(uint8_t timbre) {
    return static_cast<uint16_t>(TIMBRE0_ADDR + (static_cast<uint16_t>(clamp_timbre(timbre)) * TIMBRE_STRIDE));
}

constexpr inline uint16_t timbre_addr(uint8_t timbre, uint8_t offset) {
    return static_cast<uint16_t>(timbre_base_addr(timbre) + (offset & TIMBRE_OFFSET_MASK));
}

constexpr inline uint16_t timbre_addr(uint8_t timbre, TimbreReg8 reg) {
    return timbre_addr(timbre, reg.offset);
}

constexpr inline uint16_t timbre_addr(uint8_t timbre, TimbreReg16 reg) {
    return timbre_addr(timbre, reg.offset);
}

constexpr inline uint8_t pack_wave_shape(uint8_t wave, uint8_t shape) {
    return static_cast<uint8_t>(((wave & TIMBRE_WAVE_MASK) << TIMBRE_WAVE_SHIFT) | (shape & TIMBRE_SHAPE_MASK));
}

constexpr inline uint8_t pack_mod_route(uint8_t dest, uint8_t src) {
    return static_cast<uint8_t>(((dest & 0x0F) << 4) | (src & 0x0F));
}

} // namespace vcss
