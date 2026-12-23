#pragma once

#include <Arduino.h>
#include <stdint.h>

// ============================================================================
// Micron 8-Zone (Z8020C / Z6020C / Z4120C) 24-Bit Bus Driver for ESP8266
// ============================================================================
// Reuses the standard Wemos D1 Mini wiring (Schematic.png):
//   D1 (GPIO5)  -> CLOCK_IN  (inverted: true; physical HIGH idle)
//   D2 (GPIO4)  -> DATA_IN   (inverted: true; active-LOW open-collector bus)
//   D5 (GPIO14) -> DATA_OUT  (non-inverted; HIGH drives NPN base to pull bus LOW)
//
// Verified half-cycle bus protocol:
//   - Physical falling edge (clock_active == true):
//       Cycles 0..7: sample keypad command bits (MSB first; cycle 0 is start 0)
//   - Physical rising edge (clock_active == false):
//       Cycles 0..6: drive 7-bit keypad command (0x40..0x01) onto DATA_OUT
//       Cycle  7   : release DATA_OUT (LOW)
//       Cycles 8..23: sample 16-bit panel status (DATA_1 << 8 | DATA_2)
// ============================================================================

namespace micron8z {

static const uint8_t PIN_CLOCK_DEFAULT    = 5;   // D1 / GPIO5
static const uint8_t PIN_DATA_IN_DEFAULT  = 4;   // D2 / GPIO4
static const uint8_t PIN_DATA_OUT_DEFAULT = 14;  // D5 / GPIO14

// 8-zone timing constants (matching verified ESPHome component)
static const uint32_t BUS_CLOCK_TIMEOUT_MS   = 250;
static const uint32_t BUS_MIN_EDGE_US        = 50;
static const uint32_t BUS_FRAME_GAP_US       = 2500;
static const uint8_t  BUS_FRAME_BITS_8ZONE   = 24;
static const uint8_t  BUS_FRAME_BITS_16ZONE  = 40;
static const uint8_t  BUS_CMD_BITS           = 8;
static const uint8_t  BUS_ID_REQUIRED_FRAMES = 4;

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
  uint8_t erase_1_3 = 0x58; // 1 (0x48) | 3 (0x18) -> Erase location/digit
  uint8_t hex_a     = 0x21; // 0 (or *+0 = 0x61); Z8020C accepts '0' for 0/10
  uint8_t hex_b     = 0x49; // * (0x41) | 1 (0x48) -> 11 (*+1)
  uint8_t hex_c     = 0x69; // * (0x41) | 2 (0x28) -> 12 (*+2)
  uint8_t hex_d     = 0x59; // * (0x41) | 3 (0x18) -> 13 (*+3)
  uint8_t hex_e     = 0x45; // * (0x41) | 4 (0x44) -> 14 (*+4)
  uint8_t hex_f     = 0x65; // * (0x41) | 5 (0x24) -> 15 (*+5)
};

