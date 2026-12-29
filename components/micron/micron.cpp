#include "micron.h"
#include "esphome/core/log.h"
#include <cinttypes>
#include <cstdio>

namespace esphome
{
  namespace micron
  {

    static const char *const TAG = "micron";

    uint8_t key_to_command(const char key) {
      // ESP_LOGD("key_to_command", "Key: %x", key);
      switch (key) {
        case '1': return MICRON_KEYPAD_1;
        case '2': return MICRON_KEYPAD_2;
        case '3': return MICRON_KEYPAD_3;
        case '4': return MICRON_KEYPAD_4;
        case '5': return MICRON_KEYPAD_5;
        case '6': return MICRON_KEYPAD_6;
        case '7': return MICRON_KEYPAD_7;
        case '8': return MICRON_KEYPAD_8;
        case '9': return MICRON_KEYPAD_9;
        case '0': return MICRON_KEYPAD_0;
        case '*': return MICRON_KEYPAD_STAR;
        case '#': return MICRON_KEYPAD_HASH;
      }
      return 0;
    }

    std::vector<uint8_t> keys_to_commands(const std::string &keys) {
      //ESP_LOGD("keys_to_commands", "Keys: %s", keys.c_str());

      std::vector<uint8_t> commands;
      for(char c : keys) {
        //ESP_LOGD("keys_to_command", "Key: %c", c);
        commands.push_back(key_to_command(c));
      }
      return commands;
    }

    const char *command_to_key_str(uint8_t command, char *fallback_buf, size_t fallback_sz) {
      switch (command) {
        case MICRON_KEYPAD_1:    return "1";
        case MICRON_KEYPAD_2:    return "2";
        case MICRON_KEYPAD_3:    return "3";
        case MICRON_KEYPAD_4:    return "4";
        case MICRON_KEYPAD_5:    return "5";
        case MICRON_KEYPAD_6:    return "6";
        case MICRON_KEYPAD_7:    return "7";
        case MICRON_KEYPAD_8:    return "8";
        case MICRON_KEYPAD_9:    return "9";
        case MICRON_KEYPAD_STAR: return "*";
        case MICRON_KEYPAD_0:    return "0";
        case MICRON_KEYPAD_HASH: return "#";
        case MICRON_KEYPAD_F1:   return "F1";
        case MICRON_KEYPAD_F2:   return "F2";
        case MICRON_KEYPAD_F3:   return "F3";
        case 0x58:               return "1+3";
        case 0x51:               return "*+#";
        case 0x54:               return "4+6";
        case 0x49:               return "*+1";
        case 0x69:               return "*+2";
        case 0x59:               return "*+3";
        case 0x45:               return "*+4";
        case 0x65:               return "*+5";
        default:
          snprintf(fallback_buf, fallback_sz, "0x%02x", command);
          return fallback_buf;
      }
    }

    void IRAM_ATTR MicronDataProcessor::start_frame(ISRInternalGPIOPin *pin_data_out) {
      if (this->writing_active_) {
        pin_data_out->digital_write(false);
        this->writing_active_ = false;
      }

      this->cycle_ = 0;
      for (uint8_t i = 0; i < MICRON_PACKET_LEN_16ZONE; i++) {
        this->buffer_[i] = 0;
      }

      if (this->command_repeat > 0) {
        this->active_command_ = this->command_out;
        this->active_partition_mask_ = this->partition_mask_out & 0x0FU;
        this->writing_active_ = true;
      }
      pin_data_out->digital_write(false);
    }

    void IRAM_ATTR MicronDataProcessor::release_write(ISRInternalGPIOPin *pin_data_out) {
      pin_data_out->digital_write(false);
      if (this->writing_active_) {
        this->writing_active_ = false;
        if (this->command_repeat > 0) {
          this->command_repeat--;
        }
      }
    }

    bool IRAM_ATTR MicronDataProcessor::on_falling_edge(bool data, uint8_t frame_size,
                                                        ISRInternalGPIOPin *pin_data_out) {
      // Cycles 0..7 (Keypad -> Panel):
      // Keypad asserts each of the 7 command bits (0x40..0x01) on physical RISING edges 0..6,
      // so DATA is stable across the HIGH phase and sampled on physical FALLING edges 1..7
      // (falling edge 0 is the start bit, always 0).
      if (this->cycle_ < MICRON_COMMAND_FRAME_SIZE) {
        this->buffer_[MICRON_BYTE_COMMAND] =
          static_cast<uint8_t>((this->buffer_[MICRON_BYTE_COMMAND] << 1) | (data ? 1 : 0));
        return true;
      }
      // On 16-zone (40-bit), cycles 8..11 carry the keypad's 4-bit DIP/partition mask [D, C, B, A]
      // asserted on rising edges 7..10; do not release data_out until panel cycles begin at cycle 12.
      uint8_t cmd_cycles = (frame_size == MICRON_FRAME_SIZE_16ZONE)
                               ? MICRON_COMMAND_FRAME_SIZE_16ZONE
                               : MICRON_COMMAND_FRAME_SIZE;
      if (this->cycle_ >= cmd_cycles) {
        pin_data_out->digital_write(false);
      }
      return false;
    }

    bool IRAM_ATTR MicronDataProcessor::on_rising_edge(bool data, uint8_t frame_size,
                                                       ISRInternalGPIOPin *pin_data_out,
                                                       bool allow_write) {
      // Sample status/bus bits on rising edges >= 8 BEFORE updating data_out for the next cycle.
      if (this->cycle_ >= MICRON_COMMAND_FRAME_SIZE && this->cycle_ < MICRON_FRAME_SIZE_16ZONE) {
        uint8_t idx = this->cycle_ / 8;
        this->buffer_[idx] = static_cast<uint8_t>((this->buffer_[idx] << 1) | (data ? 1 : 0));
      }

      uint8_t cmd_cycles = (frame_size == MICRON_FRAME_SIZE_16ZONE)
                               ? MICRON_COMMAND_FRAME_SIZE_16ZONE
                               : MICRON_COMMAND_FRAME_SIZE;

      if (this->cycle_ < (MICRON_COMMAND_FRAME_SIZE - 1)) {
        // Rising edges 0..6: drive the 7 keypad bits (0x40 down to 0x01) so the panel
        // samples them cleanly on the following physical falling edges 1..7.
        if (allow_write && this->writing_active_) {
          uint8_t bit_mask = static_cast<uint8_t>(1U << ((MICRON_COMMAND_FRAME_SIZE - 2) - this->cycle_));
          bool out_bit = (this->active_command_ & bit_mask) != 0;
          pin_data_out->digital_write(out_bit);
        } else {
          pin_data_out->digital_write(false);
        }
      } else if (this->cycle_ < (cmd_cycles - 1)) {
        // 16-zone only — rising edges 7..10: drive the 4-bit keypad DIP/partition mask
        // (bit 3 = DIP4/Part D down to bit 0 = DIP1/Part A) for falling edges 8..11.
        if (allow_write && this->writing_active_) {
          uint8_t bit_mask = static_cast<uint8_t>(1U << ((cmd_cycles - 2) - this->cycle_));
          bool out_bit = (this->active_partition_mask_ & bit_mask) != 0;
          pin_data_out->digital_write(out_bit);
        } else {
          pin_data_out->digital_write(false);
        }
      } else if (this->cycle_ == (cmd_cycles - 1)) {
        // Rising edge 7 (8-zone) or rising edge 11 (16-zone): release data_out before the panel
        // drives status/beeper bits on the next falling edge.
        pin_data_out->digital_write(false);
        if (this->writing_active_) {
          this->writing_active_ = false;
          if (this->command_repeat > 0) {
            this->command_repeat--;
          }
        }
      }

      if (this->cycle_ < 255) {
        this->cycle_++;
      }

      if (frame_size > 0 && this->cycle_ == frame_size) {
        this->packet.command = this->buffer_[MICRON_BYTE_COMMAND];
        if (frame_size == MICRON_FRAME_SIZE_8ZONE) {
          this->packet.status =
            (static_cast<uint32_t>(this->buffer_[MICRON_BYTE_DATA_1]) << 8) |
            static_cast<uint32_t>(this->buffer_[MICRON_BYTE_DATA_2]);
        } else {
          // 16-zone Z16040C wire order: byte[1] (DIP mask + beeps) | byte[2] (SF+icons) | byte[3..4] (Z1..Z16 MSB-first)
          this->packet.status =
            (static_cast<uint32_t>(this->buffer_[MICRON_BYTE_DATA_1]) << 24) |
            (static_cast<uint32_t>(this->buffer_[MICRON_BYTE_DATA_2]) << 16) |
            (static_cast<uint32_t>(this->buffer_[MICRON_BYTE_DATA_3]) << 8) |
            static_cast<uint32_t>(this->buffer_[MICRON_BYTE_DATA_4]);
        }
        return true;
      }

      return false;
    }

