#pragma once

#include "esphome/core/defines.h"
#include "esphome/core/component.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/preferences.h"
#ifdef USE_MICRON_I2C
#include "esphome/components/i2c/i2c_bus.h"
#endif
#include <queue>

namespace esphome
{
  namespace micron
  {
    static const char *const MICRON_COMPONENT_VERSION = "0.5.0";

    // Interface board hardware revision constants
    static const uint8_t MICRON_BOARD_REV1_PASSIVE = 1; // Rev 1.0: passive 10k/3k dividers, no expander
    static const uint8_t MICRON_BOARD_REV2_ACTIVE  = 2; // Rev 2.0: active NPN Q3/Q4, optional PCF8574
    static const uint8_t MICRON_BOARD_REV2_PASSIVE = 3; // Rev 2.0: passive 10k/3k fallback, optional PCF8574

    // Optional 8-channel PCF8574 / PCF8574A I2C input expander constants
    static const uint8_t  MICRON_EXPANDER_INPUT_COUNT      = 8;
    static const uint8_t  MICRON_PCF8574_DEFAULT_ADDR      = 0x20;
    static const uint8_t  MICRON_PCF8574A_ALT_ADDR         = 0x38;
    static const uint32_t MICRON_EXPANDER_POLL_MS          = 100;
    static const uint8_t  MICRON_EXPANDER_MAX_ERROR_STREAK = 5;

    // Micron board type constants
    static const uint8_t MICRON_TYPE_UNKNOWN = 0;
    static const uint8_t MICRON_TYPE_8ZONE   = 8;
    static const uint8_t MICRON_TYPE_16ZONE  = 16;

    // Timing variables
    static const uint32_t MICRON_CLOCK_TIMEOUT_MS = 150;     // Allow several missed frames (~32 ms/frame on 8-zone)
    static const uint32_t MICRON_MIN_US = 50;                // Glitch filter (< 100-200 us valid half-cycle)
    static const uint32_t MICRON_FRAME_GAP_US = 2500;        // Inter-frame gap (> 325 us intra-frame, < 4450 us 16-zone gap)
    static const uint8_t MICRON_ID_REQUIRED_FRAMES = 4;      // Consecutive matching frames to lock board type
    static const uint32_t MICRON_BLINK_HALF_PERIOD_MS = 250; // 250 ms ON / 250 ms OFF = 2 Hz blink output
    static const uint32_t MICRON_RHYTHMIC_BEEP_GAP_MS = 2600; // Max interval between rhythmic exit/entry beeps
    static const uint32_t MICRON_ARMING_ENTER_WINDOW_MS = 4000; // Post-arm window to classify rhythmic beep as Arming

    static const uint8_t MICRON_INTERIM_NONE    = 0;
    static const uint8_t MICRON_INTERIM_ARMING  = 1;
    static const uint8_t MICRON_INTERIM_PENDING = 2;

    // Default packet length
    static const uint8_t MICRON_PACKET_LEN = 5; // was 3, changed to 5 to support 16 zone version
    // Frame and packet length size is different for the 8 and 16 Zone versions
    static const uint8_t MICRON_FRAME_SIZE_8ZONE = 24;
    static const uint8_t MICRON_PACKET_LEN_8ZONE = 3;
    static const uint8_t MICRON_FRAME_SIZE_16ZONE = 40;
    static const uint8_t MICRON_PACKET_LEN_16ZONE = 5;

    static const uint8_t MICRON_COMMAND_FRAME_SIZE = 8;         // 8-zone: 8-bit command on cycles 0..7
    static const uint8_t MICRON_COMMAND_FRAME_SIZE_16ZONE = 12; // 16-zone: 8-bit command (0..7) + 4-bit DIP/partition mask (8..11)
    static const uint8_t MICRON16_DEFAULT_PARTITION_MASK = 0x0F; // bit3=DIP4/Part D, bit2=DIP3/Part C, bit1=DIP2/Part B, bit0=DIP1/Part A
    static const uint8_t MICRON_BYTE_COMMAND = 0;
    static const uint8_t MICRON_BYTE_DATA_1 = 1;
    static const uint8_t MICRON_BYTE_DATA_2 = 2;
    // 3 and 4 only needed for the 16 zone version
    static const uint8_t MICRON_BYTE_DATA_3 = 3;
    static const uint8_t MICRON_BYTE_DATA_4 = 4;