inline uint8_t extract_zone_leds(uint16_t status) {
  // Packs Zone 1..6 (bits 0..5) and Zone 7..8 (bits 8..9) into bits 0..7
  return static_cast<uint8_t>((status & 0x003FU) | ((status >> 2) & 0x00C0U));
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

struct BusSnapshot {
  bool connected;
  uint8_t detected_bits; // 0=unknown, 24=8-zone, 40=16-zone
  uint16_t raw_status;
  uint16_t solid_status;
  uint16_t blinking_status;
  uint8_t last_cmd;
  uint8_t last_nonzero_cmd;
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
    initialized_ = false;
    synced_ = false;
    id_candidate_bits_ = 0;
    id_match_count_ = 0;
    detected_bits_ = 0;
    fast_write_pin(pin_data_out_, data_out_inv_ ? true : false);
    interrupts();
  }

  bool send_key(uint8_t keycode, uint8_t repeat = 2) {
    if (keycode == 0) return false;
    noInterrupts();
    if (cmd_repeat_ > 0 || writing_active_) {
      interrupts();
      return false;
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

  BusSnapshot snapshot() const {
    BusSnapshot s{};
    uint32_t last_ms;
    noInterrupts();
    s.detected_bits = detected_bits_;
    s.raw_status = raw_status_;
    s.solid_status = solid_status_;
    s.blinking_status = blinking_status_;
    s.last_cmd = last_cmd_;
    s.last_nonzero_cmd = last_nonzero_cmd_;
    s.filtered_frames = filtered_frames_;
    s.packets = packets_;
    s.glitches = glitches_;
    s.commands_sent = commands_sent_;
    s.tx_busy = (cmd_repeat_ > 0) || writing_active_;
    last_ms = last_packet_ms_;
    interrupts();

    uint32_t now_ms = millis();
    s.connected = (s.packets > 0) && ((now_ms - last_ms) < BUS_CLOCK_TIMEOUT_MS);
    return s;
  }

  void clear_sniffed_cmd() {
    noInterrupts();
    last_nonzero_cmd_ = 0;
    interrupts();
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

    if (clock_active) {
      // Physical falling edge: sample keypad command bits (cycles 0..7)
      if (cycle_ < BUS_CMD_BITS) {
        buf_[0] = static_cast<uint8_t>((buf_[0] << 1) | (data_bit ? 1U : 0U));
      }
    } else {
      // Physical rising edge:
      //   Cycles 0..6: drive 7-bit keypad command (only if confirmed 8-zone!)
      //   Cycle  7   : release DATA_OUT
      //   Cycles 8..23: sample 16-bit panel status
      if (cycle_ == 0) {
        if (detected_bits_ == BUS_FRAME_BITS_8ZONE && cmd_repeat_ > 0 && cmd_out_ != 0) {
          active_cmd_ = cmd_out_;
          writing_active_ = true;
        } else {
          writing_active_ = false;
        }
      }

      if (cycle_ < 7) {
        if (writing_active_) {
          bool out_bit = ((active_cmd_ & (0x40U >> cycle_)) != 0);
          drive_data_out_(out_bit);
        }
      } else if (cycle_ == 7) {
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
      } else if (cycle_ < BUS_FRAME_BITS_8ZONE) {
        uint8_t idx = (cycle_ < 16) ? 1 : 2;
        buf_[idx] = static_cast<uint8_t>((buf_[idx] << 1) | (data_bit ? 1U : 0U));
      }

      cycle_++;

      if (detected_bits_ == BUS_FRAME_BITS_8ZONE && cycle_ == BUS_FRAME_BITS_8ZONE) {
        last_packet_ms_ = millis();
        packets_++;
        if (interference_edges_ == 0) {
          commit_8zone_frame_(buf_[0], static_cast<uint16_t>((static_cast<uint16_t>(buf_[1]) << 8) | buf_[2]));
        }
        release_data_out_();
      }
    }
  }

 private:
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

  void IRAM_ATTR commit_8zone_frame_(uint8_t cmd, uint16_t status) {
    // Confirm 2 matching command frames
    if (has_pending_cmd_ && cmd == pending_cmd_) {
      last_cmd_ = cmd;
      if (cmd != 0) {
        last_nonzero_cmd_ = cmd;
      }
    } else {
      pending_cmd_ = cmd;
      has_pending_cmd_ = true;
    }

    raw_status_ = status;

    // 3-frame bitwise majority filter (removes single-frame glitches while preserving 2-on/2-off blink)
    raw_hist_[0] = raw_hist_[1];
    raw_hist_[1] = raw_hist_[2];
    raw_hist_[2] = status;
    if (raw_count_ < 3) {
      raw_count_++;
      if (raw_count_ < 3) return;
    }
    uint16_t a = raw_hist_[0];
    uint16_t b = raw_hist_[1];
    uint16_t c = raw_hist_[2];
    uint16_t filtered = static_cast<uint16_t>((a & b) | (b & c) | (a & c));

    // 6-frame blink classifier (exact same proven algorithm as ESPHome MicronStore)
    for (uint8_t i = 0; i < 5; i++) {
      filt_hist_[i] = filt_hist_[i + 1];
    }
    filt_hist_[5] = filtered;
    filtered_frames_++;

    if (filt_count_ < 6) {
      filt_count_++;
      solid_status_ = filtered;
      blinking_status_ = 0;
      return;
    }

    uint16_t h0 = filt_hist_[0], h1 = filt_hist_[1], h2 = filt_hist_[2];
    uint16_t h3 = filt_hist_[3], h4 = filt_hist_[4], h5 = filt_hist_[5];

    uint16_t any_rise = static_cast<uint16_t>((~h0 & h1) | (~h1 & h2) | (~h2 & h3) | (~h3 & h4) | (~h4 & h5));
    uint16_t any_fall = static_cast<uint16_t>((h0 & ~h1) | (h1 & ~h2) | (h2 & ~h3) | (h3 & ~h4) | (h4 & ~h5));

    uint16_t blink = static_cast<uint16_t>(any_rise & any_fall);
    uint16_t solid = static_cast<uint16_t>(h5 & ~blink);

    solid_status_ = solid;
    blinking_status_ = blink;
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
  uint8_t buf_[3]{0, 0, 0};

  volatile uint8_t id_candidate_bits_ = 0;
  volatile uint8_t id_match_count_ = 0;
  volatile uint8_t detected_bits_ = 0;

  volatile uint8_t cmd_out_ = 0;
  volatile uint8_t cmd_repeat_ = 0;
  volatile uint8_t active_cmd_ = 0;
  volatile bool writing_active_ = false;

  volatile uint16_t raw_status_ = 0;
  volatile uint16_t solid_status_ = 0;
  volatile uint16_t blinking_status_ = 0;
  volatile uint8_t last_cmd_ = 0;
  volatile uint8_t last_nonzero_cmd_ = 0;
  volatile uint32_t last_packet_ms_ = 0;
  volatile uint32_t filtered_frames_ = 0;
  volatile uint32_t packets_ = 0;
  volatile uint32_t glitches_ = 0;
  volatile uint32_t commands_sent_ = 0;

  uint8_t pending_cmd_ = 0;
  bool has_pending_cmd_ = false;
  uint16_t raw_hist_[3]{0, 0, 0};
  uint8_t raw_count_ = 0;
  uint16_t filt_hist_[6]{0, 0, 0, 0, 0, 0};
  uint8_t filt_count_ = 0;
};

Micron8zBus *Micron8zBus::instance_ = nullptr;

}  // namespace micron8z