    void MicronStore::setup(InternalGPIOPin *pin_clock, InternalGPIOPin *pin_data, InternalGPIOPin *pin_data_out) {
      pin_clock->setup();
      pin_data->setup();
      pin_data_out->setup();
      pin_data_out->digital_write(false);

      this->pin_clock_ = pin_clock->to_isr();
      this->pin_data_ = pin_data->to_isr();
      this->pin_data_out_ = pin_data_out->to_isr();

      // Single interrupt pin handling both clock edges:
      // Physical clock idles HIGH; each cycle starts with a falling edge and ends with a rising edge.
      // With clock_pin configured as inverted: true, pin_clock_.digital_read() is:
      //   true  after physical falling edge -> READ keypad command bits (cycles 0..7)
      //   false after physical rising edge  -> WRITE 7-bit user command (cycles 0..6),
      //                                        release on cycle 7, READ panel status (cycles >= 8)
      pin_clock->attach_interrupt(MicronStore::interrupt, this, gpio::INTERRUPT_ANY_EDGE);
    }

    void MicronStore::write(uint8_t command, uint8_t repeat) {
      InterruptLock lock;
      this->processor_.command_out = command;
      this->processor_.command_repeat = repeat;
      this->commands_sent++;
    }

    uint8_t MicronStore::drain_commands(uint8_t *out, uint8_t max_len) {
      uint8_t count = 0;
      while (count < max_len && this->command_ring_tail_ != this->command_ring_head_) {
        out[count++] = this->command_ring_[this->command_ring_tail_];
        this->command_ring_tail_ =
            static_cast<uint8_t>((this->command_ring_tail_ + 1U) % COMMAND_RING_SIZE);
      }
      return count;
    }

    void IRAM_ATTR MicronStore::interrupt(MicronStore *arg) {
      uint32_t now_us = micros();
      bool clock_active = arg->pin_clock_.digital_read();

      arg->interrupts++;

      if (!arg->initialized_) {
        arg->last_edge_us_ = now_us;
        arg->last_clock_active_ = clock_active;
        arg->initialized_ = true;
        arg->synced_ = false;
        return;
      }

      uint32_t dt_us = now_us - arg->last_edge_us_;
      if (dt_us < MICRON_MIN_US) {
        // Too short delay between interrupts (ringing/glitch, e.g. from driving data_out or slow edge bounce)
        arg->glitches++;
        return;
      }

      bool new_frame = dt_us > MICRON_FRAME_GAP_US;

      if (!new_frame && clock_active == arg->last_clock_active_) {
        // Same level seen twice within one frame (missed narrow edge or glitch)
        arg->glitches++;
        arg->packet_interference_edges_++;
        return;
      }

      arg->last_edge_us_ = now_us;
      arg->last_clock_active_ = clock_active;

      if (new_frame) {
        if (dt_us < arg->min_gap_us) arg->min_gap_us = dt_us;
        if (dt_us > arg->max_gap_us) arg->max_gap_us = dt_us;

        // Auto-detect 8-zone (24 bits) vs 16-zone (40 bits) from the just-completed frame
        if (arg->synced_ && arg->alarm_board_type == MICRON_TYPE_UNKNOWN && arg->packet_interference_edges_ == 0) {
          uint8_t prev_bits = arg->processor_.bit_count();
          if (prev_bits == MICRON_FRAME_SIZE_8ZONE || prev_bits == MICRON_FRAME_SIZE_16ZONE) {
            if (prev_bits == arg->id_candidate_bits) {
              arg->id_match_count++;
            } else {
              arg->id_candidate_bits = prev_bits;
              arg->id_match_count = 1;
            }
            if (arg->id_match_count >= MICRON_ID_REQUIRED_FRAMES) {
              arg->frame_size = prev_bits;
              arg->alarm_board_type = (prev_bits == MICRON_FRAME_SIZE_8ZONE) ? MICRON_TYPE_8ZONE : MICRON_TYPE_16ZONE;
            }
          } else {
            arg->id_candidate_bits = 0;
            arg->id_match_count = 0;
          }
        }

        arg->packet_interference_edges_ = 0;

        if (clock_active) {
          // Expected start of frame: physical falling edge (logical HIGH after inverted: true)
          arg->synced_ = true;
          arg->processor_.start_frame(&arg->pin_data_out_);
        } else {
          // Frame did not start with physical falling edge (missed first edge or wrong clock inversion)
          arg->synced_ = false;
          arg->processor_.release_write(&arg->pin_data_out_);
          return;
        }
      } else if (arg->synced_) {
        if (clock_active) {
          // Just ended a physical HIGH half-cycle
          if (dt_us < arg->min_high_us) arg->min_high_us = dt_us;
          if (dt_us > arg->max_high_us) arg->max_high_us = dt_us;
        } else {
          // Just ended a physical LOW half-cycle
          if (dt_us < arg->min_low_us) arg->min_low_us = dt_us;
          if (dt_us > arg->max_low_us) arg->max_low_us = dt_us;
        }
      }

      if (!arg->synced_) {
        return;
      }

      if (clock_active) {
        // Physical falling edge (logical HIGH with inverted: true):
        // Sample keypad command bits during cycles 0..7 (stable across preceding HIGH phase)
        bool data_bit = arg->pin_data_.digital_read();
        if (arg->processor_.on_falling_edge(data_bit, arg->frame_size, &arg->pin_data_out_)) {
          arg->bits_received++;
        }
      } else {
        // Physical rising edge (logical LOW with inverted: true):
        // Write 7-bit user command on cycles 0..6, release on cycle 7, read panel status on cycles >= 8
        bool data_bit = arg->pin_data_.digital_read();
        uint8_t cur_cycle = arg->processor_.bit_count();
        if (cur_cycle >= MICRON_COMMAND_FRAME_SIZE) {
          arg->bits_received++;
        }
        bool allow_write = (arg->alarm_board_type != MICRON_TYPE_UNKNOWN);
        if (arg->processor_.on_rising_edge(data_bit, arg->frame_size, &arg->pin_data_out_, allow_write)) {
          arg->last_packet_ms = millis();
          arg->packets_received++;
          if (arg->packet_interference_edges_ > 0) {
            arg->packets_with_interference++;
          } else {
            arg->set_data_(arg->processor_.packet);
          }
          arg->processor_.release_write(&arg->pin_data_out_);
        }
      }
    }

