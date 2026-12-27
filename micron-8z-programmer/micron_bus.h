#pragma once

#include <Arduino.h>
#include <stdint.h>

// ============================================================================
// Micron 8-Zone (Z8020C) & 16-Zone (Z16040C) Dual Bus Driver for ESP8266
// ============================================================================
// Reuses the standard Wemos D1 Mini wiring (Schematic.png):
//   D1 (GPIO5)  -> CLOCK_IN  (inverted: true; physical HIGH idle)
//   D2 (GPIO4)  -> DATA_IN   (inverted: true; active-LOW open-collector bus)
//   D5 (GPIO14) -> DATA_OUT  (non-inverted; HIGH drives NPN base to pull bus LOW)
//
// Verified half-cycle bus protocol:
//   - Physical falling edge (clock_active == true):
//       Cycles 0..7  : sample 8-bit keypad command (MSB first; cycle 0 = start 0)
//       Cycles 8..11 : (16-zone only) sample 4-bit keypad DIP/partition mask [D,C,B,A]
//   - Physical rising edge (clock_active == false):
//       Cycles 0..6  : drive 7-bit keypad command (0x40..0x01) onto DATA_OUT
//       8-zone (24-bit):
//         Cycle  7    : release DATA_OUT (LOW)
//         Cycles 8..23: sample 16-bit panel status (DATA_1 << 8 | DATA_2)
//       16-zone (40-bit):
//         Cycles 7..10: drive 4-bit keypad DIP/partition mask [D,C,B,A] (0x08..0x01)
//         Cycle  11   : release DATA_OUT (LOW)
//         Cycles 8..39: sample 32-bit panel status (byte[1]<<24 | byte[2]<<16 | byte[3]<<8 | byte[4])
//
// IRAM optimization:
//   The ISR only handles tight edge timing, RX bit capture, and TX bit driving,
//   pushing completed raw frames into a 16-slot ring buffer. Majority filtering,
//   4-subframe assembly, and blink classification run in normal Flash via poll().
// ============================================================================

