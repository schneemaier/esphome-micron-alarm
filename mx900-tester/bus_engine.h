#pragma once

#include <stdint.h>

#ifndef IRAM_ATTR
#define IRAM_ATTR
#endif

namespace micron_tester {

// 40-bit (16-zone Z16040C) subframe tags in byte[2] bits 7..6 (observed sequence: 10 -> 01 -> 11 -> 00)
static constexpr uint8_t SF_TAGS[4] = {0x80, 0x40, 0xC0, 0x00};

enum SubframeMode : uint8_t {
  SF_AUTO_SHARED = 0, // Auto-rotate byte[2] & 0xC0 (10->01->11->00), mirror sf[0] to all 4 subframes
  SF_AUTO_4SF    = 1, // Auto-rotate byte[2] & 0xC0, use independent sf[0..3] payloads
  SF_MANUAL      = 2  // Send sf[0] verbatim (user directly controls byte[2] bits 7..6)
};

enum BusPhase : uint8_t {
  PHASE_GAP       = 0,
  PHASE_CLK_FALL  = 1,
  PHASE_CLK_RISE  = 2,
  PHASE_LAST_HOLD = 3
};

// Default hardware/protocol timing (microseconds)
static constexpr uint16_t DEFAULT_LOW_US       = 215;
static constexpr uint16_t DEFAULT_HIGH_US      = 305;
static constexpr uint16_t DEFAULT_GAP_24_US    = 20000; // ~32.5 ms total period on 8-zone Z8020C
static constexpr uint16_t DEFAULT_GAP_40_US    = 4460;  // ~25.3 ms total period on 16-zone Z16040C
static constexpr uint16_t LAST_BIT_HOLD_US     = 50;    // Hold DATA valid 50 us after final rising edge

struct BusConfig {
  bool tx_enabled = true;
  uint8_t frame_bits = 40;              // 24 (8-zone) or 40 (16-zone)
  uint8_t sf_mode = SF_AUTO_4SF;        // SubframeMode (40-bit mode only; default: independent 4-SF)
  uint8_t blink_half_cycles = 4;        // 24-bit: 2 frames (~65ms); 40-bit: 4 full 4-SF cycles (~400ms)

  // Wire-order payload words:
  //   24-bit mode: lower 16 bits = (byte[1] << 8) | byte[2]
  //   40-bit mode: 32 bits = (byte[1] << 24) | (byte[2] << 16) | (byte[3] << 8) | byte[4]
  uint32_t sf_solid[4] = {0x00200000UL, 0x00200000UL, 0x00200000UL, 0x00200000UL};
  uint32_t sf_blink[4] = {0, 0, 0, 0};

  uint16_t low_us  = DEFAULT_LOW_US;
  uint16_t high_us = DEFAULT_HIGH_US;
  uint16_t gap_us  = DEFAULT_GAP_40_US;

  bool clk_out_inv  = false;            // false: GPIO HIGH pulls BUS_CLK LOW via BC182 Q1
  bool data_out_inv = false;            // false: GPIO HIGH pulls BUS_DAT LOW via BC182 Q2
  bool data_in_inv  = false;            // false: Option A Q3 BC182; true: Option B passive resistor divider
  bool rx_raw_trace = true;             // true: log every non-zero RX frame (shows repeats & exact SF); false: dedupe
};

struct KeypadEvent {
  uint8_t code;      // C0..C7 captured on physical FALLING edges 0..7 (end of CLK HIGH)
  uint8_t code_rise; // C0..C7 captured on physical RISING edges 0..7 (end of CLK LOW)
  uint8_t ext_fall;  // 40-bit C8..C11 (4-bit nibble) captured on physical FALLING edges 8..11
  uint8_t ext_rise;  // 40-bit C8..C11 (4-bit nibble) captured on physical RISING edges 8..11
  uint8_t sf_idx;    // 0=SF0(B,0x80), 1=SF1(C,0x40), 2=SF2(D,0xC0), 3=SF3(A,0x00), 0xFF=24-bit
  uint8_t sf_tag;    // Actual byte[2] & 0xC0 sent in this frame (0 in 24-bit)
  uint8_t bits;      // Frame length (24 or 40)
  uint32_t frame;    // 0-based frame index of this frame
};

struct BusStepResult {
  uint32_t next_delay_us;
  bool frame_completed;
  uint8_t rx_byte;
};

// Pure, ISR-safe Micron bus master state machine.
// Hardware I/O is passed as thin inline callbacks so the exact same engine
// runs inside ESP8266 Timer1 IRAM ISR and host C++20 loopback unit tests.
struct BusEngine {
  BusConfig cfg;

  volatile uint8_t phase = PHASE_GAP;
  volatile uint8_t bit_idx = 0;
  volatile uint8_t active_bits = 40;
  volatile uint32_t active_word = 0;
  volatile uint8_t rx_shift = 0;
  volatile uint8_t rx_shift_rise = 0;
  volatile uint8_t rx_ext_fall = 0;
  volatile uint8_t rx_ext_rise = 0;