    // Keypad data values
    static const uint16_t MICRON_KEYPAD_1 = 0x48;
    static const uint16_t MICRON_KEYPAD_2 = 0x28;
    static const uint16_t MICRON_KEYPAD_3 = 0x18;
    static const uint16_t MICRON_KEYPAD_4 = 0x44;
    static const uint16_t MICRON_KEYPAD_5 = 0x24;
    static const uint16_t MICRON_KEYPAD_6 = 0x14;
    static const uint16_t MICRON_KEYPAD_7 = 0x42;
    static const uint16_t MICRON_KEYPAD_8 = 0x22;
    static const uint16_t MICRON_KEYPAD_9 = 0x12;
    static const uint16_t MICRON_KEYPAD_STAR = 0x41;
    static const uint16_t MICRON_KEYPAD_0 = 0x21;
    static const uint16_t MICRON_KEYPAD_HASH = 0x11;
    static const uint16_t MICRON_KEYPAD_F1 = 0x09;
    static const uint16_t MICRON_KEYPAD_F2 = 0x0a;
    static const uint16_t MICRON_KEYPAD_F3 = 0x0b;

    // Zone mask values (lower 16 bits: DATA_1 << 8 | DATA_2)
    static const uint32_t MICRON_ZONE_1_MASK = 0x00000001UL;
    static const uint32_t MICRON_ZONE_2_MASK = 0x00000002UL;
    static const uint32_t MICRON_ZONE_3_MASK = 0x00000004UL;
    static const uint32_t MICRON_ZONE_4_MASK = 0x00000008UL;
    static const uint32_t MICRON_ZONE_5_MASK = 0x00000010UL;
    static const uint32_t MICRON_ZONE_6_MASK = 0x00000020UL;
    static const uint32_t MICRON_ZONE_A_MASK = 0x00000040UL;
    static const uint32_t MICRON_KEY_BEEP_3_MASK = 0x00000080UL; // b7: Partition A beeper (solid tone while ON)
    static const uint32_t MICRON_BEEP_A_MASK = MICRON_KEY_BEEP_3_MASK;
    static const uint32_t MICRON_ZONE_7_MASK = 0x00000100UL;
    static const uint32_t MICRON_ZONE_8_MASK = 0x00000200UL;
    static const uint32_t MICRON_NIGHT_ARMED_MASK = 0x00000400UL;
    static const uint32_t MICRON_0800_MASK = 0x00000800UL;
    static const uint32_t MICRON_BATTERY_MASK = 0x00001000UL;
    static const uint32_t MICRON_M_MASK = 0x00002000UL;
    static const uint32_t MICRON_ZONE_B_MASK = 0x00004000UL;
    static const uint32_t MICRON_KEY_BEEP_1_MASK = 0x00008000UL; // b15: Partition B beeper (solid tone while ON)
    static const uint32_t MICRON_BEEP_B_MASK = MICRON_KEY_BEEP_1_MASK;