namespace micron8z {

static const uint8_t PIN_CLOCK_DEFAULT    = 5;   // D1 / GPIO5
static const uint8_t PIN_DATA_IN_DEFAULT  = 4;   // D2 / GPIO4
static const uint8_t PIN_DATA_OUT_DEFAULT = 14;  // D5 / GPIO14

// Timing constants (matching verified ESPHome component)
static const uint32_t BUS_CLOCK_TIMEOUT_MS   = 250;
static const uint32_t BUS_REDETECT_IDLE_MS   = 2000;
static const uint32_t BUS_MIN_EDGE_US        = 50;
static const uint32_t BUS_FRAME_GAP_US       = 2500;
static const uint8_t  BUS_FRAME_BITS_8ZONE   = 24;
static const uint8_t  BUS_FRAME_BITS_16ZONE  = 40;
static const uint8_t  BUS_CMD_BITS           = 8;
static const uint8_t  BUS_CMD_BITS_16ZONE    = 12;
static const uint8_t  BUS_ID_REQUIRED_FRAMES = 4;
static const uint8_t  BUS_BLINK_WIN_8ZONE    = 6;
static const uint8_t  BUS_BLINK_WIN_16ZONE   = 10;

// Verified 8-zone panel status bitmasks (DATA_1 << 8 | DATA_2)
static const uint16_t MASK_ZONE_1     = 0x0001U;
static const uint16_t MASK_ZONE_2     = 0x0002U;
static const uint16_t MASK_ZONE_3     = 0x0004U;
static const uint16_t MASK_ZONE_4     = 0x0008U;
static const uint16_t MASK_ZONE_5     = 0x0010U;
static const uint16_t MASK_ZONE_6     = 0x0020U;
static const uint16_t MASK_ZONE_A_S1  = 0x0040U; // S1 / Status / Partition A / Prog mode indicator
static const uint16_t MASK_BEEP_3     = 0x0080U;
static const uint16_t MASK_ZONE_7     = 0x0100U;
static const uint16_t MASK_ZONE_8     = 0x0200U;
static const uint16_t MASK_NIGHT      = 0x0400U;
static const uint16_t MASK_BIT_11     = 0x0800U;
static const uint16_t MASK_BATTERY    = 0x1000U;
static const uint16_t MASK_MAINS      = 0x2000U;
static const uint16_t MASK_ZONE_B_S2  = 0x4000U;
static const uint16_t MASK_BEEP_1     = 0x8000U;

// Verified 16-zone (Z16040C) 32-bit panel status bitmasks
// Wire order: byte[1] (DIP/beeps) | byte[2] (SF + icons) | byte[3..4] (Z1..Z16 MSB-first)
static const uint32_t MASK16_ZONES_MASK  = 0x0000FFFFUL; // Z1 = 0x8000 .. Z16 = 0x0001
static const uint32_t MASK16_NIGHT       = 0x00010000UL; // b16: Night / Moon icon
static const uint32_t MASK16_ARMED       = 0x00040000UL; // b18: Partition Armed / Lock (per-subframe)
static const uint32_t MASK16_FAULT       = 0x00080000UL; // b19: System Fault '!' icon (Data Mode ON!)
static const uint32_t MASK16_BELL        = 0x00100000UL; // b20: Alarm Bell icon
static const uint32_t MASK16_AC_MAINS    = 0x00200000UL; // b21: AC Mains icon (OFF in Prog Mode!)
static const uint32_t MASK16_SF_MASK     = 0x00C00000UL; // b23..b22: Subframe ID (00=A,10=B,01=C,11=D)
static const uint32_t MASK16_BEEP_A      = 0x01000000UL; // b24: Partition A beep
static const uint32_t MASK16_BEEP_B      = 0x02000000UL; // b25: Partition B beep
static const uint32_t MASK16_BEEP_C      = 0x04000000UL; // b26: Partition C beep
static const uint32_t MASK16_BEEP_D      = 0x08000000UL; // b27: Partition D beep

// Verified single-key scan codes (7-bit row/col matrix)
static const uint8_t KEY_1    = 0x48;
static const uint8_t KEY_2    = 0x28;
static const uint8_t KEY_3    = 0x18;
static const uint8_t KEY_4    = 0x44;
static const uint8_t KEY_5    = 0x24;
static const uint8_t KEY_6    = 0x14;
static const uint8_t KEY_7    = 0x42;
static const uint8_t KEY_8    = 0x22;
static const uint8_t KEY_9    = 0x12;
static const uint8_t KEY_STAR = 0x41;
static const uint8_t KEY_0    = 0x21;
static const uint8_t KEY_HASH = 0x11;
static const uint8_t KEY_F1   = 0x09;
static const uint8_t KEY_F2   = 0x0A;
static const uint8_t KEY_F3   = 0x0B;

// Two-key combination defaults derived from 3x4 keypad matrix OR
// (Configurable at runtime via Web UI + Keypad Sniffer if needed)
struct KeyComboConfig {
  uint8_t erase_1_3 = 0x58; // 1 (0x48) | 3 (0x18) -> 8-zone Erase location/digit
  uint8_t hex_a     = 0x21; // 8-zone Digit 0 (10): KEY_0 (16-zone uses hex_10_star0 for *+0 = 10)
  uint8_t hex_10    = 0x61; // * (0x41) | 0 (0x21) -> 16-zone Hex A / 10 (*+0)
  uint8_t hex_b     = 0x49; // * (0x41) | 1 (0x48) -> 11 (*+1)
  uint8_t hex_c     = 0x69; // * (0x41) | 2 (0x28) -> 12 (*+2)
  uint8_t hex_d     = 0x59; // * (0x41) | 3 (0x18) -> 13 (*+3)
  uint8_t hex_e     = 0x45; // * (0x41) | 4 (0x44) -> 14 (*+4)
  uint8_t hex_f     = 0x65; // * (0x41) | 5 (0x24) -> 15 (*+5)
};

// Packs 8-zone Zone 1..6 (bits 0..5) and Zone 7..8 (bits 8..9) into bits 0..7
inline uint8_t extract_zone_leds(uint32_t status) {
  return static_cast<uint8_t>((status & 0x003FUL) | ((status >> 2) & 0x00C0UL));
}

// Extracts 16-zone Zone 1..16 (MSB-first: Z1=0x8000 .. Z16=0x0001) into LSB-first mask
// where bit 0 = Zone 1, bit 1 = Zone 2, ..., bit 15 = Zone 16.
inline uint16_t extract_zone_leds_16z(uint32_t status) {
  uint16_t raw = static_cast<uint16_t>(status & 0xFFFFUL);
  uint16_t out = 0;
  for (uint8_t i = 0; i < 16; i++) {
    if ((raw & (0x8000U >> i)) != 0) {
      out |= static_cast<uint16_t>(1U << i);
    }
  }
  return out;
}

// Unified zone LED extractor returning bit 0 = Zone 1 .. bit 7/15 = Zone 8/16
inline uint16_t extract_zone_leds_any(uint32_t status, bool is_16zone) {
  return is_16zone ? extract_zone_leds_16z(status)
                   : static_cast<uint16_t>(extract_zone_leds(status));
}

inline uint8_t char_to_single_key(char c) {
  switch (c) {
    case '1': return KEY_1;
    case '2': return KEY_2;
    case '3': return KEY_3;
    case '4': return KEY_4;
    case '5': return KEY_5;
    case '6': return KEY_6;
    case '7': return KEY_7;
    case '8': return KEY_8;
    case '9': return KEY_9;
    case '0': return KEY_0;
    case '*': return KEY_STAR;
    case '#': return KEY_HASH;
    default:  return 0;
  }
}

// 8-zone (Z8020C) nibble -> keypad scan code
// (0x0=erased/1+3, 0x1..0x9=1..9, 0xA=0/10, 0xB..0xF=*+1..*+5)
inline uint8_t nibble_to_key(uint8_t nib, const KeyComboConfig &combos) {
  switch (nib & 0x0FU) {
    case 0x0: return combos.erase_1_3; // Erased
    case 0x1: return KEY_1;
    case 0x2: return KEY_2;
    case 0x3: return KEY_3;
    case 0x4: return KEY_4;
    case 0x5: return KEY_5;
    case 0x6: return KEY_6;
    case 0x7: return KEY_7;
    case 0x8: return KEY_8;
    case 0x9: return KEY_9;
    case 0xA: return combos.hex_a;     // Digit 0 (10)
    case 0xB: return combos.hex_b;     // 11 (*+1)
    case 0xC: return combos.hex_c;     // 12 (*+2)
    case 0xD: return combos.hex_d;     // 13 (*+3)
    case 0xE: return combos.hex_e;     // 14 (*+4)
    case 0xF: return combos.hex_f;     // 15 (*+5)
    default:  return 0;
  }
}

// 16-zone (Z16040C) hex digit (0x0..0xF) -> keypad scan code
// (0..9 = KEY_0..KEY_9, 0xA = *+0 (10), 0xB..0xF = *+1..*+5 (11..15))
inline uint8_t hex16_to_key(uint8_t hex_digit, const KeyComboConfig &combos) {
  switch (hex_digit & 0x0FU) {
    case 0x0: return KEY_0;
    case 0x1: return KEY_1;
    case 0x2: return KEY_2;
    case 0x3: return KEY_3;
    case 0x4: return KEY_4;
    case 0x5: return KEY_5;
    case 0x6: return KEY_6;
    case 0x7: return KEY_7;
    case 0x8: return KEY_8;
    case 0x9: return KEY_9;
    case 0xA: return combos.hex_10; // 10 (*+0)
    case 0xB: return combos.hex_b;  // 11 (*+1)
    case 0xC: return combos.hex_c;  // 12 (*+2)
    case 0xD: return combos.hex_d;  // 13 (*+3)
    case 0xE: return combos.hex_e;  // 14 (*+4)
    case 0xF: return combos.hex_f;  // 15 (*+5)
    default:  return 0;
  }
}

struct BusSnapshot {
  bool connected;
  uint8_t detected_bits; // 0=unknown, 24=8-zone, 40=16-zone
  uint32_t raw_status;
  uint32_t latest_filtered; // Latest clean frame (3-frame maj on 8z; latest 4-SF cycle on 16z)
  uint32_t solid_status;
  uint32_t blinking_status;
  uint32_t window_or_status; // OR of all frames in current blink window (ideal for flashing recall!)
  uint8_t part16_armed;      // bit0=A, bit1=B, bit2=C, bit3=D (solid armed)
  uint8_t part16_blinking;   // bit0=A, bit1=B, bit2=C, bit3=D (blinking)
  uint32_t sf16_status[4];   // Per-partition subframe status [A,B,C,D]
  uint8_t partition_mask;    // Configured 16-zone keypad TX DIP mask (bit0=A .. bit3=D)
  uint8_t last_cmd;
  uint8_t last_nonzero_cmd;
  uint8_t last_nonzero_ext;  // 16-zone sniffed C8..C11 DIP mask for last_nonzero_cmd
  uint32_t filtered_frames;
  uint32_t packets;
  uint32_t glitches;
  uint32_t commands_sent;
  bool tx_busy;
};

// Direct fast GPIO helpers for ESP8266 IRAM ISR (with host-test fallback)
#ifdef ESP8266
static inline bool IRAM_ATTR fast_read_pin(uint8_t pin) {
  return ((GPI >> pin) & 1U) != 0;
}
static inline void IRAM_ATTR fast_write_pin(uint8_t pin, bool high) {
  if (high) {
    GPOS = (1UL << pin);
  } else {
    GPOC = (1UL << pin);
  }
}
#else
extern bool mock_digital_read(uint8_t pin);
extern void mock_digital_write(uint8_t pin, bool high);
#ifndef IRAM_ATTR
#define IRAM_ATTR
#endif
static inline bool fast_read_pin(uint8_t pin) { return mock_digital_read(pin); }
static inline void fast_write_pin(uint8_t pin, bool high) { mock_digital_write(pin, high); }
#endif

class Micron8zBus {
 public:
  void begin(uint8_t pin_clk = PIN_CLOCK_DEFAULT,
             uint8_t pin_data_in = PIN_DATA_IN_DEFAULT,
             uint8_t pin_data_out = PIN_DATA_OUT_DEFAULT,
             bool clk_inverted = true,
             bool data_in_inverted = true,
             bool data_out_inverted = false) {
    pin_clk_ = pin_clk;
    pin_data_in_ = pin_data_in;
    pin_data_out_ = pin_data_out;
    clk_inv_ = clk_inverted;
    data_in_inv_ = data_in_inverted;
    data_out_inv_ = data_out_inverted;

#ifdef ESP8266
    pinMode(pin_clk_, INPUT);
    pinMode(pin_data_in_, INPUT);
    pinMode(pin_data_out_, OUTPUT);
#endif
    fast_write_pin(pin_data_out_, data_out_inv_ ? true : false);

    instance_ = this;
#ifdef ESP8266
    attachInterrupt(digitalPinToInterrupt(pin_clk_), isr_trampoline_, CHANGE);
#endif
  }