  volatile uint32_t frame_count = 0;
  volatile uint8_t last_rx_raw = 0;
  volatile uint8_t last_rx_key = 0;
  volatile uint8_t last_rx_ext = 0;
  volatile uint32_t last_rx_key_frame = 0;
  volatile uint32_t rx_key_events = 0;
  volatile uint32_t rx_sf_hits[4] = {0, 0, 0, 0};

  static constexpr uint8_t RX_RING_SIZE = 32;
  KeypadEvent rx_ring[RX_RING_SIZE]{};
  volatile uint8_t rx_ring_head = 0;
  volatile uint8_t rx_ring_tail = 0;
  volatile uint8_t prev_rx_cmd = 0;

  // Compute the 16-bit (24-bit mode) or 32-bit (40-bit mode) status word for a given frame index
  uint32_t IRAM_ATTR build_frame_word(uint32_t frame_idx) const {
    uint8_t half = this->cfg.blink_half_cycles;
    if (half == 0) half = 1;

    if (this->cfg.frame_bits == 24) {
      bool blink_on = ((frame_idx / half) & 1UL) == 0;
      uint32_t solid = this->cfg.sf_solid[0] & 0xFFFFUL;
      uint32_t blink = this->cfg.sf_blink[0] & 0xFFFFUL;
      return (solid & ~blink) | (blink_on ? blink : 0UL);
    }

    uint8_t sf_idx = static_cast<uint8_t>(frame_idx & 3UL);
    uint32_t cycle = frame_idx >> 2;
    bool blink_on = ((cycle / half) & 1UL) == 0;

    uint8_t buf_idx = (this->cfg.sf_mode == SF_AUTO_4SF) ? sf_idx : 0;
    uint32_t solid = this->cfg.sf_solid[buf_idx];
    uint32_t blink = this->cfg.sf_blink[buf_idx];
    uint32_t word = (solid & ~blink) | (blink_on ? blink : 0UL);

    if (this->cfg.sf_mode != SF_MANUAL) {
      // Inject 2-bit subframe counter into byte[2] bits 7..6 (bits 23..22 of 32-bit wire word)
      word = (word & ~0x00C00000UL) | (static_cast<uint32_t>(SF_TAGS[sf_idx]) << 16);
    }
    return word;
  }