    void IRAM_ATTR MicronStore::set_data_(const MicronPacket &packet) {
      // Confirm non-zero keypresses across 2 consecutive matching frames to reject single-frame noise.
      // Clear active command on a single clean 0x00 frame and push every confirmed press into the
      // ISR ring buffer so fast repeated digits (e.g. 6 8 2 2 6 8 #) and brief loop() stalls never drop keys.
      if (packet.command == 0x00) {
        this->command = 0x00;
        this->pending_command_ = 0x00;
        this->has_pending_command_ = false;
      } else if (this->has_pending_command_ && packet.command == this->pending_command_) {
        if (packet.command != this->command) {
          this->command = packet.command;
          uint8_t next_head = static_cast<uint8_t>((this->command_ring_head_ + 1U) % COMMAND_RING_SIZE);
          if (next_head != this->command_ring_tail_) {
            this->command_ring_[this->command_ring_head_] = packet.command;
            this->command_ring_head_ = next_head;
          }
        }
      } else {
        this->pending_command_ = packet.command;
        this->has_pending_command_ = true;
      }

      uint32_t filtered = 0;
      uint8_t filtered_parts = 0;

      if (this->alarm_board_type == MICRON_TYPE_8ZONE) {
        // 3-frame bitwise majority filter: removes single-frame glitches while preserving
        // 2-frame ON / 2-frame OFF blinking patterns identically.
        this->raw_status_hist_[0] = this->raw_status_hist_[1];
        this->raw_status_hist_[1] = this->raw_status_hist_[2];
        this->raw_status_hist_[2] = packet.status;
        if (this->raw_status_count_ < 3) {
          this->raw_status_count_++;
          if (this->raw_status_count_ < 3) {
            return;
          }
        }
        uint32_t a = this->raw_status_hist_[0];
        uint32_t b = this->raw_status_hist_[1];
        uint32_t c = this->raw_status_hist_[2];
        filtered = (a & b) | (b & c) | (a & c);
      } else if (this->alarm_board_type == MICRON_TYPE_16ZONE) {
        // 16-zone Z16040C cycles 4 partition subframes in byte[2] bits 7..6:
        //   00 (0x00) -> Partition A (idx 0)
        //   10 (0x80) -> Partition B (idx 1)
        //   01 (0x40) -> Partition C (idx 2)
        //   11 (0xC0) -> Partition D (idx 3)
        uint8_t sf_bits = static_cast<uint8_t>((packet.status >> 22) & 0x03U);
        uint8_t part_idx = static_cast<uint8_t>(((sf_bits & 0x02U) ? 1U : 0U) | ((sf_bits & 0x01U) ? 2U : 0U));

        this->sf16_zones_[part_idx] = packet.status & 0x0000FFFFUL;
        this->sf16_hdr_[part_idx] = packet.status & 0xFF3F0000UL; // strip 0x00C00000 subframe counter
        this->sf16_seen_mask_ |= static_cast<uint8_t>(1U << part_idx);

        if (this->sf16_seen_mask_ != 0x0FU) {
          return; // Wait until all 4 partition subframes (A, B, C, D) have been collected (~100 ms)
        }
        this->sf16_seen_mask_ = 0;

        uint32_t all_zones = 0;
        uint32_t all_hdr = 0;
        for (uint8_t i = 0; i < 4; i++) {
          this->sf16_status[i] = this->sf16_hdr_[i] | this->sf16_zones_[i];
          all_zones |= this->sf16_zones_[i];
          all_hdr |= this->sf16_hdr_[i];
          if ((this->sf16_hdr_[i] & MICRON16_ARMED_MASK) != 0) {
            filtered_parts |= static_cast<uint8_t>(1U << i);
          }
        }
        filtered = all_hdr | all_zones;
      } else {
        this->status = packet.status;
        this->blinking_status = 0;
        this->part16_armed = 0;
        this->part16_blinking = 0;
        this->raw_beep_mask = 0;
        return;
      }

      // Track instantaneous panel beeper state (zero blink-window lag) and rising-edge pulse count
      uint8_t cur_beep = 0;
      if (this->alarm_board_type == MICRON_TYPE_8ZONE) {
        if ((filtered & MICRON_BEEP_A_MASK) != 0) cur_beep |= 0x01U;
        if ((filtered & MICRON_BEEP_B_MASK) != 0) cur_beep |= 0x02U;
      } else if (this->alarm_board_type == MICRON_TYPE_16ZONE) {
        cur_beep = static_cast<uint8_t>((filtered >> 24) & 0x0FU);
      }
      if (cur_beep != 0 && this->raw_beep_mask == 0) {
        this->beep_pulse_count = this->beep_pulse_count + 1U;
      }
      this->raw_beep_mask = cur_beep;

      // Shift sliding history (6 frames on 8-zone; 10 full 4-partition cycles on 16-zone
      // to cleanly lock onto 4-ON / 4-OFF ~400 ms half-period blinking)
      const uint8_t win = (this->alarm_board_type == MICRON_TYPE_16ZONE) ? BLINK_WIN_16ZONE : BLINK_WIN_8ZONE;
      for (uint8_t i = 0; i < win - 1; i++) {
        this->filt_status_hist_[i] = this->filt_status_hist_[i + 1];
        this->filt_part16_hist_[i] = this->filt_part16_hist_[i + 1];
      }
      this->filt_status_hist_[win - 1] = filtered;
      this->filt_part16_hist_[win - 1] = filtered_parts;
      if (this->filt_status_count_ < win) {
        this->filt_status_count_++;
        this->status = filtered;
        this->blinking_status = 0;
        this->part16_armed = filtered_parts;
        this->part16_blinking = 0;
        return;
      }

      uint32_t any_rise = 0;
      uint32_t any_fall = 0;
      uint8_t p_rise = 0;
      uint8_t p_fall = 0;
      for (uint8_t i = 0; i < win - 1; i++) {
        uint32_t a = this->filt_status_hist_[i];
        uint32_t b = this->filt_status_hist_[i + 1];
        any_rise |= (~a & b);
        any_fall |= (a & ~b);

        uint8_t pa = this->filt_part16_hist_[i];
        uint8_t pb = this->filt_part16_hist_[i + 1];
        p_rise = static_cast<uint8_t>(p_rise | (~pa & pb));
        p_fall = static_cast<uint8_t>(p_fall | (pa & ~pb));
      }

      uint32_t blinking = any_rise & any_fall;
      uint32_t solid_on = this->filt_status_hist_[win - 1] & ~blinking;

      uint8_t p_blinking = static_cast<uint8_t>(p_rise & p_fall);
      uint8_t p_solid = static_cast<uint8_t>(this->filt_part16_hist_[win - 1] & ~p_blinking);

      this->status = solid_on;
      this->blinking_status = blinking;
      this->part16_armed = p_solid;
      this->part16_blinking = p_blinking;
    }

    void MicronPartitionSwitch::write_state(bool state) {
      if (this->parent_ != nullptr) {
        this->parent_->set_partition_enabled(this->partition_index_, state);
      } else {
        this->publish_state(state);
      }
    }

    uint8_t MicronComponent::last_command() {
      return this->last_command_;
    }

    void MicronComponent::set_default_partition_mask(uint8_t mask) {
      this->default_partition_mask_ = mask & 0x0FU;
      this->partition_mask_ = this->default_partition_mask_;
      this->store_.processor_.partition_mask_out = this->default_partition_mask_;
    }

    void MicronComponent::apply_partition_mask_(uint8_t mask, bool save_to_flash) {
      mask &= 0x0FU;
      {
        InterruptLock lock;
        this->store_.processor_.partition_mask_out = mask;
      }
      this->partition_mask_ = mask;
      if (save_to_flash && this->pref_initialized_) {
        this->partition_pref_.save(&mask);
        global_preferences->sync();
      }
      for (uint8_t i = 0; i < 4; i++) {
        if (this->partition_switches_[i] != nullptr) {
          this->partition_switches_[i]->publish_state(((mask >> i) & 1U) != 0);
        }
      }
    }

    void MicronComponent::set_partition_mask(uint8_t mask) {
      mask &= 0x0FU;
      this->apply_partition_mask_(mask, true);
      ESP_LOGI(TAG, "Keypad partition mask saved: 0x%X (A:%u B:%u C:%u D:%u)",
               mask, (mask >> 0) & 1U, (mask >> 1) & 1U, (mask >> 2) & 1U, (mask >> 3) & 1U);
    }

    void MicronComponent::set_partition_enabled(uint8_t index, bool enabled) {
      if (index >= 4) {
        return;
      }
      uint8_t mask = this->partition_mask_;
      if (enabled) {
        mask = static_cast<uint8_t>(mask | (1U << index));
      } else {
        mask = static_cast<uint8_t>(mask & ~(1U << index));
      }
      this->set_partition_mask(mask);
    }

    void MicronComponent::reset_partition_mask() {
      this->apply_partition_mask_(this->default_partition_mask_, true);
      ESP_LOGI(TAG, "Keypad partition mask reset to YAML default: 0x%X (A:%u B:%u C:%u D:%u)",
               this->default_partition_mask_,
               (this->default_partition_mask_ >> 0) & 1U,
               (this->default_partition_mask_ >> 1) & 1U,
               (this->default_partition_mask_ >> 2) & 1U,
               (this->default_partition_mask_ >> 3) & 1U);
    }

    void MicronComponent::write(uint8_t command) {
      // ESP_LOGD(TAG, "Enqueue command: 0x%02x", command);
      this->command_queue_.push(command);
    }

    void MicronComponent::write(std::vector<uint8_t> commands) {
      for (const auto command : commands)
      {
          this->write(command);
      }
    }

    void MicronComponent::press(const std::string &keys) {
      ESP_LOGD(TAG, "Press keys: %s", keys.c_str());
      this->write(keys_to_commands(keys));
    }

    static size_t append_json_escaped_(char *dst, size_t dst_size, size_t pos, const char *src) {
      if (src == nullptr || dst_size == 0) return pos;
      for (; *src != '\0' && pos + 2 < dst_size; ++src) {
        const char c = *src;
        if (c == '"' || c == '\\') {
          if (pos + 3 >= dst_size) break;
          dst[pos++] = '\\';
          dst[pos++] = c;
        } else if (static_cast<unsigned char>(c) >= 0x20U) {
          dst[pos++] = c;
        }
      }
      dst[pos < dst_size ? pos : dst_size - 1] = '\0';
      return pos;
    }