  void set_inversions(bool clk_inv, bool data_in_inv, bool data_out_inv) {
    noInterrupts();
    clk_inv_ = clk_inv;
    data_in_inv_ = data_in_inv;
    data_out_inv_ = data_out_inv;
    reset_isr_state_locked_();
    fast_write_pin(pin_data_out_, data_out_inv_ ? true : false);
    interrupts();
    reset_filter_state_();
  }

  void set_partition_mask(uint8_t mask) {
    noInterrupts();
    partition_mask_ = static_cast<uint8_t>(mask & 0x0FU);
    interrupts();
  }

  uint8_t partition_mask() const {
    return partition_mask_;
  }

  uint8_t default_repeat() const {
    return (detected_bits_ == BUS_FRAME_BITS_16ZONE) ? 8 : 2;
  }

  bool send_key(uint8_t keycode, uint8_t repeat = 0) {
    if (keycode == 0) return false;
    noInterrupts();
    if (cmd_repeat_ > 0 || writing_active_) {
      interrupts();
      return false;
    }
    if (repeat == 0) {
      repeat = (detected_bits_ == BUS_FRAME_BITS_16ZONE) ? 8 : 2;
    }
    cmd_out_ = keycode;
    cmd_repeat_ = repeat;
    commands_sent_++;
    interrupts();
    return true;
  }