    // 16-zone Z16040C verified masks (wire order: byte[1]<<24 | byte[2]<<16 | byte[3]<<8 | byte[4])
    // byte[1] bits 7..4 (b31..b28, C8..C11): Keypad -> Panel 4-bit DIP/partition mask [D, C, B, A]
    // byte[1] bits 3..0 (b27..b24, C12..C15): Panel -> Keypad per-partition beepers [D, C, B, A]
    // byte[2] & 0xC0 (b23..b22): 4-partition subframe selector (00=Part A, 10=Part B, 01=Part C, 11=Part D)
    static const uint32_t MICRON16_BEEP_A_MASK    = 0x01000000UL; // b24: Partition A beeper
    static const uint32_t MICRON16_BEEP_B_MASK    = 0x02000000UL; // b25: Partition B beeper
    static const uint32_t MICRON16_BEEP_C_MASK    = 0x04000000UL; // b26: Partition C beeper
    static const uint32_t MICRON16_BEEP_D_MASK    = 0x08000000UL; // b27: Partition D beeper
    static const uint32_t MICRON16_BEEP_MASK      = 0x0F000000UL; // Any partition beeper (b24..b27)
    static const uint32_t MICRON16_BEEP_HIGH_MASK = 0x0C000000UL; // Partitions C/D beeper (b26..b27)
    static const uint32_t MICRON16_SUBFRAME_MASK  = 0x00C00000UL; // Subframe ID (00=A, 10=B, 01=C, 11=D)
    static const uint32_t MICRON16_MAINS_MASK     = 0x00200000UL; // b21: AC / Power plug (ON=AC OK, BLINK=Battery/Mains fail)
    static const uint32_t MICRON16_ALARM_MASK     = 0x00100000UL; // b20: Bell / Alarm active (rings bell & animates lock)
    static const uint32_t MICRON16_FAULT_MASK     = 0x00080000UL; // b19: System Fault '!' icon / Prog Data Mode
    static const uint32_t MICRON16_ARMED_MASK     = 0x00040000UL; // b18: Armed / Lock icon + Partition A/B/C/D per subframe
    static const uint32_t MICRON16_NIGHT_MASK     = 0x00010000UL; // b16: Moon icon (Night Armed)

    // Zones 1..16 (verified MSB-first in byte[3] and byte[4], aggregated across all 4 partition subframes)
    static const uint32_t MICRON16_ZONE_1_MASK    = 0x00008000UL;
    static const uint32_t MICRON16_ZONE_2_MASK    = 0x00004000UL;
    static const uint32_t MICRON16_ZONE_3_MASK    = 0x00002000UL;
    static const uint32_t MICRON16_ZONE_4_MASK    = 0x00001000UL;
    static const uint32_t MICRON16_ZONE_5_MASK    = 0x00000800UL;
    static const uint32_t MICRON16_ZONE_6_MASK    = 0x00000400UL;
    static const uint32_t MICRON16_ZONE_7_MASK    = 0x00000200UL;
    static const uint32_t MICRON16_ZONE_8_MASK    = 0x00000100UL;
    static const uint32_t MICRON16_ZONE_9_MASK    = 0x00000080UL;
    static const uint32_t MICRON16_ZONE_10_MASK   = 0x00000040UL;
    static const uint32_t MICRON16_ZONE_11_MASK   = 0x00000020UL;
    static const uint32_t MICRON16_ZONE_12_MASK   = 0x00000010UL;
    static const uint32_t MICRON16_ZONE_13_MASK   = 0x00000008UL;
    static const uint32_t MICRON16_ZONE_14_MASK   = 0x00000004UL;
    static const uint32_t MICRON16_ZONE_15_MASK   = 0x00000002UL;
    static const uint32_t MICRON16_ZONE_16_MASK   = 0x00000001UL;

    static const uint32_t MICRON_MAX_COMMAND_DELAY_MS        = 240; // 8-zone: 2 frames (~65 ms) + ~175 ms release gap
    static const uint32_t MICRON_MAX_COMMAND_DELAY_16ZONE_MS = 360; // 16-zone: 8 frames (~202 ms) + ~158 ms release gap
    static const uint8_t  MICRON_COMMAND_REPEAT_8ZONE        = 2;   // 2 consecutive frames (~65 ms)
    static const uint8_t  MICRON_COMMAND_REPEAT_16ZONE       = 8;   // 8 consecutive frames = 2 full 4-SF cycles (~202 ms)
    static const uint8_t  MICRON_KEYPAD_HISTORY_LEN          = 20;