    size_t MicronComponent::format_web_state_json(char *buf, size_t buf_size, const char *device_name,
                                                  bool ota_enabled, uint32_t free_heap) {
      if (buf == nullptr || buf_size == 0) return 0;

      uint8_t board_type;
      uint32_t raw_status;
      uint32_t raw_blinking;
      uint8_t part_armed;
      uint8_t part_blinking;
      uint32_t sf16[4];
      uint32_t last_packet_ms;
      uint32_t packets;
      uint32_t glitches;
      uint32_t commands_sent;
      uint8_t raw_beep_mask;
      uint32_t beep_pulse_count;
      {
        InterruptLock lock;
        board_type = this->store_.alarm_board_type;
        raw_status = this->store_.status;
        raw_blinking = this->store_.blinking_status;
        part_armed = this->store_.part16_armed;
        part_blinking = this->store_.part16_blinking;
        for (uint8_t i = 0; i < 4; i++) {
          sf16[i] = this->store_.sf16_status[i];
        }
        last_packet_ms = this->store_.last_packet_ms;
        packets = this->store_.packets_received;
        glitches = this->store_.glitches;
        commands_sent = this->store_.commands_sent;
        raw_beep_mask = this->store_.raw_beep_mask;
        beep_pulse_count = this->store_.beep_pulse_count;
      }

      const uint32_t now_ms = millis();
      const bool connected = (board_type != MICRON_TYPE_UNKNOWN) &&
                             ((now_ms - last_packet_ms) < MICRON_CLOCK_TIMEOUT_MS);
      const int siren_val = (this->pin_siren_ != nullptr)
                                ? (this->pin_siren_->digital_read() ? 1 : 0)
                                : -1;

      char kp_buf[96];
      char kh_buf[112];
      size_t kp_pos = 0;
      size_t kh_pos = 0;
      kp_buf[0] = '\0';
      kh_buf[0] = '\0';
      char tmp[8];
      for (uint8_t i = 0; i < this->keypad_history_count_; i++) {
        const uint8_t cmd = this->keypad_history_[i];
        const char *kstr = command_to_key_str(cmd, tmp, sizeof(tmp));
        if (kp_pos < sizeof(kp_buf) - 1) {
          int w = snprintf(kp_buf + kp_pos, sizeof(kp_buf) - kp_pos, "%s%s", i > 0 ? " " : "", kstr);
          if (w > 0) kp_pos += static_cast<size_t>(w) < sizeof(kp_buf) - kp_pos ? static_cast<size_t>(w) : sizeof(kp_buf) - 1 - kp_pos;
        }
        if (kh_pos < sizeof(kh_buf) - 1) {
          int w = snprintf(kh_buf + kh_pos, sizeof(kh_buf) - kh_pos, "%s0x%02x", i > 0 ? " " : "", cmd);
          if (w > 0) kh_pos += static_cast<size_t>(w) < sizeof(kh_buf) - kh_pos ? static_cast<size_t>(w) : sizeof(kh_buf) - 1 - kh_pos;
        }
      }

      int n = snprintf(
          buf, buf_size,
          "{\"v\":\"%s\",\"br\":%u,\"ok\":%u,\"bt\":%u,\"st\":%" PRIu32 ",\"bl\":%" PRIu32
          ",\"pa\":%u,\"pb\":%u,\"sf\":[%" PRIu32 ",%" PRIu32 ",%" PRIu32 ",%" PRIu32
          "],\"bp\":%u,\"bc\":%" PRIu32 ",\"am\":%u"
          ",\"pm\":%u,\"dpm\":%u,\"sr\":%d,\"ex\":%u,\"ea\":%u,\"om\":%u,\"ov\":%u"
          ",\"pk\":%" PRIu32 ",\"gl\":%" PRIu32
          ",\"cs\":%" PRIu32 ",\"up\":%" PRIu32 ",\"hp\":%" PRIu32 ",\"ota\":%u,\"nm\":\"",
          MICRON_COMPONENT_VERSION,
          static_cast<unsigned>(this->board_revision_),
          connected ? 1U : 0U,
          static_cast<unsigned>(board_type),
          connected ? raw_status : 0U,
          connected ? raw_blinking : 0U,
          connected ? static_cast<unsigned>(part_armed & 0x0FU) : 0U,
          connected ? static_cast<unsigned>(part_blinking & 0x0FU) : 0U,
          connected ? sf16[0] : 0U,
          connected ? sf16[1] : 0U,
          connected ? sf16[2] : 0U,
          connected ? sf16[3] : 0U,
          connected ? static_cast<unsigned>(raw_beep_mask & 0x0FU) : 0U,
          beep_pulse_count,
          connected ? static_cast<unsigned>(this->interim_state_) : 0U,
          static_cast<unsigned>(this->partition_mask_ & 0x0FU),
          static_cast<unsigned>(this->default_partition_mask_ & 0x0FU),
          siren_val,
          this->expander_present_ ? 1U : 0U,
          this->expander_present_ ? static_cast<unsigned>(this->expander_address_) : 0U,
          static_cast<unsigned>(this->expander_configured_mask_),
          this->expander_present_ ? static_cast<unsigned>(this->expander_state_mask_) : 0U,
          packets,
          glitches,
          commands_sent,
          static_cast<uint32_t>(now_ms / 1000U),
          free_heap,
          ota_enabled ? 1U : 0U);
      size_t pos = (n > 0 && static_cast<size_t>(n) < buf_size) ? static_cast<size_t>(n) : (buf_size - 1);
      pos = append_json_escaped_(buf, buf_size, pos, device_name ? device_name : "");
      if (pos + 8 < buf_size) {
        int m = snprintf(buf + pos, buf_size - pos, "\",\"kp\":\"");
        if (m > 0) pos += static_cast<size_t>(m) < buf_size - pos ? static_cast<size_t>(m) : buf_size - 1 - pos;
      }
      pos = append_json_escaped_(buf, buf_size, pos, kp_buf);
      if (pos + 8 < buf_size) {
        int m = snprintf(buf + pos, buf_size - pos, "\",\"kh\":\"");
        if (m > 0) pos += static_cast<size_t>(m) < buf_size - pos ? static_cast<size_t>(m) : buf_size - 1 - pos;
      }
      pos = append_json_escaped_(buf, buf_size, pos, kh_buf);
      if (pos + 2 < buf_size) {
        buf[pos++] = '"';
        buf[pos++] = '}';
        buf[pos] = '\0';
      } else {
        buf[buf_size - 1] = '\0';
      }
      return pos;
    }

#if !defined(USE_WEBSERVER) || defined(MICRON_DISABLE_WEB_UI)
    void MicronComponent::setup_web_ui_() {}
#endif

    void MicronComponent::publish_expander_outputs_(uint8_t new_state, bool force) {
      const uint8_t diff = force ? 0xFFU : static_cast<uint8_t>(new_state ^ this->expander_state_mask_);
      this->expander_state_mask_ = new_state;
      this->has_published_expander_ = true;
      for (uint8_t i = 0; i < MICRON_EXPANDER_INPUT_COUNT; i++) {
        if (this->output_binary_sensors_[i] != nullptr && ((diff >> i) & 1U) != 0) {
          this->output_binary_sensors_[i]->publish_state(((new_state >> i) & 1U) != 0);
        }
      }
    }

    void MicronComponent::probe_expander_() {
      this->expander_present_ = false;
      this->expander_error_streak_ = 0;
      this->expander_state_mask_ = 0;
      this->has_published_expander_ = false;

#ifdef USE_MICRON_I2C
      if (this->i2c_bus_ != nullptr) {
        const uint8_t init_input_mask = 0xFFU; // PCF8574 quasi-bidirectional: write 1s to enable inputs P0..P7
        uint8_t tried_addr = this->expander_address_;
        i2c::ErrorCode err = this->i2c_bus_->write(tried_addr, &init_input_mask, 1, true);
        if (err != i2c::ERROR_OK && this->expander_allow_alt_addr_ &&
            tried_addr != MICRON_PCF8574A_ALT_ADDR) {
          i2c::ErrorCode alt_err = this->i2c_bus_->write(MICRON_PCF8574A_ALT_ADDR, &init_input_mask, 1, true);
          if (alt_err == i2c::ERROR_OK) {
            this->expander_address_ = MICRON_PCF8574A_ALT_ADDR;
            err = i2c::ERROR_OK;
          }
        }

        if (err == i2c::ERROR_OK) {
          this->expander_present_ = true;
          this->last_expander_poll_ms_ = millis();
          uint8_t raw = 0xFFU;
          if (this->i2c_bus_->read(this->expander_address_, &raw, 1) == i2c::ERROR_OK) {
            const uint8_t state = this->expander_inverted_ ? static_cast<uint8_t>(~raw) : raw;
            this->publish_expander_outputs_(state, true);
          }
          ESP_LOGI(TAG, "PCF8574 I2C expander detected at 0x%02X (8 inputs enabled, %s)",
                   this->expander_address_,
                   this->expander_inverted_ ? "active-LOW" : "active-HIGH");
        } else {
          ESP_LOGI(TAG, "PCF8574 I2C expander not detected (tried 0x%02X%s) — continuing without expander",
                   tried_addr,
                   (this->expander_allow_alt_addr_ && tried_addr != MICRON_PCF8574A_ALT_ADDR) ? "/0x38" : "");
        }
      }
#endif

      if (this->expander_connected_binary_sensor_ != nullptr) {
        this->expander_connected_binary_sensor_->publish_state(this->expander_present_);
      }
    }