  void cancel_tx() {
    noInterrupts();
    cmd_out_ = 0;
    cmd_repeat_ = 0;
    writing_active_ = false;
    fast_write_pin(pin_data_out_, data_out_inv_ ? true : false);
    interrupts();
  }

  // Reset blink/window history (called before reading flashing recall screens on 16-zone
  // so LEDs from the previous recall step never bleed into the new step).
  void reset_blink_window() {
    poll();
    filt_count_ = 0;
    window_or_status_ = 0;
    blinking_status_ = 0;
    part16_blinking_ = 0;
    sf16_seen_mask_ = 0;
  }

  // Drain completed frames from ISR ring buffer and update filters (runs in Flash/IROM!)
  void poll() {
    // Auto-reset board detection if bus has been completely silent for >2s (supports hot-swap!)
    uint32_t now_ms = millis();
    uint32_t last_ms;
    uint8_t cur_bits;
    noInterrupts();
    last_ms = last_packet_ms_;
    cur_bits = detected_bits_;
    interrupts();

    if (cur_bits != 0 && last_ms != 0 && (now_ms - last_ms) > BUS_REDETECT_IDLE_MS) {
      noInterrupts();
      if (detected_bits_ != 0 && (millis() - last_packet_ms_) > BUS_REDETECT_IDLE_MS) {
        id_candidate_bits_ = 0;
        id_match_count_ = 0;
        detected_bits_ = 0;
        ring_tail_ = ring_head_;
      }
      interrupts();
      reset_filter_state_();
      return;
    }

    while (true) {
      RawFrame fr;
      noInterrupts();
      if (ring_tail_ == ring_head_) {
        interrupts();
        break;
      }
      fr = ring_[ring_tail_];
      ring_tail_ = static_cast<uint8_t>((ring_tail_ + 1U) & (RING_SIZE - 1U));
      interrupts();

      process_frame_(fr);
    }
  }