    uint8_t key_to_command(const char key);
    std::vector<uint8_t> keys_to_commands(const std::string &keys);
    const char *command_to_key_str(uint8_t command, char *fallback_buf, size_t fallback_sz);

    struct MicronPacket {
      uint8_t command = 0;
      // status is 32-bit to support 16-zone version
      uint32_t status = 0;
    };

    class MicronDataProcessor {
    public:
      void start_frame(ISRInternalGPIOPin *pin_data_out);
      void release_write(ISRInternalGPIOPin *pin_data_out);
      // Physical falling edge (clock_active == true): reads keypad command bits during cycles 0..7
      // and keeps data_out released once panel status cycles begin (cycle >= 8 on 8-zone, >= 12 on 16-zone).
      bool on_falling_edge(bool data, uint8_t frame_size, ISRInternalGPIOPin *pin_data_out);
      // Physical rising edge (clock_active == false): writes 7-bit user command on cycles 0..6,
      // plus 4-bit DIP/partition mask on cycles 7..10 in 16-zone mode, releases data_out on cycle 7 (8-zone)
      // or cycle 11 (16-zone), and reads status bits on cycles >= 8.
      // Returns true when frame_size cycles have completed.
      bool on_rising_edge(bool data, uint8_t frame_size, ISRInternalGPIOPin *pin_data_out, bool allow_write);
      uint8_t IRAM_ATTR bit_count() const { return this->cycle_; }

      MicronPacket packet;
      volatile uint8_t command_out = 0;
      volatile uint8_t command_repeat = 0;
      volatile uint8_t partition_mask_out = MICRON16_DEFAULT_PARTITION_MASK;

    protected:
      uint8_t buffer_[MICRON_PACKET_LEN_16ZONE]{0}; // reserved for the 16-zone version
      uint8_t cycle_ = 0;
      uint8_t active_command_ = 0;
      uint8_t active_partition_mask_ = MICRON16_DEFAULT_PARTITION_MASK;
      bool writing_active_ = false;
    };

    struct MicronStore {
    public:
      volatile uint8_t command = 0;
      // Solid-ON status bits (8-zone: 16-bit; 16-zone: aggregated 4-partition wire-order 32-bit without 0xC0 SF bits)
      volatile uint32_t status = 0;
      // Bits currently blinking (8-zone: 2 frames ON/OFF; 16-zone: blinking across 4-partition cycles)
      volatile uint32_t blinking_status = 0;
      // 16-zone per-partition armed/blinking masks (bit 0=Part A, 1=Part B, 2=Part C, 3=Part D)
      volatile uint8_t part16_armed = 0;
      volatile uint8_t part16_blinking = 0;
      // 16-zone latest complete per-partition subframes (idx 0=A, 1=B, 2=C, 3=D, 0xC0 SF tag stripped)
      volatile uint32_t sf16_status[4]{0, 0, 0, 0};

      volatile uint32_t interrupts = 0;
      volatile uint32_t glitches = 0;
      volatile uint32_t bits_received = 0;
      volatile uint32_t packets_received = 0;
      volatile uint32_t packets_with_interference = 0;
      volatile uint32_t commands_sent = 0;
      volatile uint8_t raw_beep_mask = 0;
      volatile uint32_t beep_pulse_count = 0;
      volatile uint8_t alarm_board_type = MICRON_TYPE_UNKNOWN;
      volatile uint8_t frame_size = 0;
      // variables used to identify the board type
      volatile uint8_t id_candidate_bits = 0;
      volatile uint8_t id_match_count = 0;

      // Timing diagnostics (reset each update())
      volatile uint32_t min_low_us = UINT32_MAX;
      volatile uint32_t max_low_us = 0;
      volatile uint32_t min_high_us = UINT32_MAX;
      volatile uint32_t max_high_us = 0;
      volatile uint32_t min_gap_us = UINT32_MAX;
      volatile uint32_t max_gap_us = 0;

      volatile uint32_t last_packet_ms = 0;

      static const uint8_t COMMAND_RING_SIZE = 32;