    void MicronComponent::poll_expander_(uint32_t now_ms) {
#ifdef USE_MICRON_I2C
      if (!this->expander_present_ || this->i2c_bus_ == nullptr) {
        return;
      }
      if ((now_ms - this->last_expander_poll_ms_) < MICRON_EXPANDER_POLL_MS) {
        return;
      }
      this->last_expander_poll_ms_ = now_ms;

      uint8_t raw = 0xFFU;
      if (this->i2c_bus_->read(this->expander_address_, &raw, 1) == i2c::ERROR_OK) {
        this->expander_error_streak_ = 0;
        const uint8_t state = this->expander_inverted_ ? static_cast<uint8_t>(~raw) : raw;
        this->publish_expander_outputs_(state, !this->has_published_expander_);
      } else {
        if (this->expander_error_streak_ < 255) {
          this->expander_error_streak_++;
        }
        if (this->expander_error_streak_ >= MICRON_EXPANDER_MAX_ERROR_STREAK) {
          ESP_LOGW(TAG, "PCF8574 I2C expander at 0x%02X stopped responding (%u errors) — disabling polling",
                   this->expander_address_, static_cast<unsigned>(this->expander_error_streak_));
          this->expander_present_ = false;
          if (this->expander_connected_binary_sensor_ != nullptr) {
            this->expander_connected_binary_sensor_->publish_state(false);
          }
        }
      }
#else
      (void) now_ms;
#endif
    }

    static const char *board_revision_str_(uint8_t rev) {
      switch (rev) {
        case MICRON_BOARD_REV2_ACTIVE:
          return "Rev 2.0 (active NPN bus inputs)";
        case MICRON_BOARD_REV2_PASSIVE:
          return "Rev 2.0 (passive divider fallback)";
        case MICRON_BOARD_REV1_PASSIVE:
        default:
          return "Rev 1.0 (passive dividers)";
      }
    }

    void MicronComponent::setup()
    {
      ESP_LOGCONFIG(TAG, "Setting up Micron...");

      if (this->pin_siren_ != nullptr) {
        this->pin_siren_->setup();
      }
      if (this->pin_siren_out_ != nullptr) {
        this->pin_siren_out_->setup();
        this->pin_siren_out_->digital_write(false);
      }

      // Probe optional PCF8574 / PCF8574A expander before attaching bus interrupts
      this->probe_expander_();

      // Restore 16-zone virtual DIP / keypad partition mask from flash (falls back to YAML default)
      this->partition_pref_ = global_preferences->make_preference<uint8_t>(this->preference_hash_, true);
      this->pref_initialized_ = true;
      uint8_t saved_mask = this->default_partition_mask_;
      if (this->partition_pref_.load(&saved_mask) && saved_mask <= 0x0FU) {
        this->apply_partition_mask_(saved_mask, false);
        ESP_LOGI(TAG, "Restored keypad partition mask from flash: 0x%X (A:%u B:%u C:%u D:%u)",
                 saved_mask,
                 (saved_mask >> 0) & 1U, (saved_mask >> 1) & 1U,
                 (saved_mask >> 2) & 1U, (saved_mask >> 3) & 1U);
      } else {
        this->apply_partition_mask_(this->default_partition_mask_, false);
        ESP_LOGI(TAG, "Using YAML default keypad partition mask: 0x%X (A:%u B:%u C:%u D:%u)",
                 this->default_partition_mask_,
                 (this->default_partition_mask_ >> 0) & 1U, (this->default_partition_mask_ >> 1) & 1U,
                 (this->default_partition_mask_ >> 2) & 1U, (this->default_partition_mask_ >> 3) & 1U);
      }

      this->store_.setup(this->pin_clock_, this->pin_data_, this->pin_data_out_);
#if defined(USE_WEBSERVER) && !defined(MICRON_DISABLE_WEB_UI)
      this->defer([this]() { this->setup_web_ui_(); });
#endif
      ESP_LOGCONFIG(TAG, "Setting up Micron...COMPLETED");
    }

    void MicronComponent::dump_config() {
      ESP_LOGCONFIG(TAG, "Micron (v%s):", MICRON_COMPONENT_VERSION);
      ESP_LOGCONFIG(TAG, "  Board Revision: %s", board_revision_str_(this->board_revision_));
      LOG_PIN("  Pin Clock: ", this->pin_clock_);
      LOG_PIN("  Pin Data: ", this->pin_data_);
      LOG_PIN("  Pin Data Out: ", this->pin_data_out_);
      LOG_PIN("  Pin Siren In: ", this->pin_siren_);
      LOG_PIN("  Pin Siren Out: ", this->pin_siren_out_);
#ifdef USE_MICRON_I2C
      if (this->i2c_bus_ != nullptr) {
        if (this->expander_present_) {
          ESP_LOGCONFIG(TAG, "  I2C Expander: PCF8574 detected at 0x%02X (%s, 8 inputs)",
                        this->expander_address_,
                        this->expander_inverted_ ? "active-LOW" : "active-HIGH");
        } else {
          ESP_LOGCONFIG(TAG, "  I2C Expander: Not detected (optional, skipped)");
        }
      } else {
        ESP_LOGCONFIG(TAG, "  I2C Expander: Not configured");
      }
#else
      ESP_LOGCONFIG(TAG, "  I2C Expander: Not configured");
#endif
      LOG_BINARY_SENSOR("  ", "Expander Connected", this->expander_connected_binary_sensor_);
      for (uint8_t i = 0; i < MICRON_EXPANDER_INPUT_COUNT; i++) {
        if (this->output_binary_sensors_[i] != nullptr) {
          char lbl[12];
          snprintf(lbl, sizeof(lbl), "Output %u", static_cast<unsigned>(i + 1U));
          LOG_BINARY_SENSOR("  ", lbl, this->output_binary_sensors_[i]);
        }
      }
      ESP_LOGCONFIG(TAG, "  Keypad Partitions (16-zone DIP 1-4): 0x%X (A:%u B:%u C:%u D:%u, YAML default: 0x%X)",
                    this->partition_mask_,
                    (this->partition_mask_ >> 0) & 1U,
                    (this->partition_mask_ >> 1) & 1U,
                    (this->partition_mask_ >> 2) & 1U,
                    (this->partition_mask_ >> 3) & 1U,
                    this->default_partition_mask_);
      LOG_SWITCH("  ", "Keypad Partition A (DIP 1)", this->partition_switches_[0]);
      LOG_SWITCH("  ", "Keypad Partition B (DIP 2)", this->partition_switches_[1]);
      LOG_SWITCH("  ", "Keypad Partition C (DIP 3)", this->partition_switches_[2]);
      LOG_SWITCH("  ", "Keypad Partition D (DIP 4)", this->partition_switches_[3]);
      LOG_BINARY_SENSOR("  ", "Zone 1", this->zone1_binary_sensor_);
      LOG_BINARY_SENSOR("  ", "Zone 2", this->zone2_binary_sensor_);
      LOG_BINARY_SENSOR("  ", "Zone 3", this->zone3_binary_sensor_);
      LOG_BINARY_SENSOR("  ", "Zone 4", this->zone4_binary_sensor_);
      LOG_BINARY_SENSOR("  ", "Zone 5", this->zone5_binary_sensor_);
      LOG_BINARY_SENSOR("  ", "Zone 6", this->zone6_binary_sensor_);
      LOG_BINARY_SENSOR("  ", "Zone 7", this->zone7_binary_sensor_);
      LOG_BINARY_SENSOR("  ", "Zone 8", this->zone8_binary_sensor_);
      LOG_BINARY_SENSOR("  ", "Zone 9", this->zone9_binary_sensor_);
      LOG_BINARY_SENSOR("  ", "Zone 10", this->zone10_binary_sensor_);
      LOG_BINARY_SENSOR("  ", "Zone 11", this->zone11_binary_sensor_);
      LOG_BINARY_SENSOR("  ", "Zone 12", this->zone12_binary_sensor_);
      LOG_BINARY_SENSOR("  ", "Zone 13", this->zone13_binary_sensor_);
      LOG_BINARY_SENSOR("  ", "Zone 14", this->zone14_binary_sensor_);
      LOG_BINARY_SENSOR("  ", "Zone 15", this->zone15_binary_sensor_);
      LOG_BINARY_SENSOR("  ", "Zone 16", this->zone16_binary_sensor_);
    }