  BusSnapshot snapshot() {
    poll();

    BusSnapshot s{};
    uint32_t last_ms;
    noInterrupts();
    s.detected_bits = detected_bits_;
    s.partition_mask = partition_mask_;
    s.packets = packets_;
    s.glitches = glitches_;
    s.commands_sent = commands_sent_;
    s.tx_busy = (cmd_repeat_ > 0) || writing_active_;
    last_ms = last_packet_ms_;
    interrupts();

    s.raw_status = raw_status_;
    s.latest_filtered = latest_filtered_;
    s.solid_status = solid_status_;
    s.blinking_status = blinking_status_;
    s.window_or_status = window_or_status_;
    s.part16_armed = part16_armed_;
    s.part16_blinking = part16_blinking_;
    for (uint8_t i = 0; i < 4; i++) {
      s.sf16_status[i] = sf16_status_[i];
    }
    s.last_cmd = last_cmd_;
    s.last_nonzero_cmd = last_nonzero_cmd_;
    s.last_nonzero_ext = last_nonzero_ext_;
    s.filtered_frames = filtered_frames_;

    uint32_t now_ms = millis();
    s.connected = (s.packets > 0) && ((now_ms - last_ms) < BUS_CLOCK_TIMEOUT_MS);
    return s;
  }

  void clear_sniffed_cmd() {
    last_nonzero_cmd_ = 0;
    last_nonzero_ext_ = 0;
  }