      void setup(InternalGPIOPin *pin_clock, InternalGPIOPin *pin_data, InternalGPIOPin *pin_data_out);
      void write(uint8_t command, uint8_t repeat = 1);
      uint8_t drain_commands(uint8_t *out, uint8_t max_len);
      static void interrupt(MicronStore *arg);

      MicronDataProcessor processor_;
    protected:
      ISRInternalGPIOPin pin_clock_;
      ISRInternalGPIOPin pin_data_;
      ISRInternalGPIOPin pin_data_out_;

      uint32_t last_edge_us_ = 0;
      uint32_t packet_interference_edges_ = 0;

      // 3-frame majority filter + blink detector (6 frames on 8-zone; 10 full 4-SF cycles on 16-zone)
      static const uint8_t BLINK_WIN_8ZONE = 6;
      static const uint8_t BLINK_WIN_16ZONE = 10;
      uint32_t raw_status_hist_[3]{0, 0, 0};
      uint8_t raw_status_count_ = 0;
      uint32_t filt_status_hist_[BLINK_WIN_16ZONE]{};
      uint8_t filt_part16_hist_[BLINK_WIN_16ZONE]{};
      uint8_t filt_status_count_ = 0;
      uint8_t pending_command_ = 0;
      bool has_pending_command_ = false;
      volatile uint8_t command_ring_[COMMAND_RING_SIZE]{};
      volatile uint8_t command_ring_head_ = 0;
      volatile uint8_t command_ring_tail_ = 0;

      // 16-zone 4-partition subframe aggregation (0=Part A, 1=Part B, 2=Part C, 3=Part D)
      uint32_t sf16_zones_[4]{0, 0, 0, 0};
      uint32_t sf16_hdr_[4]{0, 0, 0, 0};
      uint8_t sf16_seen_mask_ = 0;

      bool initialized_ = false;
      bool synced_ = false;
      bool last_clock_active_ = false;

      void set_data_(const MicronPacket &packet);
    };

    class MicronWebHandler;

    class MicronComponent : public PollingComponent
    {
      friend class MicronWebHandler;
    public:
      void set_pin_clock(InternalGPIOPin *pin_clock) { pin_clock_ = pin_clock; }
      void set_pin_data(InternalGPIOPin *pin_data) { pin_data_ = pin_data; }
      void set_pin_data_out(InternalGPIOPin *pin_data_out) { pin_data_out_ = pin_data_out; }
      void set_pin_siren(InternalGPIOPin *pin_siren) { pin_siren_ = pin_siren; }
      void set_pin_siren_out(InternalGPIOPin *pin_siren_out) { pin_siren_out_ = pin_siren_out; }

      void set_connected_binary_sensor(binary_sensor::BinarySensor *connected_binary_sensor) { connected_binary_sensor_ = connected_binary_sensor; }

      void set_m_binary_sensor(binary_sensor::BinarySensor *m_binary_sensor) { m_binary_sensor_ = m_binary_sensor; }
      void set_battery_binary_sensor(binary_sensor::BinarySensor *battery_binary_sensor) { battery_binary_sensor_ = battery_binary_sensor; }
      void set_alarm_binary_sensor(binary_sensor::BinarySensor *alarm_binary_sensor) { alarm_binary_sensor_ = alarm_binary_sensor; }
      void set_fault_binary_sensor(binary_sensor::BinarySensor *fault_binary_sensor) { fault_binary_sensor_ = fault_binary_sensor; }
      void set_zonea_binary_sensor(binary_sensor::BinarySensor *zonea_binary_sensor) { zonea_binary_sensor_ = zonea_binary_sensor; }
      void set_zoneb_binary_sensor(binary_sensor::BinarySensor *zoneb_binary_sensor) { zoneb_binary_sensor_ = zoneb_binary_sensor; }
      void set_zonec_binary_sensor(binary_sensor::BinarySensor *zonec_binary_sensor) { zonec_binary_sensor_ = zonec_binary_sensor; }
      void set_zoned_binary_sensor(binary_sensor::BinarySensor *zoned_binary_sensor) { zoned_binary_sensor_ = zoned_binary_sensor; }