    void MicronComponent::loop() {
      uint8_t board_type;
      uint8_t frame_size;
      uint8_t new_cmds[MicronStore::COMMAND_RING_SIZE];
      uint8_t new_cmd_count = 0;
      uint32_t raw_status;
      uint32_t raw_blinking;
      uint8_t raw_part_armed;
      uint8_t raw_part_blinking;
      uint32_t raw_sf16[4];
      uint32_t last_packet_ms;
      uint8_t raw_beep_mask;
      uint32_t beep_pulse_count;
      {
        InterruptLock lock;
        board_type = this->store_.alarm_board_type;
        frame_size = this->store_.frame_size;
        new_cmd_count = this->store_.drain_commands(new_cmds, MicronStore::COMMAND_RING_SIZE);
        raw_status = this->store_.status;
        raw_blinking = this->store_.blinking_status;
        raw_part_armed = this->store_.part16_armed;
        raw_part_blinking = this->store_.part16_blinking;
        for (uint8_t i = 0; i < 4; i++) {
          raw_sf16[i] = this->store_.sf16_status[i];
        }
        last_packet_ms = this->store_.last_packet_ms;
        raw_beep_mask = this->store_.raw_beep_mask;
        beep_pulse_count = this->store_.beep_pulse_count;
      }

      const uint32_t now_ms = millis();
      this->poll_expander_(now_ms);

      const bool siren_active = (this->pin_siren_ != nullptr) && this->pin_siren_->digital_read();
      if (this->siren_binary_sensor_ && this->pin_siren_ != nullptr) {
        this->siren_binary_sensor_->publish_state(siren_active);
      }

      if (board_type == MICRON_TYPE_UNKNOWN) {
        this->interim_state_ = MICRON_INTERIM_NONE;
        this->prev_armed_mask_ = 0;
        if (this->connected_binary_sensor_ && (!this->has_published_state_ || this->last_published_connected_)) {
          this->connected_binary_sensor_->publish_state(false);
          this->last_published_connected_ = false;
        }
        return;
      }

      if (!this->board_identified_logged_) {
        ESP_LOGI(TAG, "Identified Micron %u-zone panel (frame size: %u bits)", board_type, frame_size);
        this->board_identified_logged_ = true;
      }

      bool is_connected = (now_ms - last_packet_ms) < MICRON_CLOCK_TIMEOUT_MS;
      bool blink_on = ((now_ms / MICRON_BLINK_HALF_PERIOD_MS) & 1U) != 0;
      uint32_t status = is_connected ? (raw_status | (blink_on ? raw_blinking : 0U)) : 0U;
      uint32_t blinking_now = is_connected ? raw_blinking : 0U;
      uint8_t parts = is_connected ? static_cast<uint8_t>(raw_part_armed | (blink_on ? raw_part_blinking : 0U)) : 0U;

      // Track rhythmic panel beeping (exit/entry delay cadence) without flicker between pulses
      if (!is_connected) {
        this->rhythmic_beep_pulses_ = 0;
        this->rhythmic_beep_active_ = false;
        this->interim_state_ = MICRON_INTERIM_NONE;
        this->prev_armed_mask_ = 0;
      } else {
        if (raw_beep_mask != 0) {
          this->last_beep_active_ms_ = now_ms;
        }
        if (beep_pulse_count != this->last_beep_pulse_count_) {
          if (this->last_beep_pulse_ms_ != 0 && (now_ms - this->last_beep_pulse_ms_) <= MICRON_RHYTHMIC_BEEP_GAP_MS) {
            if (this->rhythmic_beep_pulses_ < 255) {
              this->rhythmic_beep_pulses_++;
            }
          } else {
            this->rhythmic_beep_pulses_ = 1;
          }
          this->last_beep_pulse_count_ = beep_pulse_count;
          this->last_beep_pulse_ms_ = now_ms;
          this->last_beep_active_ms_ = now_ms;
        }
        const bool beep_recent = (this->last_beep_active_ms_ != 0) &&
                                 ((now_ms - this->last_beep_active_ms_) <= MICRON_RHYTHMIC_BEEP_GAP_MS);
        if (!beep_recent) {
          this->rhythmic_beep_pulses_ = 0;
        }
        const bool beep_blinking = (board_type == MICRON_TYPE_16ZONE)
                                       ? ((raw_blinking & MICRON16_BEEP_MASK) != 0)
                                       : ((raw_blinking & (MICRON_BEEP_A_MASK | MICRON_BEEP_B_MASK)) != 0);
        this->rhythmic_beep_active_ = beep_recent && (this->rhythmic_beep_pulses_ >= 2 || beep_blinking);

        // Derive Arming (exit delay) vs Entry Delay (pending) interim states
        bool is_alarm = siren_active;
        uint8_t cur_armed_mask = 0;
        bool any_zone_on = false;
        if (board_type == MICRON_TYPE_16ZONE) {
          is_alarm = is_alarm || (((raw_status | raw_blinking) & MICRON16_ALARM_MASK) != 0);
          cur_armed_mask = static_cast<uint8_t>((raw_part_armed | raw_part_blinking) & 0x0FU);
          if (cur_armed_mask == 0 && (((raw_status | raw_blinking) & MICRON16_ARMED_MASK) != 0)) {
            cur_armed_mask = 0x0FU;
          }
          any_zone_on = (((raw_status | raw_blinking) & 0x0000FFFFUL) != 0);
        } else {
          const bool part_blink = (raw_blinking & (MICRON_ZONE_A_MASK | MICRON_ZONE_B_MASK)) != 0;
          const bool zone_blink = (raw_blinking & 0x0000033FUL) != 0;
          is_alarm = is_alarm || (part_blink && zone_blink);
          if (((raw_status | raw_blinking) & MICRON_ZONE_A_MASK) != 0) cur_armed_mask |= 0x01U;
          if (((raw_status | raw_blinking) & MICRON_ZONE_B_MASK) != 0) cur_armed_mask |= 0x02U;
          any_zone_on = (((raw_status | raw_blinking) & 0x0000033FUL) != 0);
        }

        if (is_alarm || cur_armed_mask == 0) {
          this->interim_state_ = MICRON_INTERIM_NONE;
          this->prev_armed_mask_ = 0;
        } else {
          if ((cur_armed_mask & ~this->prev_armed_mask_) != 0) {
            this->armed_since_ms_ = now_ms;
          }
          this->prev_armed_mask_ = cur_armed_mask;
          const bool just_armed = (now_ms - this->armed_since_ms_) <= MICRON_ARMING_ENTER_WINDOW_MS;

          if (board_type == MICRON_TYPE_16ZONE) {
            if (raw_part_blinking != 0) {
              // 16-zone arming partitions blink throughout exit delay
              this->interim_state_ = MICRON_INTERIM_ARMING;
            } else if (just_armed && any_zone_on && beep_recent) {
              this->interim_state_ = MICRON_INTERIM_ARMING;
            } else if (this->rhythmic_beep_active_) {
              this->interim_state_ = MICRON_INTERIM_PENDING;
            } else {
              this->interim_state_ = MICRON_INTERIM_NONE;
            }
          } else {
            // 8-zone: partitions A/B stay solid ON during arming while zones are ON & panel beeps rhythmically
            if (this->interim_state_ == MICRON_INTERIM_ARMING && beep_recent) {
              this->interim_state_ = MICRON_INTERIM_ARMING;
            } else if (just_armed && any_zone_on && (raw_beep_mask != 0 || this->rhythmic_beep_pulses_ >= 1 || beep_blinking)) {
              this->interim_state_ = MICRON_INTERIM_ARMING;
            } else if (this->rhythmic_beep_active_) {
              this->interim_state_ = MICRON_INTERIM_PENDING;
            } else {
              this->interim_state_ = MICRON_INTERIM_NONE;
            }
          }
        }
      }

      if (!this->has_published_state_ || status != this->last_published_status_ ||
          blinking_now != this->last_published_blinking_ || parts != this->last_published_parts_) {
        this->last_published_status_ = status;
        this->last_published_blinking_ = blinking_now;
        this->last_published_parts_ = parts;

        if (board_type == MICRON_TYPE_16ZONE) {
          // Verified Z16040C 16-zone mapping (4-partition aggregated wire order, verified on MX-900)
          if (this->m_binary_sensor_) {
            this->m_binary_sensor_->publish_state((status & MICRON16_MAINS_MASK) == MICRON16_MAINS_MASK);
          }
          if (this->battery_binary_sensor_) {
            // b21 blinking = AC mains failed / running on battery
            this->battery_binary_sensor_->publish_state((blinking_now & MICRON16_MAINS_MASK) != 0);
          }
          if (this->alarm_binary_sensor_) {
            // b20 = Bell / Alarm icon (rings bell & animates lock)
            this->alarm_binary_sensor_->publish_state((status & MICRON16_ALARM_MASK) != 0);
          }
          if (this->fault_binary_sensor_) {
            // b19 = System Fault '!' icon
            this->fault_binary_sensor_->publish_state((status & MICRON16_FAULT_MASK) != 0);
          }
          // Per-partition armed flags extracted from b18 (0x04) inside each A(00)/B(10)/C(01)/D(11) subframe
          if (this->zonea_binary_sensor_) this->zonea_binary_sensor_->publish_state((parts & 0x01U) != 0);
          if (this->zoneb_binary_sensor_) this->zoneb_binary_sensor_->publish_state((parts & 0x02U) != 0);
          if (this->zonec_binary_sensor_) this->zonec_binary_sensor_->publish_state((parts & 0x04U) != 0);
          if (this->zoned_binary_sensor_) this->zoned_binary_sensor_->publish_state((parts & 0x08U) != 0);
          // b24..b27 = Per-partition keypad beepers (A..D); b16 = Moon icon (Night Armed)
          if (this->beep1_binary_sensor_) this->beep1_binary_sensor_->publish_state((status & MICRON16_BEEP_MASK) != 0);
          if (this->beep3_binary_sensor_) this->beep3_binary_sensor_->publish_state((status & MICRON16_BEEP_HIGH_MASK) != 0);
          if (this->beepa_binary_sensor_) this->beepa_binary_sensor_->publish_state((status & MICRON16_BEEP_A_MASK) != 0);
          if (this->beepb_binary_sensor_) this->beepb_binary_sensor_->publish_state((status & MICRON16_BEEP_B_MASK) != 0);
          if (this->beepc_binary_sensor_) this->beepc_binary_sensor_->publish_state((status & MICRON16_BEEP_C_MASK) != 0);
          if (this->beepd_binary_sensor_) this->beepd_binary_sensor_->publish_state((status & MICRON16_BEEP_D_MASK) != 0);
          if (this->night_binary_sensor_) this->night_binary_sensor_->publish_state((status & MICRON16_NIGHT_MASK) != 0);
          if (this->test2_binary_sensor_) this->test2_binary_sensor_->publish_state((status & 0x00020000UL) != 0);

          if (this->zone1_binary_sensor_)  this->zone1_binary_sensor_->publish_state((status & MICRON16_ZONE_1_MASK) == MICRON16_ZONE_1_MASK);
          if (this->zone2_binary_sensor_)  this->zone2_binary_sensor_->publish_state((status & MICRON16_ZONE_2_MASK) == MICRON16_ZONE_2_MASK);
          if (this->zone3_binary_sensor_)  this->zone3_binary_sensor_->publish_state((status & MICRON16_ZONE_3_MASK) == MICRON16_ZONE_3_MASK);
          if (this->zone4_binary_sensor_)  this->zone4_binary_sensor_->publish_state((status & MICRON16_ZONE_4_MASK) == MICRON16_ZONE_4_MASK);
          if (this->zone5_binary_sensor_)  this->zone5_binary_sensor_->publish_state((status & MICRON16_ZONE_5_MASK) == MICRON16_ZONE_5_MASK);
          if (this->zone6_binary_sensor_)  this->zone6_binary_sensor_->publish_state((status & MICRON16_ZONE_6_MASK) == MICRON16_ZONE_6_MASK);
          if (this->zone7_binary_sensor_)  this->zone7_binary_sensor_->publish_state((status & MICRON16_ZONE_7_MASK) == MICRON16_ZONE_7_MASK);
          if (this->zone8_binary_sensor_)  this->zone8_binary_sensor_->publish_state((status & MICRON16_ZONE_8_MASK) == MICRON16_ZONE_8_MASK);
          if (this->zone9_binary_sensor_)  this->zone9_binary_sensor_->publish_state((status & MICRON16_ZONE_9_MASK) == MICRON16_ZONE_9_MASK);
          if (this->zone10_binary_sensor_) this->zone10_binary_sensor_->publish_state((status & MICRON16_ZONE_10_MASK) == MICRON16_ZONE_10_MASK);
          if (this->zone11_binary_sensor_) this->zone11_binary_sensor_->publish_state((status & MICRON16_ZONE_11_MASK) == MICRON16_ZONE_11_MASK);
          if (this->zone12_binary_sensor_) this->zone12_binary_sensor_->publish_state((status & MICRON16_ZONE_12_MASK) == MICRON16_ZONE_12_MASK);
          if (this->zone13_binary_sensor_) this->zone13_binary_sensor_->publish_state((status & MICRON16_ZONE_13_MASK) == MICRON16_ZONE_13_MASK);
          if (this->zone14_binary_sensor_) this->zone14_binary_sensor_->publish_state((status & MICRON16_ZONE_14_MASK) == MICRON16_ZONE_14_MASK);
          if (this->zone15_binary_sensor_) this->zone15_binary_sensor_->publish_state((status & MICRON16_ZONE_15_MASK) == MICRON16_ZONE_15_MASK);
          if (this->zone16_binary_sensor_) this->zone16_binary_sensor_->publish_state((status & MICRON16_ZONE_16_MASK) == MICRON16_ZONE_16_MASK);
        } else {
          // Verified Z8020C 8-zone mapping
          if (this->m_binary_sensor_) {
            this->m_binary_sensor_->publish_state((status & MICRON_M_MASK) == MICRON_M_MASK);
          }
          if (this->battery_binary_sensor_) {
            this->battery_binary_sensor_->publish_state((status & MICRON_BATTERY_MASK) == MICRON_BATTERY_MASK);
          }
          if (this->alarm_binary_sensor_) {
            // 8-zone alarm (Bell): Zone A or Zone B blinking AND an alarming zone blinking (distinguishes from Prog Data Mode)
            bool part_blink = (blinking_now & (MICRON_ZONE_A_MASK | MICRON_ZONE_B_MASK)) != 0;
            bool zone_blink = (blinking_now & 0x0000033FUL) != 0;
            this->alarm_binary_sensor_->publish_state(part_blink && zone_blink);
          }
          if (this->fault_binary_sensor_) {
            // 8-zone system fault: Mains LED (M) blinking
            this->fault_binary_sensor_->publish_state((blinking_now & MICRON_M_MASK) != 0);
          }
          if (this->zonea_binary_sensor_) {
            this->zonea_binary_sensor_->publish_state((status & MICRON_ZONE_A_MASK) == MICRON_ZONE_A_MASK);
          }
          if (this->zoneb_binary_sensor_) {
            this->zoneb_binary_sensor_->publish_state((status & MICRON_ZONE_B_MASK) == MICRON_ZONE_B_MASK);
          }
          if (this->zonec_binary_sensor_) this->zonec_binary_sensor_->publish_state(false);
          if (this->zoned_binary_sensor_) this->zoned_binary_sensor_->publish_state(false);

          if (this->beep1_binary_sensor_) {
            this->beep1_binary_sensor_->publish_state((status & MICRON_KEY_BEEP_1_MASK) == MICRON_KEY_BEEP_1_MASK);
          }
          if (this->beep3_binary_sensor_) {
            this->beep3_binary_sensor_->publish_state((status & MICRON_KEY_BEEP_3_MASK) == MICRON_KEY_BEEP_3_MASK);
          }
          if (this->beepa_binary_sensor_) {
            this->beepa_binary_sensor_->publish_state((status & MICRON_BEEP_A_MASK) == MICRON_BEEP_A_MASK);
          }
          if (this->beepb_binary_sensor_) {
            this->beepb_binary_sensor_->publish_state((status & MICRON_BEEP_B_MASK) == MICRON_BEEP_B_MASK);
          }
          if (this->beepc_binary_sensor_) this->beepc_binary_sensor_->publish_state(false);
          if (this->beepd_binary_sensor_) this->beepd_binary_sensor_->publish_state(false);

          if (this->zone1_binary_sensor_)  this->zone1_binary_sensor_->publish_state((status & MICRON_ZONE_1_MASK) == MICRON_ZONE_1_MASK);
          if (this->zone2_binary_sensor_)  this->zone2_binary_sensor_->publish_state((status & MICRON_ZONE_2_MASK) == MICRON_ZONE_2_MASK);
          if (this->zone3_binary_sensor_)  this->zone3_binary_sensor_->publish_state((status & MICRON_ZONE_3_MASK) == MICRON_ZONE_3_MASK);
          if (this->zone4_binary_sensor_)  this->zone4_binary_sensor_->publish_state((status & MICRON_ZONE_4_MASK) == MICRON_ZONE_4_MASK);
          if (this->zone5_binary_sensor_)  this->zone5_binary_sensor_->publish_state((status & MICRON_ZONE_5_MASK) == MICRON_ZONE_5_MASK);
          if (this->zone6_binary_sensor_)  this->zone6_binary_sensor_->publish_state((status & MICRON_ZONE_6_MASK) == MICRON_ZONE_6_MASK);
          if (this->zone7_binary_sensor_)  this->zone7_binary_sensor_->publish_state((status & MICRON_ZONE_7_MASK) == MICRON_ZONE_7_MASK);
          if (this->zone8_binary_sensor_)  this->zone8_binary_sensor_->publish_state((status & MICRON_ZONE_8_MASK) == MICRON_ZONE_8_MASK);
          if (this->zone9_binary_sensor_)  this->zone9_binary_sensor_->publish_state(false);
          if (this->zone10_binary_sensor_) this->zone10_binary_sensor_->publish_state(false);
          if (this->zone11_binary_sensor_) this->zone11_binary_sensor_->publish_state(false);
          if (this->zone12_binary_sensor_) this->zone12_binary_sensor_->publish_state(false);
          if (this->zone13_binary_sensor_) this->zone13_binary_sensor_->publish_state(false);
          if (this->zone14_binary_sensor_) this->zone14_binary_sensor_->publish_state(false);
          if (this->zone15_binary_sensor_) this->zone15_binary_sensor_->publish_state(false);
          if (this->zone16_binary_sensor_) this->zone16_binary_sensor_->publish_state(false);

          if (this->night_binary_sensor_) {
            this->night_binary_sensor_->publish_state((status & MICRON_NIGHT_ARMED_MASK) == MICRON_NIGHT_ARMED_MASK);
          }
          if (this->test2_binary_sensor_) {
            this->test2_binary_sensor_->publish_state((status & MICRON_0800_MASK) == MICRON_0800_MASK);
          }
        }
      }

      if (!this->has_published_state_ || is_connected != this->last_published_connected_) {
        this->last_published_connected_ = is_connected;
        if (this->connected_binary_sensor_) {
          this->connected_binary_sensor_->publish_state(is_connected);
        }
      }
      this->has_published_state_ = true;

      if (new_cmd_count > 0) {
        for (uint8_t k = 0; k < new_cmd_count; k++) {
          uint8_t cmd = new_cmds[k];
          if (this->keypad_history_count_ < MICRON_KEYPAD_HISTORY_LEN) {
            this->keypad_history_[this->keypad_history_count_++] = cmd;
          } else {
            for (uint8_t i = 0; i < MICRON_KEYPAD_HISTORY_LEN - 1; i++) {
              this->keypad_history_[i] = this->keypad_history_[i + 1];
            }
            this->keypad_history_[MICRON_KEYPAD_HISTORY_LEN - 1] = cmd;
          }
        }

        if (this->keypad_text_sensor_) {
          std::string readable;
          readable.reserve(80);
          char tmp[8];
          for (uint8_t i = 0; i < this->keypad_history_count_; i++) {
            if (i > 0) readable.push_back(' ');
            readable.append(command_to_key_str(this->keypad_history_[i], tmp, sizeof(tmp)));
          }
          this->keypad_text_sensor_->publish_state(readable);
        }

        if (this->keypadhex_text_sensor_) {
          std::string hex_str;
          hex_str.reserve(105);
          char tmp[8];
          for (uint8_t i = 0; i < this->keypad_history_count_; i++) {
            if (i > 0) hex_str.push_back(' ');
            snprintf(tmp, sizeof(tmp), "0x%02x", this->keypad_history_[i]);
            hex_str.append(tmp);
          }
          this->keypadhex_text_sensor_->publish_state(hex_str);
        }
      }
      if (this->status_text_sensor_) {
        if (board_type == MICRON_TYPE_16ZONE) {
          uint32_t cur_sf16[4];
          bool changed = !this->has_published_sf16_;
          for (uint8_t i = 0; i < 4; i++) {
            cur_sf16[i] = is_connected ? raw_sf16[i] : 0U;
            if (cur_sf16[i] != this->last_published_sf16_[i]) {
              changed = true;
            }
          }
          if (changed) {
            this->has_published_sf16_ = true;
            for (uint8_t i = 0; i < 4; i++) {
              this->last_published_sf16_[i] = cur_sf16[i];
            }
            char buf[48];
            snprintf(buf, sizeof(buf), "A:%08" PRIx32 " B:%08" PRIx32 " C:%08" PRIx32 " D:%08" PRIx32,
                     cur_sf16[0], cur_sf16[1], cur_sf16[2], cur_sf16[3]);
            this->status_text_sensor_->publish_state(buf);
          }
        } else if (this->status_dedupe_.next(status)) {
          char buf[12];
          snprintf(buf, sizeof(buf), "0x%04" PRIx32, status);
          this->status_text_sensor_->publish_state(buf);
        }
      }

      const uint32_t cmd_delay_ms = (board_type == MICRON_TYPE_16ZONE)
                                        ? MICRON_MAX_COMMAND_DELAY_16ZONE_MS
                                        : MICRON_MAX_COMMAND_DELAY_MS;
      if (!this->command_queue_.empty() && (now_ms - this->last_command_ms_) >= cmd_delay_ms) {
        this->last_command_ms_ = now_ms;
        auto next_cmd = this->command_queue_.front();
        const uint8_t repeat = (board_type == MICRON_TYPE_16ZONE)
                                   ? MICRON_COMMAND_REPEAT_16ZONE
                                   : MICRON_COMMAND_REPEAT_8ZONE;
        ESP_LOGD(TAG, "Write command: 0x%02x (repeat=%u)", next_cmd, repeat);
        this->store_.write(next_cmd, repeat);
        this->last_command_ = next_cmd;
        this->command_queue_.pop();
        if (this->command_queue_.empty()) {
          ESP_LOGD(TAG, "All commands written");
        }
      }
    }