  // Exposed for host unit tests (called directly from simulated bus)
  void IRAM_ATTR handle_edge_isr() {
    uint32_t now_us = micros();
    bool raw_clk = fast_read_pin(pin_clk_);
    bool clock_active = clk_inv_ ? !raw_clk : raw_clk;

    if (!initialized_) {
      last_edge_us_ = now_us;
      last_clock_active_ = clock_active;
      initialized_ = true;
      synced_ = false;
      return;
    }

    uint32_t dt_us = now_us - last_edge_us_;
    if (dt_us < BUS_MIN_EDGE_US) {
      glitches_++;
      return;
    }

    bool new_frame = (dt_us > BUS_FRAME_GAP_US);
    if (!new_frame && clock_active == last_clock_active_) {
      glitches_++;
      interference_edges_++;
      return;
    }

    last_edge_us_ = now_us;
    last_clock_active_ = clock_active;

    if (new_frame) {
      if (synced_ && detected_bits_ == 0 && interference_edges_ == 0) {
        uint8_t prev = cycle_;
        if (prev == BUS_FRAME_BITS_8ZONE || prev == BUS_FRAME_BITS_16ZONE) {
          if (prev == id_candidate_bits_) {
            id_match_count_++;
          } else {
            id_candidate_bits_ = prev;
            id_match_count_ = 1;
          }
          if (id_match_count_ >= BUS_ID_REQUIRED_FRAMES) {
            detected_bits_ = prev;
          }
        } else {
          id_candidate_bits_ = 0;
          id_match_count_ = 0;
        }
      }

      interference_edges_ = 0;
      if (clock_active) {
        synced_ = true;
        cycle_ = 0;
        buf_[0] = 0;
        buf_[1] = 0;
        buf_[2] = 0;
        buf_[3] = 0;
        buf_[4] = 0;
        ext_nibble_ = 0;
        writing_active_ = false;
        active_cmd_ = 0;
        release_data_out_();
      } else {
        synced_ = false;
        writing_active_ = false;
        release_data_out_();
        return;
      }
    }

    if (!synced_) return;

    bool raw_dat = fast_read_pin(pin_data_in_);
    bool data_bit = data_in_inv_ ? !raw_dat : raw_dat;
    uint8_t cur_bits = detected_bits_;
    uint8_t cmd_cycles = (cur_bits == BUS_FRAME_BITS_16ZONE) ? BUS_CMD_BITS_16ZONE : BUS_CMD_BITS;

    if (clock_active) {
      // Physical falling edge:
      //   Cycles 0..7  : sample keypad command bits
      //   Cycles 8..11 : (16-zone) sample keypad 4-bit DIP/partition mask [D,C,B,A]
      if (cycle_ < BUS_CMD_BITS) {
        buf_[0] = static_cast<uint8_t>((buf_[0] << 1) | (data_bit ? 1U : 0U));
      } else if (cur_bits == BUS_FRAME_BITS_16ZONE && cycle_ < BUS_CMD_BITS_16ZONE) {
        ext_nibble_ = static_cast<uint8_t>((ext_nibble_ << 1) | (data_bit ? 1U : 0U));
      } else if (cycle_ >= cmd_cycles) {
        release_data_out_();
      }
    } else {
      // Physical rising edge:
      //   Cycles >= 8: sample panel status bits BEFORE updating DATA_OUT for next cycle
      if (cycle_ >= BUS_CMD_BITS && cycle_ < BUS_FRAME_BITS_16ZONE) {
        uint8_t idx = static_cast<uint8_t>(cycle_ >> 3);
        buf_[idx] = static_cast<uint8_t>((buf_[idx] << 1) | (data_bit ? 1U : 0U));
      }

      if (cycle_ == 0) {
        if ((cur_bits == BUS_FRAME_BITS_8ZONE || cur_bits == BUS_FRAME_BITS_16ZONE) &&
            cmd_repeat_ > 0 && cmd_out_ != 0) {
          active_cmd_ = cmd_out_;
          active_part_mask_ = partition_mask_;
          writing_active_ = true;
        } else {
          writing_active_ = false;
        }
      }

      if (cycle_ < 7) {
        if (writing_active_) {
          drive_data_out_((active_cmd_ & (0x40U >> cycle_)) != 0);
        } else {
          release_data_out_();
        }
      } else if (cycle_ < static_cast<uint8_t>(cmd_cycles - 1)) {
        // 16-zone only (rising edges 7..10): drive 4-bit DIP/partition mask [D,C,B,A]
        if (writing_active_) {
          uint8_t shift = static_cast<uint8_t>((cmd_cycles - 2U) - cycle_);
          drive_data_out_((active_part_mask_ & (1U << shift)) != 0);
        } else {
          release_data_out_();
        }
      } else if (cycle_ == static_cast<uint8_t>(cmd_cycles - 1)) {
        // Rising edge 7 (8-zone) or 11 (16-zone): release DATA_OUT
        release_data_out_();
        if (writing_active_) {
          writing_active_ = false;
          if (cmd_repeat_ > 0) {
            cmd_repeat_--;
          }
          if (cmd_repeat_ == 0) {
            cmd_out_ = 0;
          }
        }
      }

      if (cycle_ < 255) {
        cycle_++;
      }

      if (cur_bits > 0 && cycle_ == cur_bits) {
        last_packet_ms_ = millis();
        packets_++;
        if (interference_edges_ == 0) {
          uint32_t st;
          if (cur_bits == BUS_FRAME_BITS_8ZONE) {
            st = (static_cast<uint32_t>(buf_[1]) << 8) | static_cast<uint32_t>(buf_[2]);
          } else {
            st = (static_cast<uint32_t>(buf_[1]) << 24) |
                 (static_cast<uint32_t>(buf_[2]) << 16) |
                 (static_cast<uint32_t>(buf_[3]) << 8) |
                 static_cast<uint32_t>(buf_[4]);
          }
          uint8_t next_head = static_cast<uint8_t>((ring_head_ + 1U) & (RING_SIZE - 1U));
          if (next_head != ring_tail_) {
            ring_[ring_head_].bits = cur_bits;
            ring_[ring_head_].cmd = buf_[0];
            ring_[ring_head_].ext = ext_nibble_;
            ring_[ring_head_].status = st;
            ring_head_ = next_head;
          }
        }
        release_data_out_();
      }
    }
  }

 private:
  static const uint8_t RING_SIZE = 16; // Power of 2

  struct RawFrame {
    uint8_t bits;
    uint8_t cmd;
    uint8_t ext;
    uint32_t status;
  };

  static void IRAM_ATTR isr_trampoline_() {
    if (instance_ != nullptr) {
      instance_->handle_edge_isr();
    }
  }

  inline void IRAM_ATTR drive_data_out_(bool active) {
    bool pin_high = data_out_inv_ ? !active : active;
    fast_write_pin(pin_data_out_, pin_high);
  }

  inline void IRAM_ATTR release_data_out_() {
    drive_data_out_(false);
  }

  void reset_isr_state_locked_() {
    initialized_ = false;
    synced_ = false;
    id_candidate_bits_ = 0;
    id_match_count_ = 0;
    detected_bits_ = 0;
    ring_head_ = 0;
    ring_tail_ = 0;
  }