      void set_beep1_binary_sensor(binary_sensor::BinarySensor *beep1_binary_sensor) { beep1_binary_sensor_ = beep1_binary_sensor; }
      void set_beep3_binary_sensor(binary_sensor::BinarySensor *beep3_binary_sensor) { beep3_binary_sensor_ = beep3_binary_sensor; }
      void set_beepa_binary_sensor(binary_sensor::BinarySensor *beepa_binary_sensor) { beepa_binary_sensor_ = beepa_binary_sensor; }
      void set_beepb_binary_sensor(binary_sensor::BinarySensor *beepb_binary_sensor) { beepb_binary_sensor_ = beepb_binary_sensor; }
      void set_beepc_binary_sensor(binary_sensor::BinarySensor *beepc_binary_sensor) { beepc_binary_sensor_ = beepc_binary_sensor; }
      void set_beepd_binary_sensor(binary_sensor::BinarySensor *beepd_binary_sensor) { beepd_binary_sensor_ = beepd_binary_sensor; }

      void set_zone1_binary_sensor(binary_sensor::BinarySensor *zone1_binary_sensor) { zone1_binary_sensor_ = zone1_binary_sensor; }
      void set_zone2_binary_sensor(binary_sensor::BinarySensor *zone2_binary_sensor) { zone2_binary_sensor_ = zone2_binary_sensor; }
      void set_zone3_binary_sensor(binary_sensor::BinarySensor *zone3_binary_sensor) { zone3_binary_sensor_ = zone3_binary_sensor; }
      void set_zone4_binary_sensor(binary_sensor::BinarySensor *zone4_binary_sensor) { zone4_binary_sensor_ = zone4_binary_sensor; }
      void set_zone5_binary_sensor(binary_sensor::BinarySensor *zone5_binary_sensor) { zone5_binary_sensor_ = zone5_binary_sensor; }
      void set_zone6_binary_sensor(binary_sensor::BinarySensor *zone6_binary_sensor) { zone6_binary_sensor_ = zone6_binary_sensor; }
      void set_zone7_binary_sensor(binary_sensor::BinarySensor *zone7_binary_sensor) { zone7_binary_sensor_ = zone7_binary_sensor; }
      void set_zone8_binary_sensor(binary_sensor::BinarySensor *zone8_binary_sensor) { zone8_binary_sensor_ = zone8_binary_sensor; }

      void set_zone9_binary_sensor(binary_sensor::BinarySensor *zone9_binary_sensor) { zone9_binary_sensor_ = zone9_binary_sensor; }
      void set_zone10_binary_sensor(binary_sensor::BinarySensor *zone10_binary_sensor) { zone10_binary_sensor_ = zone10_binary_sensor; }
      void set_zone11_binary_sensor(binary_sensor::BinarySensor *zone11_binary_sensor) { zone11_binary_sensor_ = zone11_binary_sensor; }
      void set_zone12_binary_sensor(binary_sensor::BinarySensor *zone12_binary_sensor) { zone12_binary_sensor_ = zone12_binary_sensor; }
      void set_zone13_binary_sensor(binary_sensor::BinarySensor *zone13_binary_sensor) { zone13_binary_sensor_ = zone13_binary_sensor; }
      void set_zone14_binary_sensor(binary_sensor::BinarySensor *zone14_binary_sensor) { zone14_binary_sensor_ = zone14_binary_sensor; }
      void set_zone15_binary_sensor(binary_sensor::BinarySensor *zone15_binary_sensor) { zone15_binary_sensor_ = zone15_binary_sensor; }
      void set_zone16_binary_sensor(binary_sensor::BinarySensor *zone16_binary_sensor) { zone16_binary_sensor_ = zone16_binary_sensor; }