  template <typename DriveClkFn, typename DriveDataFn, typename ReadDataFn>
  BusStepResult IRAM_ATTR step(DriveClkFn drive_clk_low,
                               DriveDataFn drive_data_one,
                               ReadDataFn read_data_one) {
    BusStepResult res{1000, false, 0};

    if (this->phase == PHASE_GAP) {
      if (!this->cfg.tx_enabled) {
        drive_clk_low(false);
        drive_data_one(false);
        res.next_delay_us = 10000;
        return res;
      }
      this->active_bits = (this->cfg.frame_bits == 24) ? 24 : 40;
      this->active_word = this->build_frame_word(this->frame_count);
      this->bit_idx = 0;
      this->rx_shift = 0;
      this->rx_shift_rise = 0;
      this->rx_ext_fall = 0;
      this->rx_ext_rise = 0;
      this->phase = PHASE_CLK_FALL;
      // Immediately execute the first falling clock edge
    }

    if (this->phase == PHASE_CLK_FALL) {
      // Physical falling edge of CLK:
      // For cycles 0..7 (Keypad -> Panel), sample DATA_IN right before pulling CLK low (end of CLK HIGH).
      if (this->bit_idx < 8) {
        drive_data_one(false);
        bool bit_val = read_data_one();
        this->rx_shift = static_cast<uint8_t>((this->rx_shift << 1) | (bit_val ? 1 : 0));
        drive_clk_low(true);
      } else if (this->active_bits == 40 && this->bit_idx < 12) {
        // Cycles 8..11 on 40-bit bus: sample DATA_IN before pulling CLK low to detect
        // keypad-driven upper nibble (b31..b28 / 4-bit DIP/partition mask).
        // DATA_OUT remains released unless user explicitly sets b31..b28 non-zero.
        bool bit_in = read_data_one();
        this->rx_ext_fall = static_cast<uint8_t>(((this->rx_ext_fall << 1) | (bit_in ? 1 : 0)) & 0x0F);
        drive_clk_low(true);
        uint8_t shift = static_cast<uint8_t>((this->active_bits - 1) - this->bit_idx);
        bool bit_out = ((this->active_word >> shift) & 1UL) != 0;
        drive_data_one(bit_out);
      } else {
        drive_clk_low(true);
        uint8_t shift = static_cast<uint8_t>((this->active_bits - 1) - this->bit_idx);
        bool bit_val = ((this->active_word >> shift) & 1UL) != 0;
        drive_data_one(bit_val);
      }
      this->phase = PHASE_CLK_RISE;
      res.next_delay_us = (this->cfg.low_us < 50) ? 50 : this->cfg.low_us;
      return res;
    }

    if (this->phase == PHASE_CLK_RISE) {
      // Physical rising edge of CLK:
      // Also sample DATA_IN right before releasing CLK high (end of CLK LOW) for cycles 0..7
      // (and cycles 8..11 in 40-bit mode) so we can see exact edge timing.
      if (this->bit_idx < 8) {
        bool bit_val = read_data_one();
        this->rx_shift_rise = static_cast<uint8_t>((this->rx_shift_rise << 1) | (bit_val ? 1 : 0));
      } else if (this->active_bits == 40 && this->bit_idx < 12) {
        bool bit_val = read_data_one();
        this->rx_ext_rise = static_cast<uint8_t>(((this->rx_ext_rise << 1) | (bit_val ? 1 : 0)) & 0x0F);
      }
      drive_clk_low(false);
      this->bit_idx++;

      if (this->bit_idx >= this->active_bits) {
        // Hold last data bit briefly after final rising edge before releasing into gap
        this->phase = PHASE_LAST_HOLD;
        res.next_delay_us = LAST_BIT_HOLD_US;
        return res;
      }

      this->phase = PHASE_CLK_FALL;
      res.next_delay_us = (this->cfg.high_us < 50) ? 50 : this->cfg.high_us;
      return res;
    }

    // PHASE_LAST_HOLD: release DATA_OUT and complete frame
    drive_clk_low(false);
    drive_data_one(false);

    uint8_t rx = this->rx_shift;
    uint8_t rx_rise = this->rx_shift_rise;
    uint8_t ext_f = (this->active_bits == 40) ? this->rx_ext_fall : 0;
    uint8_t ext_r = (this->active_bits == 40) ? this->rx_ext_rise : 0;
    uint32_t cur_frame = this->frame_count;
    uint8_t cur_sf_idx = (this->active_bits == 40) ? static_cast<uint8_t>(cur_frame & 3UL) : 0xFF;
    uint8_t cur_sf_tag = (this->active_bits == 40)
                             ? static_cast<uint8_t>((this->active_word >> 16) & 0xC0UL)
                             : 0;
    this->last_rx_raw = rx;
    this->frame_count = cur_frame + 1;
    res.frame_completed = true;
    res.rx_byte = rx;

    bool ext_active = (this->active_bits == 40) &&
                      ((this->active_word & 0xF0000000UL) == 0) &&
                      (ext_f != 0 || ext_r != 0);

    if (rx != 0 || rx_rise != 0 || ext_active) {
      if (cur_sf_idx < 4) {
        this->rx_sf_hits[cur_sf_idx]++;
      }
      if (this->cfg.rx_raw_trace || rx != this->prev_rx_cmd) {
        this->last_rx_key = rx;
        this->last_rx_ext = ext_f ? ext_f : ext_r;
        this->last_rx_key_frame = cur_frame;
        this->rx_key_events++;
        uint8_t next_head = static_cast<uint8_t>((this->rx_ring_head + 1) % RX_RING_SIZE);
        if (next_head != this->rx_ring_tail) {
          this->rx_ring[this->rx_ring_head] =
              KeypadEvent{rx, rx_rise, ext_f, ext_r, cur_sf_idx, cur_sf_tag, this->active_bits, cur_frame};
          this->rx_ring_head = next_head;
        }
      }
    }
    this->prev_rx_cmd = rx;

    this->phase = PHASE_GAP;
    uint32_t gap = (this->cfg.gap_us > LAST_BIT_HOLD_US + 500)
                       ? (this->cfg.gap_us - LAST_BIT_HOLD_US)
                       : 500;
    res.next_delay_us = gap;
    return res;
  }
};

// Decode Micron MX-900 keypad scan code (byte[0]) to human-readable label
inline const char *decode_keypad_code(uint8_t code) {
  switch (code) {
    case 0x00: return "None";
    case 0x48: return "1";
    case 0x28: return "2";
    case 0x18: return "3";
    case 0x44: return "4";
    case 0x24: return "5";
    case 0x14: return "6";
    case 0x42: return "7";
    case 0x22: return "8";
    case 0x12: return "9";
    case 0x41: return "*";
    case 0x21: return "0";
    case 0x11: return "#";
    case 0x09: return "F1";
    case 0x0A: return "F2";
    case 0x0B: return "F3";
    case 0x51: return "*+# (Panic)";
    case 0x58: return "1+3 (Fire)";
    case 0x54: return "4+6 (Medical)";
    case 0x05: return "NiteWatch ARM";
    default:   return "Unknown/Combo";
  }
}

} // namespace micron_tester