    void MicronComponent::update() {
      uint8_t command;
      uint32_t status;
      uint32_t blinking;
      uint8_t part_armed;
      uint8_t part_blinking;
      uint32_t sf16[4];
      uint32_t interrupts;
      uint32_t glitches;
      uint32_t bits_received;
      uint32_t packets_received;
      uint32_t packets_with_interference;
      uint32_t commands_sent;
      uint8_t board_type;
      uint8_t candidate_bits;
      uint8_t match_count;
      uint32_t min_low_us;
      uint32_t max_low_us;
      uint32_t min_high_us;
      uint32_t max_high_us;
      uint32_t min_gap_us;
      uint32_t max_gap_us;
      {
        InterruptLock lock;
        command = this->store_.command;
        status = this->store_.status;
        blinking = this->store_.blinking_status;
        part_armed = this->store_.part16_armed;
        part_blinking = this->store_.part16_blinking;
        for (uint8_t i = 0; i < 4; i++) {
          sf16[i] = this->store_.sf16_status[i];
        }
        interrupts = this->store_.interrupts;
        glitches = this->store_.glitches;
        bits_received = this->store_.bits_received;
        packets_received = this->store_.packets_received;
        packets_with_interference = this->store_.packets_with_interference;
        commands_sent = this->store_.commands_sent;
        board_type = this->store_.alarm_board_type;
        candidate_bits = this->store_.id_candidate_bits;
        match_count = this->store_.id_match_count;
        min_low_us = this->store_.min_low_us;
        max_low_us = this->store_.max_low_us;
        min_high_us = this->store_.min_high_us;
        max_high_us = this->store_.max_high_us;
        min_gap_us = this->store_.min_gap_us;
        max_gap_us = this->store_.max_gap_us;
        this->store_.min_low_us = UINT32_MAX;
        this->store_.max_low_us = 0;
        this->store_.min_high_us = UINT32_MAX;
        this->store_.max_high_us = 0;
        this->store_.min_gap_us = UINT32_MAX;
        this->store_.max_gap_us = 0;
      }

      ESP_LOGD(TAG, "Command: 0x%02x, Status: 0x%08" PRIx32 ", Blinking: 0x%08" PRIx32, command, status, blinking);
      if (board_type == MICRON_TYPE_16ZONE) {
        ESP_LOGD(TAG, "Subframes: A:%08" PRIx32 " B:%08" PRIx32 " C:%08" PRIx32 " D:%08" PRIx32 ", PartArmed: 0x%x, PartBlink: 0x%x, KeypadMask: 0x%x",
          sf16[0], sf16[1], sf16[2], sf16[3], part_armed, part_blinking, this->partition_mask_);
      }
      ESP_LOGD(TAG, "Interrupts: %" PRIu32 ", Glitches: %" PRIu32 ", Bits: %" PRIu32 ", Packets: %" PRIu32 ", Interference: %" PRIu32 ", Commands Sent: %" PRIu32,
        interrupts,
        glitches,
        bits_received,
        packets_received,
        packets_with_interference,
        commands_sent);
      ESP_LOGD(TAG, "Board: %u-zone, ID candidate bits: %u, ID matches: %u",
        board_type,
        candidate_bits,
        match_count);
      if (max_gap_us > 0) {
        ESP_LOGD(TAG, "Clock timing (us) - Low: %" PRIu32 "..%" PRIu32 ", High: %" PRIu32 "..%" PRIu32 ", Gap: %" PRIu32 "..%" PRIu32,
          min_low_us, max_low_us, min_high_us, max_high_us, min_gap_us, max_gap_us);
      }
    }

    float MicronComponent::get_setup_priority() const { return setup_priority::DATA; }

  } // namespace micron
} // namespace esphome