      void set_keypad_text_sensor(text_sensor::TextSensor *keypad_text_sensor) { keypad_text_sensor_ = keypad_text_sensor; }
      void set_keypadhex_text_sensor(text_sensor::TextSensor *keypadhex_text_sensor) { keypadhex_text_sensor_ = keypadhex_text_sensor; }
      void set_status_text_sensor(text_sensor::TextSensor *status_text_sensor) { status_text_sensor_ = status_text_sensor; }
      void set_siren_binary_sensor(binary_sensor::BinarySensor *siren_binary_sensor) { siren_binary_sensor_ = siren_binary_sensor; }

      void set_night_binary_sensor(binary_sensor::BinarySensor *night_binary_sensor) { night_binary_sensor_ = night_binary_sensor; }
      void set_test2_binary_sensor(binary_sensor::BinarySensor *test2_binary_sensor) { test2_binary_sensor_ = test2_binary_sensor; }

      void set_board_revision(uint8_t rev) { board_revision_ = rev; }
      uint8_t get_board_revision() const { return board_revision_; }

#ifdef USE_MICRON_I2C
      void set_i2c_bus(i2c::I2CBus *bus) { i2c_bus_ = bus; }
#endif
      void set_expander_address(uint8_t addr, bool allow_alt_38 = false) {
        expander_address_ = addr;
        expander_allow_alt_addr_ = allow_alt_38;
      }
      void set_expander_inverted(bool inverted) { expander_inverted_ = inverted; }
      void set_expander_connected_binary_sensor(binary_sensor::BinarySensor *sens) {
        expander_connected_binary_sensor_ = sens;
      }
      void set_output_binary_sensor(uint8_t index, binary_sensor::BinarySensor *sens) {
        if (index < MICRON_EXPANDER_INPUT_COUNT) {
          output_binary_sensors_[index] = sens;
          if (sens != nullptr) {
            expander_configured_mask_ = static_cast<uint8_t>(expander_configured_mask_ | (1U << index));
          }
        }
      }
      bool is_expander_present() const { return expander_present_; }
      uint8_t get_expander_address() const { return expander_address_; }
      uint8_t get_expander_configured_mask() const { return expander_configured_mask_; }
      uint8_t get_expander_state_mask() const { return expander_state_mask_; }

      void set_default_partition_mask(uint8_t mask);
      void set_preference_hash(uint32_t hash) { preference_hash_ = hash; }
      void set_partition_switch(uint8_t index, switch_::Switch *sw) {
        if (index < 4) partition_switches_[index] = sw;
      }
      void set_partition_mask(uint8_t mask);
      void set_partition_enabled(uint8_t index, bool enabled);
      void reset_partition_mask();
      uint8_t get_partition_mask() const { return partition_mask_; }
      uint8_t get_default_partition_mask() const { return default_partition_mask_; }
      uint8_t get_interim_state() const { return interim_state_; }
      bool is_partition_enabled(uint8_t index) const {
        return index < 4 && ((partition_mask_ >> index) & 1U) != 0;
      }

      uint8_t last_command();

      void write(uint8_t command);
      void write(std::vector<uint8_t> commands);
      void press(const std::string &keys);
      size_t format_web_state_json(char *buf, size_t buf_size, const char *device_name,
                                   bool ota_enabled, uint32_t free_heap);

      // ========== INTERNAL METHODS ==========
      // (In most use cases you won't need these)
      void setup() override;
      void dump_config() override;
      void loop() override;
      void update() override;
      float get_setup_priority() const override;
    protected:
      void apply_partition_mask_(uint8_t mask, bool save_to_flash);
      void setup_web_ui_();
      void probe_expander_();
      void poll_expander_(uint32_t now_ms);
      void publish_expander_outputs_(uint8_t new_state, bool force);

      MicronStore store_;
      MicronWebHandler *web_handler_{nullptr};
      uint8_t board_revision_ = MICRON_BOARD_REV1_PASSIVE;
#ifdef USE_MICRON_I2C
      i2c::I2CBus *i2c_bus_{nullptr};
#endif
      InternalGPIOPin *pin_clock_{nullptr};
      InternalGPIOPin *pin_data_{nullptr};
      InternalGPIOPin *pin_data_out_{nullptr};
      InternalGPIOPin *pin_siren_{nullptr};
      InternalGPIOPin *pin_siren_out_{nullptr};