  void reset_filter_state_() {
    filter_bits_ = 0;
    raw_status_ = 0;
    latest_filtered_ = 0;
    solid_status_ = 0;
    blinking_status_ = 0;
    window_or_status_ = 0;
    part16_armed_ = 0;
    part16_blinking_ = 0;
    for (uint8_t i = 0; i < 4; i++) {
      sf16_zones_[i] = 0;
      sf16_hdr_[i] = 0;
      sf16_status_[i] = 0;
    }
    sf16_seen_mask_ = 0;
    raw_count_ = 0;
    filt_count_ = 0;
    has_pending_cmd_ = false;
    pending_cmd_ = 0;
  }

  // Runs in normal Flash (IROM), NOT IRAM!
  void process_frame_(const RawFrame &fr) {
    if (fr.bits != filter_bits_) {
      reset_filter_state_();
      filter_bits_ = fr.bits;
    }

    // Confirm 2 matching command frames
    if (fr.cmd == 0x00) {
      last_cmd_ = 0x00;
      pending_cmd_ = 0x00;
      has_pending_cmd_ = false;
    } else if (has_pending_cmd_ && fr.cmd == pending_cmd_) {
      last_cmd_ = fr.cmd;
      last_nonzero_cmd_ = fr.cmd;
      if (fr.bits == BUS_FRAME_BITS_16ZONE) {
        last_nonzero_ext_ = fr.ext;
      }
    } else {
      pending_cmd_ = fr.cmd;
      has_pending_cmd_ = true;
    }

    raw_status_ = fr.status;

    uint32_t filtered = 0;
    uint8_t filtered_parts = 0;

    if (fr.bits == BUS_FRAME_BITS_8ZONE) {
      // 3-frame bitwise majority filter (removes single-frame glitches while preserving 2-on/2-off blink)
      raw_hist_[0] = raw_hist_[1];
      raw_hist_[1] = raw_hist_[2];
      raw_hist_[2] = fr.status;
      if (raw_count_ < 3) {
        raw_count_++;
        if (raw_count_ < 3) return;
      }
      uint32_t a = raw_hist_[0];
      uint32_t b = raw_hist_[1];
      uint32_t c = raw_hist_[2];
      filtered = (a & b) | (b & c) | (a & c);
    } else if (fr.bits == BUS_FRAME_BITS_16ZONE) {
      // 16-zone Z16040C cycles 4 partition subframes in byte[2] bits 7..6:
      //   00 (0x00) -> Partition A (idx 0)
      //   10 (0x80) -> Partition B (idx 1)
      //   01 (0x40) -> Partition C (idx 2)
      //   11 (0xC0) -> Partition D (idx 3)
      uint8_t sf_bits = static_cast<uint8_t>((fr.status >> 22) & 0x03U);
      uint8_t part_idx = static_cast<uint8_t>(((sf_bits & 0x02U) ? 1U : 0U) | ((sf_bits & 0x01U) ? 2U : 0U));

      sf16_zones_[part_idx] = fr.status & 0x0000FFFFUL;
      sf16_hdr_[part_idx] = fr.status & 0xFF3F0000UL;
      sf16_seen_mask_ |= static_cast<uint8_t>(1U << part_idx);

      if (sf16_seen_mask_ != 0x0FU) {
        return; // Wait until all 4 partition subframes (A, B, C, D) have arrived (~101 ms)
      }
      sf16_seen_mask_ = 0;

      uint32_t all_zones = 0;
      uint32_t all_hdr = 0;
      for (uint8_t i = 0; i < 4; i++) {
        sf16_status_[i] = sf16_hdr_[i] | sf16_zones_[i];
        all_zones |= sf16_zones_[i];
        all_hdr |= sf16_hdr_[i];
        if ((sf16_hdr_[i] & MASK16_ARMED) != 0) {
          filtered_parts |= static_cast<uint8_t>(1U << i);
        }
      }
      filtered = all_hdr | all_zones;
    } else {
      return;
    }

    latest_filtered_ = filtered;
    filtered_frames_++;

    const uint8_t win = (fr.bits == BUS_FRAME_BITS_16ZONE) ? BUS_BLINK_WIN_16ZONE : BUS_BLINK_WIN_8ZONE;
    for (uint8_t i = 0; i < win - 1; i++) {
      filt_hist_[i] = filt_hist_[i + 1];
      part16_hist_[i] = part16_hist_[i + 1];
    }
    filt_hist_[win - 1] = filtered;
    part16_hist_[win - 1] = filtered_parts;

    if (filt_count_ < win) {
      filt_count_++;
      uint32_t wor = 0;
      for (uint8_t i = static_cast<uint8_t>(win - filt_count_); i < win; i++) {
        wor |= filt_hist_[i];
      }
      window_or_status_ = wor;
      solid_status_ = filtered;
      blinking_status_ = 0;
      part16_armed_ = filtered_parts;
      part16_blinking_ = 0;
      return;
    }

    uint32_t any_rise = 0;
    uint32_t any_fall = 0;
    uint32_t wor = filt_hist_[0];
    uint8_t p_rise = 0;
    uint8_t p_fall = 0;
    for (uint8_t i = 0; i < win - 1; i++) {
      uint32_t a = filt_hist_[i];
      uint32_t b = filt_hist_[i + 1];
      any_rise |= (~a & b);
      any_fall |= (a & ~b);
      wor |= b;

      uint8_t pa = part16_hist_[i];
      uint8_t pb = part16_hist_[i + 1];
      p_rise = static_cast<uint8_t>(p_rise | (~pa & pb));
      p_fall = static_cast<uint8_t>(p_fall | (pa & ~pb));
    }

    uint32_t blink = any_rise & any_fall;
    uint32_t solid = filtered & ~blink;
    uint8_t p_blink = static_cast<uint8_t>(p_rise & p_fall);
    uint8_t p_solid = static_cast<uint8_t>(filtered_parts & ~p_blink);

    window_or_status_ = wor;
    solid_status_ = solid;
    blinking_status_ = blink;
    part16_armed_ = p_solid;
    part16_blinking_ = p_blink;
  }