      binary_sensor::BinarySensor *connected_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *expander_connected_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *output_binary_sensors_[MICRON_EXPANDER_INPUT_COUNT]{};

      binary_sensor::BinarySensor *m_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *battery_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *alarm_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *fault_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zonea_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zoneb_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zonec_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zoned_binary_sensor_{nullptr};

      binary_sensor::BinarySensor *beep1_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *beep3_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *beepa_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *beepb_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *beepc_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *beepd_binary_sensor_{nullptr};

      binary_sensor::BinarySensor *zone1_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zone2_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zone3_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zone4_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zone5_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zone6_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zone7_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zone8_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zone9_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zone10_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zone11_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zone12_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zone13_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zone14_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zone15_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *zone16_binary_sensor_{nullptr};

      text_sensor::TextSensor *keypad_text_sensor_{nullptr};
      text_sensor::TextSensor *keypadhex_text_sensor_{nullptr};
      text_sensor::TextSensor *status_text_sensor_{nullptr};
      binary_sensor::BinarySensor *siren_binary_sensor_{nullptr};

      binary_sensor::BinarySensor *night_binary_sensor_{nullptr};
      binary_sensor::BinarySensor *test2_binary_sensor_{nullptr};

      switch_::Switch *partition_switches_[4]{nullptr, nullptr, nullptr, nullptr};
      ESPPreferenceObject partition_pref_;
      uint32_t preference_hash_ = 0x4D494352UL;
      uint8_t default_partition_mask_ = MICRON16_DEFAULT_PARTITION_MASK;
      uint8_t partition_mask_ = MICRON16_DEFAULT_PARTITION_MASK;
      bool pref_initialized_ = false;

      Deduplicator<uint32_t> status_dedupe_;

      uint32_t last_command_ms_ = 0;
      uint8_t last_command_ = 0;
      uint8_t keypad_history_[MICRON_KEYPAD_HISTORY_LEN]{};
      uint8_t keypad_history_count_ = 0;
      bool board_identified_logged_ = false;
      bool has_published_state_ = false;
      uint32_t last_published_status_ = 0;
      uint32_t last_published_blinking_ = 0;
      uint8_t last_published_parts_ = 0;
      bool has_published_sf16_ = false;
      uint32_t last_published_sf16_[4]{0, 0, 0, 0};
      bool last_published_connected_ = false;
      uint32_t last_beep_pulse_count_ = 0;
      uint32_t last_beep_pulse_ms_ = 0;
      uint32_t last_beep_active_ms_ = 0;
      uint8_t rhythmic_beep_pulses_ = 0;
      bool rhythmic_beep_active_ = false;
      uint8_t prev_armed_mask_ = 0;
      uint32_t armed_since_ms_ = 0;
      uint8_t interim_state_ = MICRON_INTERIM_NONE;
      uint8_t expander_address_ = MICRON_PCF8574_DEFAULT_ADDR;
      bool expander_allow_alt_addr_ = false;
      bool expander_inverted_ = true;
      bool expander_present_ = false;
      uint8_t expander_configured_mask_ = 0;
      uint8_t expander_state_mask_ = 0;
      bool has_published_expander_ = false;
      uint32_t last_expander_poll_ms_ = 0;
      uint8_t expander_error_streak_ = 0;
      std::queue<uint8_t> command_queue_;
    };

    class MicronPartitionSwitch : public switch_::Switch {
    public:
      void set_parent(MicronComponent *parent) { this->parent_ = parent; }
      void set_partition_index(uint8_t index) { this->partition_index_ = index; }

    protected:
      void write_state(bool state) override;
      MicronComponent *parent_{nullptr};
      uint8_t partition_index_{0};
    };

  } // namespace micron
} // namespace esphome