  static Micron8zBus *instance_;

  uint8_t pin_clk_ = PIN_CLOCK_DEFAULT;
  uint8_t pin_data_in_ = PIN_DATA_IN_DEFAULT;
  uint8_t pin_data_out_ = PIN_DATA_OUT_DEFAULT;
  bool clk_inv_ = true;
  bool data_in_inv_ = true;
  bool data_out_inv_ = false;

  volatile uint32_t last_edge_us_ = 0;
  volatile bool initialized_ = false;
  volatile bool last_clock_active_ = false;
  volatile bool synced_ = false;
  volatile uint8_t cycle_ = 0;
  volatile uint8_t interference_edges_ = 0;
  uint8_t buf_[5]{0, 0, 0, 0, 0};
  uint8_t ext_nibble_ = 0;

  volatile uint8_t id_candidate_bits_ = 0;
  volatile uint8_t id_match_count_ = 0;
  volatile uint8_t detected_bits_ = 0;

  volatile uint8_t cmd_out_ = 0;
  volatile uint8_t cmd_repeat_ = 0;
  volatile uint8_t active_cmd_ = 0;
  volatile uint8_t partition_mask_ = 0x0F; // Default: all 4 partitions A-D enabled (DIP 1-4 ON)
  volatile uint8_t active_part_mask_ = 0x0F;
  volatile bool writing_active_ = false;

  volatile uint32_t last_packet_ms_ = 0;
  volatile uint32_t packets_ = 0;
  volatile uint32_t glitches_ = 0;
  volatile uint32_t commands_sent_ = 0;

  RawFrame ring_[RING_SIZE]{};
  volatile uint8_t ring_head_ = 0;
  volatile uint8_t ring_tail_ = 0;

  // Non-ISR filter state (processed in Flash via poll())
  uint8_t filter_bits_ = 0;
  uint32_t raw_status_ = 0;
  uint32_t latest_filtered_ = 0;
  uint32_t solid_status_ = 0;
  uint32_t blinking_status_ = 0;
  uint32_t window_or_status_ = 0;
  uint8_t part16_armed_ = 0;
  uint8_t part16_blinking_ = 0;
  uint32_t sf16_zones_[4]{0, 0, 0, 0};
  uint32_t sf16_hdr_[4]{0, 0, 0, 0};
  uint32_t sf16_status_[4]{0, 0, 0, 0};
  uint8_t sf16_seen_mask_ = 0;

  uint8_t last_cmd_ = 0;
  uint8_t last_nonzero_cmd_ = 0;
  uint8_t last_nonzero_ext_ = 0;
  uint32_t filtered_frames_ = 0;

  uint8_t pending_cmd_ = 0;
  bool has_pending_cmd_ = false;
  uint32_t raw_hist_[3]{0, 0, 0};
  uint8_t raw_count_ = 0;
  uint32_t filt_hist_[BUS_BLINK_WIN_16ZONE]{};
  uint8_t part16_hist_[BUS_BLINK_WIN_16ZONE]{};
  uint8_t filt_count_ = 0;
};

Micron8zBus *Micron8zBus::instance_ = nullptr;

}  // namespace micron8z
