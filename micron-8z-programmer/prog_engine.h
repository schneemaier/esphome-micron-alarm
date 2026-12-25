#pragma once

#include "micron_bus.h"
#include "z8020_map.h"
#include <stdint.h>
#include <string.h>
#include <stdio.h>

namespace micron8z {

enum JobType : uint8_t {
  JOB_NONE           = 0,
  JOB_READ_ALL       = 1,
  JOB_WRITE_DEFAULTS = 2,
  JOB_WRITE_CSV      = 3,
  JOB_PROBE_READ     = 4,
  JOB_PROBE_WRITE    = 5
};

enum RowState : uint8_t {
  ROW_IDLE      = 0,
  ROW_WORKING   = 1,
  ROW_READ      = 2,
  ROW_UNCHANGED = 3,
  ROW_WRITTEN   = 4,
  ROW_VERIFIED  = 5,
  ROW_SKIPPED   = 6,
  ROW_ERROR     = 7
};

struct ProgConfig {
  uint16_t key_gap_ms = 260;            // Delay between consecutive keypresses
  uint16_t settle_ms  = 380;            // Delay after entering address/digit before reading LEDs
  uint8_t  settle_frames = 5;           // Minimum fresh filtered frames to wait after key sequence
  bool verify_prog_mode = true;         // Verify S1 solid (Address Mode) & S1 blink (Data Mode)
  bool verify_writes = true;            // Re-enter address after writing to verify stored value
  bool preserve_installer_code = true;  // Skip Loc 160 during defaults/CSV write unless unchecked
  bool fast_phone_list = true;          // Stop reading Loc 0 after 2 consecutive erased digits
  bool disable_dialer_361 = true;       // Erase Loc 361 (Call Attempts) on defaults to stop relay clicking
  bool allow_410_lockout = false;       // Safety guard: keep Loc 410 LED 3 ON unless explicitly allowed
  KeyComboConfig combos{};
};

struct ProgProgress {
  JobType job = JOB_NONE;
  bool running = false;
  bool done = false;
  bool aborted = false;
  bool has_error = false;
  uint16_t current_idx = 0;
  uint16_t total_items = 0;
  uint16_t completed_items = 0;
  uint16_t current_addr = 0;
  uint8_t current_digit = 0;
  uint8_t current_digits_total = 0;
  uint16_t count_read = 0;
  uint16_t count_written = 0;
  uint16_t count_unchanged = 0;
  uint16_t count_verified = 0;
  uint16_t count_skipped = 0;
  uint16_t count_errors = 0;
  uint32_t table_rev = 0;
  char message[144]{};
  char probe_result[128]{};
};

class Z8020Programmer {
 public:
  void begin(Micron8zBus *bus) {
    bus_ = bus;
    clear_buffers();
  }

  void clear_buffers() {
    memset(current_buf_, VAL_UNREAD, sizeof(current_buf_));
    memset(raw_leds_buf_, 0x00, sizeof(raw_leds_buf_));
    memset(target_buf_, 0x00, sizeof(target_buf_));
    memset(upload_buf_, 0x00, sizeof(upload_buf_));
    memset(upload_present_, 0x00, sizeof(upload_present_));
    memset(write_mask_, 0x00, sizeof(write_mask_));
    memset(row_state_, ROW_IDLE, sizeof(row_state_));
    upload_row_count_ = 0;
    has_read_data_ = false;
    prog_ = ProgProgress{};
    snprintf(prog_.message, sizeof(prog_.message), "Idle");
  }

  // Validate 4-digit administrator (installer) password
  static bool valid_admin_code(const char *code) {
    if (code == nullptr || strlen(code) != 4) return false;
    for (int i = 0; i < 4; i++) {
      if (code[i] < '0' || code[i] > '9') return false;
    }
    return true;
  }

  // Start reading all 178 Z8020C settings
  bool start_read_all(const char *admin_code, char *err, size_t err_sz) {
    if (!preflight_(admin_code, err, err_sz)) return false;

    memset(current_buf_, VAL_UNREAD, sizeof(current_buf_));
    memset(raw_leds_buf_, 0x00, sizeof(raw_leds_buf_));
    memset(row_state_, ROW_IDLE, sizeof(row_state_));
    has_read_data_ = false;

    init_job_(JOB_READ_ALL, admin_code, Z8020_LOC_COUNT);
    snprintf(prog_.message, sizeof(prog_.message), "Entering programming mode...");
    return true;
  }

  // Start writing built-in Z8020C factory defaults (or custom defaults merged with built-ins)
  bool start_write_defaults(const char *admin_code, bool use_uploaded_csv_as_defaults,
                            bool fill_missing_with_builtin, char *err, size_t err_sz) {
    if (!preflight_(admin_code, err, err_sz)) return false;

    if (use_uploaded_csv_as_defaults && upload_row_count_ == 0) {
      snprintf(err, err_sz, "No CSV uploaded yet. Upload a CSV file first.");
      return false;
    }

    // Start from built-in Z8020C manual defaults
    load_factory_defaults(target_buf_);
    memset(write_mask_, 0x00, sizeof(write_mask_));

    uint16_t count = 0;
    for (uint16_t i = 0; i < Z8020_LOC_COUNT; i++) {
      LocDef loc = get_loc_def(i);
      bool in_csv = is_bit_set_(upload_present_, i);

      if (use_uploaded_csv_as_defaults) {
        if (in_csv) {
          memcpy(&target_buf_[loc.offset], &upload_buf_[loc.offset], loc.length);
          set_bit_(write_mask_, i);
          count++;
        } else if (fill_missing_with_builtin) {
          set_bit_(write_mask_, i);
          count++;
        }
      } else {
        set_bit_(write_mask_, i);
        count++;
      }

      // Optional dialer disable: erase Loc 361 (Call Attempts) on built-in defaults / omitted CSV rows
      // (Z8020C still clicks the dialer relay with Loc 361=8 even when Loc 0 is empty)
      if (loc.addr == 361 && cfg.disable_dialer_361 && is_bit_set_(write_mask_, i) &&
          (!use_uploaded_csv_as_defaults || !in_csv)) {
        target_buf_[loc.offset] = 0x00;
      }

      // Safety guard on Loc 410 LED 3 (emergency 1+3 power-up programming)
      if (loc.addr == 410 && !cfg.allow_410_lockout && is_bit_set_(write_mask_, i)) {
        target_buf_[loc.offset] |= 0x04; // Keep LED 3 ON
      }
    }

    if (count == 0) {
      snprintf(err, err_sz, "Nothing selected to write.");
      return false;
    }

    memset(row_state_, ROW_IDLE, sizeof(row_state_));
    init_job_(use_uploaded_csv_as_defaults ? JOB_WRITE_CSV : JOB_WRITE_DEFAULTS, admin_code, count);
    snprintf(prog_.message, sizeof(prog_.message), "Entering programming mode to write %u settings...", count);
    return true;
  }

  // Start writing ONLY rows present in the user-uploaded CSV (or all rows if fill_missing_with_defaults)
  bool start_write_csv(const char *admin_code, bool fill_missing_with_defaults,
                       char *err, size_t err_sz) {
    return start_write_defaults(admin_code, true, fill_missing_with_defaults, err, err_sz);
  }

  // Single-address Read Probe
  bool start_probe_read(const char *admin_code, uint16_t addr, char *err, size_t err_sz) {
    if (!preflight_(admin_code, err, err_sz)) return false;
    int16_t idx = find_loc_by_addr(addr);
    if (idx < 0) {
      snprintf(err, err_sz, "Address %u is not a valid Z8020C location.", addr);
      return false;
    }
    probe_idx_ = static_cast<uint16_t>(idx);
    init_job_(JOB_PROBE_READ, admin_code, 1);
    prog_.probe_result[0] = '\0';
    snprintf(prog_.message, sizeof(prog_.message), "Probing address %u...", addr);
    return true;
  }

  // Single-address Write Probe
  bool start_probe_write(const char *admin_code, uint16_t addr, const char *val_str,
                         char *err, size_t err_sz) {
    if (!preflight_(admin_code, err, err_sz)) return false;
    int16_t idx = find_loc_by_addr(addr);
    if (idx < 0) {
      snprintf(err, err_sz, "Address %u is not a valid Z8020C location.", addr);
      return false;
    }
    LocDef loc = get_loc_def(static_cast<uint16_t>(idx));
    if (!parse_loc_value(loc, val_str, target_buf_)) {
      snprintf(err, err_sz, "Invalid value '%s' for address %u.", val_str, addr);
      return false;
    }
    if (loc.addr == 410 && !cfg.allow_410_lockout) {
      target_buf_[loc.offset] |= 0x04;
    }
    probe_idx_ = static_cast<uint16_t>(idx);
    memset(write_mask_, 0x00, sizeof(write_mask_));
    set_bit_(write_mask_, probe_idx_);
    init_job_(JOB_PROBE_WRITE, admin_code, 1);
    prog_.probe_result[0] = '\0';
    snprintf(prog_.message, sizeof(prog_.message), "Writing address %u...", addr);
    return true;
  }

  // Abort active job cleanly (exits programming mode via * *)
  void abort() {
    if (!prog_.running) {
      // Even when idle, allow sending * * to exit programming mode safely
      if (bus_ != nullptr) {
        bus_->cancel_tx();
        start_exit_only_();
      }
      return;
    }
    prog_.aborted = true;
    snprintf(prog_.message, sizeof(prog_.message), "Aborting — exiting programming mode...");
    if (bus_ != nullptr) {
      bus_->cancel_tx();
    }
    begin_exit_prog_();
  }

  // Upload CSV staging helpers (streaming line-by-line without large heap allocs)
  void begin_csv_upload() {
    memset(upload_buf_, 0x00, sizeof(upload_buf_));
    memset(upload_present_, 0x00, sizeof(upload_present_));
    upload_row_count_ = 0;
    upload_parse_res_ = CsvParseResult{};
    upload_line_num_ = 0;
  }

  void feed_csv_line(const char *line) {
    upload_line_num_++;
    bool ignored = false;
    if (parse_csv_line(line, upload_buf_, upload_present_, ignored)) {
      if (ignored) {
        upload_parse_res_.skipped_rows++;
      } else {
        upload_parse_res_.parsed_rows++;
      }
    } else {
      upload_parse_res_.error_rows++;
      if (upload_parse_res_.first_error_line == 0) {
        upload_parse_res_.first_error_line = upload_line_num_;
      }
    }
  }

  CsvParseResult finish_csv_upload() {
    uint16_t cnt = 0;
    for (uint16_t i = 0; i < Z8020_LOC_COUNT; i++) {
      if (is_bit_set_(upload_present_, i)) cnt++;
    }
    upload_row_count_ = cnt;
    prog_.table_rev++;
    return upload_parse_res_;
  }

  // Non-blocking tick — call frequently from Arduino loop()
  void tick() {
    if (bus_ == nullptr || state_ == ST_IDLE) return;

    BusSnapshot snap = bus_->snapshot();

    // Handle bus disconnect during active operation
    if (!snap.connected && state_ != ST_EXIT_SEND && state_ != ST_EXIT_WAIT) {
      fail_job_("Bus disconnected during programming!");
      return;
    }

    // Step 1: Drain queued key sequence if any
    if (seq_pos_ < seq_len_) {
      uint32_t now = millis();
      if (!snap.tx_busy && (now - last_key_ms_) >= cfg.key_gap_ms) {
        if (bus_->send_key(seq_[seq_pos_], 2)) {
          seq_pos_++;
          last_key_ms_ = now;
          if (seq_pos_ == seq_len_) {
            settle_start_ms_ = now;
            settle_start_frames_ = snap.filtered_frames;
          }
        }
      }
      return;
    }

    // Step 2: Wait for key transmission completion + LED settle window
    if (waiting_settle_) {
      uint32_t now = millis();
      if (snap.tx_busy) {
        settle_start_ms_ = now;
        settle_start_frames_ = snap.filtered_frames;
        return;
      }
      if ((now - settle_start_ms_) < settle_wait_ms_) return;
      if ((snap.filtered_frames - settle_start_frames_) < cfg.settle_frames) {
        // Hard cap timeout so a quiet/paused bus can't deadlock forever
        if ((now - settle_start_ms_) < (settle_wait_ms_ + 1500U)) return;
      }
      waiting_settle_ = false;
    }

    // Step 3: Process current state after settle completes
    switch (state_) {
      case ST_ENTER_WAIT:
        on_enter_settled_(snap);
        break;
      case ST_NEXT_LOC:
        advance_to_next_loc_();
        break;
      case ST_GOTO_WAIT:
        on_goto_settled_(snap);
        break;
      case ST_READ_DIGIT_WAIT:
        on_read_digit_settled_(snap);
        break;
      case ST_WRITE_DIGIT_CHECK:
        on_write_digit_check_(snap);
        break;
      case ST_WRITE_LED_STEP:
        on_write_led_step_(snap);
        break;
      case ST_VERIFY_GOTO_WAIT:
        on_verify_goto_settled_(snap);
        break;
      case ST_VERIFY_DIGIT_WAIT:
        on_verify_digit_settled_(snap);
        break;
      case ST_EXIT_SEND:
        begin_exit_prog_();
        break;
      case ST_EXIT_WAIT:
        on_exit_settled_(snap);
        break;
      default:
        state_ = ST_IDLE;
        break;
    }
  }

  // Accessors
  const ProgProgress &progress() const { return prog_; }
  const uint8_t *current_buf() const { return current_buf_; }
  const uint8_t *raw_leds_buf() const { return raw_leds_buf_; }
  const uint8_t *upload_buf() const { return upload_buf_; }
  const uint8_t *upload_present() const { return upload_present_; }
  const uint8_t *row_states() const { return row_state_; }
  uint16_t upload_row_count() const { return upload_row_count_; }
  bool has_read_data() const { return has_read_data_; }
  bool is_row_in_upload(uint16_t idx) const { return is_bit_set_(upload_present_, idx); }

  ProgConfig cfg{};

 private:
  enum State : uint8_t {
    ST_IDLE = 0,
    ST_ENTER_WAIT,
    ST_NEXT_LOC,
    ST_GOTO_WAIT,
    ST_READ_DIGIT_WAIT,
    ST_WRITE_DIGIT_CHECK,
    ST_WRITE_LED_STEP,
    ST_VERIFY_GOTO_WAIT,
    ST_VERIFY_DIGIT_WAIT,
    ST_EXIT_SEND,
    ST_EXIT_WAIT
  };

  static bool is_bit_set_(const uint8_t *bm, uint16_t idx) {
    return (bm[idx >> 3] & (1U << (idx & 7))) != 0;
  }
  static void set_bit_(uint8_t *bm, uint16_t idx) {
    bm[idx >> 3] |= static_cast<uint8_t>(1U << (idx & 7));
  }

  bool preflight_(const char *admin_code, char *err, size_t err_sz) {
    if (prog_.running) {
      snprintf(err, err_sz, "Another operation is already running.");
      return false;
    }
    if (!valid_admin_code(admin_code)) {
      snprintf(err, err_sz, "Administrator password must be exactly 4 digits (0-9).");
      return false;
    }
    if (bus_ == nullptr) {
      snprintf(err, err_sz, "Bus driver not initialized.");
      return false;
    }
    BusSnapshot snap = bus_->snapshot();
    if (!snap.connected) {
      snprintf(err, err_sz, "8-zone alarm panel not detected on bus (check D1/D2/GND wiring).");
      return false;
    }
    if (snap.detected_bits != BUS_FRAME_BITS_8ZONE) {
      snprintf(err, err_sz, "Expected 24-bit 8-zone panel (detected %u-bit frames).", snap.detected_bits);
      return false;
    }
    return true;
  }

  void init_job_(JobType job, const char *admin_code, uint16_t total) {
    prog_ = ProgProgress{};
    prog_.job = job;
    prog_.running = true;
    prog_.total_items = total;
    prog_.table_rev = ++rev_counter_;
    memcpy(admin_code_, admin_code, 4);
    admin_code_[4] = '\0';

    next_idx_ = (job == JOB_PROBE_READ || job == JOB_PROBE_WRITE) ? probe_idx_ : 0;
    first_loc_ = true;
    exit_only_ = false;

    // Queue: <d0> <d1> <d2> <d3> # #
    seq_len_ = 0;
    for (int i = 0; i < 4; i++) {
      seq_[seq_len_++] = char_to_single_key(admin_code_[i]);
    }
    seq_[seq_len_++] = KEY_HASH;
    seq_[seq_len_++] = KEY_HASH;
    start_seq_(cfg.settle_ms + 150U);
    state_ = ST_ENTER_WAIT;
  }

  void start_exit_only_() {
    exit_only_ = true;
    begin_exit_prog_();
  }

  void start_seq_(uint16_t settle_ms) {
    seq_pos_ = 0;
    waiting_settle_ = true;
    settle_wait_ms_ = settle_ms;
    last_key_ms_ = millis() - cfg.key_gap_ms; // Send first key immediately
  }

  void queue_goto_addr_(uint16_t addr, bool send_star_first) {
    seq_len_ = 0;
    if (send_star_first) {
      seq_[seq_len_++] = KEY_STAR;
    }
    char abuf[8];
    snprintf(abuf, sizeof(abuf), "%u", addr);
    for (const char *p = abuf; *p != '\0'; p++) {
      seq_[seq_len_++] = char_to_single_key(*p);
    }
    seq_[seq_len_++] = KEY_HASH;
    start_seq_(cfg.settle_ms);
  }

  void on_enter_settled_(const BusSnapshot &snap) {
    if (cfg.verify_prog_mode) {
      bool s1_solid = ((snap.solid_status & MASK_ZONE_A_S1) != 0) &&
                      ((snap.blinking_status & MASK_ZONE_A_S1) == 0);
      if (!s1_solid) {
        fail_job_("Failed to enter Programming Mode (wrong admin password or panel armed).");
        return;
      }
    }
    state_ = ST_NEXT_LOC;
  }

  void advance_to_next_loc_() {
    bool is_probe = (prog_.job == JOB_PROBE_READ || prog_.job == JOB_PROBE_WRITE);
    if (is_probe && !first_loc_) {
      begin_exit_prog_();
      return;
    }

    while (next_idx_ < Z8020_LOC_COUNT) {
      uint16_t idx = next_idx_++;
      cur_loc_ = get_loc_def(idx);
      cur_idx_ = idx;

      bool is_write = (prog_.job == JOB_WRITE_DEFAULTS || prog_.job == JOB_WRITE_CSV || prog_.job == JOB_PROBE_WRITE);
      if (is_write) {
        if (!is_bit_set_(write_mask_, idx)) {
          continue;
        }
        if (cur_loc_.addr == Z8020_INSTALLER_ADDR && cfg.preserve_installer_code && prog_.job != JOB_PROBE_WRITE) {
          row_state_[idx] = ROW_SKIPPED;
          prog_.count_skipped++;
          prog_.completed_items++;
          prog_.table_rev = ++rev_counter_;
          continue;
        }
      }

      // Begin processing this location
      prog_.current_idx = idx;
      prog_.current_addr = cur_loc_.addr;
      prog_.current_digit = 0;
      prog_.current_digits_total = cur_loc_.length;
      row_state_[idx] = ROW_WORKING;
      prog_.table_rev = ++rev_counter_;

      char name_tmp[48];
      strncpy_P(name_tmp, cur_loc_.name, sizeof(name_tmp) - 1);
      name_tmp[sizeof(name_tmp) - 1] = '\0';
      snprintf(prog_.message, sizeof(prog_.message), "%s addr %u (%s)...",
               is_write ? "Writing" : "Reading", cur_loc_.addr, name_tmp);

      digit_idx_ = 0;
      consec_erased_ = 0;
      loc_modified_ = false;
      led_retry_ = 0;

      // For Loc 0 (phone list), determine max digits to walk during write
      write_limit_ = cur_loc_.length;
      if (is_write && cur_loc_.addr == 0 && cfg.fast_phone_list) {
        int last_nz = -1;
        for (int k = 0; k < cur_loc_.length; k++) {
          if (target_buf_[cur_loc_.offset + k] != 0x00) last_nz = k;
        }
        // Walk through last non-zero digit + 2 trailing eraser slots (capped at 64)
        write_limit_ = static_cast<uint8_t>((last_nz + 3 < cur_loc_.length) ? (last_nz + 3) : cur_loc_.length);
      }

      queue_goto_addr_(cur_loc_.addr, !first_loc_);
      first_loc_ = false;
      state_ = ST_GOTO_WAIT;
      return;
    }

    // All locations finished!
    begin_exit_prog_();
  }

  void on_goto_settled_(const BusSnapshot &snap) {
    if (cfg.verify_prog_mode) {
      bool s1_blink = (snap.blinking_status & MASK_ZONE_A_S1) != 0;
      if (!s1_blink) {
        // Retry once by sending * then addr #
        if (led_retry_ == 0) {
          led_retry_ = 1;
          queue_goto_addr_(cur_loc_.addr, true);
          return;
        }
        row_state_[cur_idx_] = ROW_ERROR;
        prog_.count_errors++;
        prog_.completed_items++;
        prog_.table_rev = ++rev_counter_;
        if (prog_.job == JOB_PROBE_READ || prog_.job == JOB_PROBE_WRITE) {
          snprintf(prog_.probe_result, sizeof(prog_.probe_result),
                   "ERROR: Panel did not enter Data Mode for addr %u (status 0x%04x)",
                   cur_loc_.addr, snap.raw_status);
        }
        state_ = ST_NEXT_LOC;
        return;
      }
    }

    bool is_write = (prog_.job == JOB_WRITE_DEFAULTS || prog_.job == JOB_WRITE_CSV || prog_.job == JOB_PROBE_WRITE);
    if (!is_write) {
      // Read mode: capture LEDs immediately (we are already on digit 0 or LED mask!)
      on_read_digit_settled_(snap);
    } else if (cur_loc_.type == LOC_LED) {
      on_write_led_step_(snap);
    } else {
      on_write_digit_check_(snap);
    }
  }

  void on_read_digit_settled_(const BusSnapshot &snap) {
    uint8_t zones = extract_zone_leds(snap.solid_status | snap.blinking_status);
    raw_leds_buf_[cur_loc_.offset + digit_idx_] = zones;

    if (cur_loc_.type == LOC_LED) {
      current_buf_[cur_loc_.offset] = static_cast<uint8_t>(zones & cur_loc_.valid_mask);
      row_state_[cur_idx_] = ROW_READ;
      prog_.count_read++;
      prog_.completed_items++;
      has_read_data_ = true;
      prog_.table_rev = ++rev_counter_;

      if (prog_.job == JOB_PROBE_READ) {
        char val_s[16];
        format_loc_value(cur_loc_, current_buf_, val_s, sizeof(val_s));
        snprintf(prog_.probe_result, sizeof(prog_.probe_result),
                 "Addr %u (LED): value='%s' raw_leds=0x%02x bus=0x%04x",
                 cur_loc_.addr, val_s, zones, snap.raw_status);
      }
      state_ = ST_NEXT_LOC;
      return;
    }

    // LOC_HEX: lower 4 Zone LEDs (Z1=1, Z2=2, Z3=4, Z4=8) encode nibble 0x0..0xF
    uint8_t nib = static_cast<uint8_t>(zones & 0x0FU);
    current_buf_[cur_loc_.offset + digit_idx_] = nib;
    digit_idx_++;
    prog_.current_digit = digit_idx_;

    // Fast phone list shortcut: 2 consecutive erased digits stops scanning remaining 64 slots
    if (cur_loc_.addr == 0 && cfg.fast_phone_list) {
      if (nib == 0x00) {
        consec_erased_++;
        if (consec_erased_ >= 2) {
          for (uint8_t k = digit_idx_; k < cur_loc_.length; k++) {
            current_buf_[cur_loc_.offset + k] = 0x00;
            raw_leds_buf_[cur_loc_.offset + k] = 0x00;
          }
          digit_idx_ = cur_loc_.length;
        }
      } else {
        consec_erased_ = 0;
      }
    }

    if (digit_idx_ < cur_loc_.length) {
      // Advance to next digit within this location without modifying it
      seq_len_ = 1;
      seq_[0] = KEY_HASH;
      start_seq_(cfg.settle_ms);
      state_ = ST_READ_DIGIT_WAIT;
      return;
    }

    // Completed all digits of this location
    row_state_[cur_idx_] = ROW_READ;
    prog_.count_read++;
    prog_.completed_items++;
    has_read_data_ = true;
    prog_.table_rev = ++rev_counter_;

    if (prog_.job == JOB_PROBE_READ) {
      char val_s[72];
      format_loc_value(cur_loc_, current_buf_, val_s, sizeof(val_s));
      snprintf(prog_.probe_result, sizeof(prog_.probe_result),
               "Addr %u (HEX x%u): value='%s' first_raw=0x%02x",
               cur_loc_.addr, cur_loc_.length, val_s, raw_leds_buf_[cur_loc_.offset]);
    }
    state_ = ST_NEXT_LOC;
  }

  void on_write_digit_check_(const BusSnapshot &snap) {
    uint8_t zones = extract_zone_leds(snap.solid_status | snap.blinking_status);
    uint8_t cur_nib = static_cast<uint8_t>(zones & 0x0FU);
    uint8_t tgt_nib = static_cast<uint8_t>(target_buf_[cur_loc_.offset + digit_idx_] & 0x0FU);

    // Record current observed digit into current_buf_ too
    current_buf_[cur_loc_.offset + digit_idx_] = cur_nib;
    raw_leds_buf_[cur_loc_.offset + digit_idx_] = zones;

    uint8_t key_to_send;
    if (cur_nib == tgt_nib) {
      // Already matches — press # to skip without EEPROM wear
      key_to_send = KEY_HASH;
    } else {
      key_to_send = nibble_to_key(tgt_nib, cfg.combos);
      loc_modified_ = true;
      current_buf_[cur_loc_.offset + digit_idx_] = tgt_nib;
    }

    digit_idx_++;
    prog_.current_digit = digit_idx_;

    // Fast phone list write: if we hit an already-erased slot past target end, stop early
    if (cur_loc_.addr == 0 && cfg.fast_phone_list && digit_idx_ >= write_limit_ && cur_nib == 0x00 && tgt_nib == 0x00) {
      write_limit_ = digit_idx_;
      digit_idx_ = cur_loc_.length;
    }

    if (digit_idx_ < cur_loc_.length) {
      seq_len_ = 1;
      seq_[0] = key_to_send;
      start_seq_(cfg.settle_ms);
      state_ = ST_WRITE_DIGIT_CHECK;
      return;
    }

    // Last digit of this location
    if (key_to_send != KEY_HASH || loc_modified_) {
      // Send final digit (if modified), then optionally verify via readback
      seq_len_ = 1;
      seq_[0] = key_to_send;
      start_seq_(cfg.settle_ms);
      if (loc_modified_ && cfg.verify_writes) {
        verify_digit_idx_ = 0;
        verify_ok_ = true;
        // Wait for last key to finish, then re-jump to cur_loc_.addr
        state_ = ST_VERIFY_GOTO_WAIT;
        need_verify_jump_ = true;
      } else {
        finish_write_loc_(loc_modified_ ? ROW_WRITTEN : ROW_UNCHANGED);
        state_ = ST_NEXT_LOC;
      }
    } else {
      finish_write_loc_(ROW_UNCHANGED);
      state_ = ST_NEXT_LOC;
    }
  }

  void on_write_led_step_(const BusSnapshot &snap) {
    uint8_t zones = extract_zone_leds(snap.solid_status | snap.blinking_status);
    uint8_t cur_mask = static_cast<uint8_t>(zones & cur_loc_.valid_mask);
    uint8_t tgt_mask = static_cast<uint8_t>(target_buf_[cur_loc_.offset] & cur_loc_.valid_mask);
    uint8_t diff = static_cast<uint8_t>(cur_mask ^ tgt_mask);

    current_buf_[cur_loc_.offset] = cur_mask;
    raw_leds_buf_[cur_loc_.offset] = zones;

    if (diff == 0) {
      if (!loc_modified_) {
        finish_write_loc_(ROW_UNCHANGED);
      } else {
        finish_write_loc_(cfg.verify_writes ? ROW_VERIFIED : ROW_WRITTEN);
      }
      state_ = ST_NEXT_LOC;
      return;
    }

    if (led_retry_ >= 2) {
      // Prevent infinite toggle loop if a bit won't stick
      finish_write_loc_(ROW_ERROR);
      state_ = ST_NEXT_LOC;
      return;
    }

    // Toggle all mismatched LEDs in one clean sequence, then re-read to verify!
    seq_len_ = 0;
    for (uint8_t b = 0; b < 8; b++) {
      if ((diff & (1U << b)) != 0) {
        seq_[seq_len_++] = char_to_single_key(static_cast<char>('1' + b));
      }
    }
    loc_modified_ = true;
    led_retry_++;
    start_seq_(cfg.settle_ms);
    state_ = ST_WRITE_LED_STEP;
  }

  void on_verify_goto_settled_(const BusSnapshot &snap) {
    if (need_verify_jump_) {
      need_verify_jump_ = false;
      queue_goto_addr_(cur_loc_.addr, true);
      state_ = ST_VERIFY_GOTO_WAIT;
      return;
    }
    // Now sitting on digit 0 of cur_loc_.addr in Data Mode
    on_verify_digit_settled_(snap);
  }

  void on_verify_digit_settled_(const BusSnapshot &snap) {
    uint8_t zones = extract_zone_leds(snap.solid_status | snap.blinking_status);
    uint8_t got_nib = static_cast<uint8_t>(zones & 0x0FU);
    uint8_t exp_nib = static_cast<uint8_t>(target_buf_[cur_loc_.offset + verify_digit_idx_] & 0x0FU);
    current_buf_[cur_loc_.offset + verify_digit_idx_] = got_nib;
    raw_leds_buf_[cur_loc_.offset + verify_digit_idx_] = zones;

    if (got_nib != exp_nib) {
      verify_ok_ = false;
    }
    verify_digit_idx_++;

    uint8_t limit = (cur_loc_.addr == 0 && cfg.fast_phone_list) ? write_limit_ : cur_loc_.length;
    if (verify_digit_idx_ < limit) {
      seq_len_ = 1;
      seq_[0] = KEY_HASH;
      start_seq_(cfg.settle_ms);
      state_ = ST_VERIFY_DIGIT_WAIT;
      return;
    }

    finish_write_loc_(verify_ok_ ? ROW_VERIFIED : ROW_ERROR);
    state_ = ST_NEXT_LOC;
  }

  void finish_write_loc_(RowState st) {
    row_state_[cur_idx_] = st;
    prog_.completed_items++;
    prog_.table_rev = ++rev_counter_;
    switch (st) {
      case ROW_UNCHANGED: prog_.count_unchanged++; break;
      case ROW_WRITTEN:   prog_.count_written++;   break;
      case ROW_VERIFIED:  prog_.count_written++; prog_.count_verified++; break;
      case ROW_ERROR:     prog_.count_errors++;    break;
      default: break;
    }
    if (prog_.job == JOB_PROBE_WRITE) {
      char got_s[72];
      format_loc_value(cur_loc_, current_buf_, got_s, sizeof(got_s));
      snprintf(prog_.probe_result, sizeof(prog_.probe_result),
               "Addr %u write %s -> readback='%s'",
               cur_loc_.addr,
               (st == ROW_VERIFIED) ? "VERIFIED" :
               (st == ROW_UNCHANGED) ? "UNCHANGED" :
               (st == ROW_WRITTEN) ? "WRITTEN" : "VERIFY ERROR",
               got_s);
    }
  }

  void begin_exit_prog_() {
    // 1st * exits Data Mode -> Address Mode; 2nd & 3rd * exit Programming Mode -> Standby
    // (If already in Address Mode, the 3rd * in Standby is a harmless no-op)
    seq_len_ = 3;
    seq_[0] = KEY_STAR;
    seq_[1] = KEY_STAR;
    seq_[2] = KEY_STAR;
    start_seq_(cfg.settle_ms);
    state_ = ST_EXIT_WAIT;
  }

  void on_exit_settled_(const BusSnapshot &) {
    state_ = ST_IDLE;
    if (exit_only_) {
      exit_only_ = false;
      snprintf(prog_.message, sizeof(prog_.message), "Sent * * (exit programming mode)");
      return;
    }
    prog_.running = false;
    prog_.done = true;
    prog_.table_rev = ++rev_counter_;
    if (prog_.aborted) {
      snprintf(prog_.message, sizeof(prog_.message),
               "Aborted cleanly (completed %u/%u).", prog_.completed_items, prog_.total_items);
    } else if (prog_.job == JOB_READ_ALL) {
      snprintf(prog_.message, sizeof(prog_.message),
               "Read complete: %u settings read (%u errors). Ready to download CSV.",
               prog_.count_read, prog_.count_errors);
    } else if (prog_.job == JOB_PROBE_READ || prog_.job == JOB_PROBE_WRITE) {
      snprintf(prog_.message, sizeof(prog_.message), "%s", prog_.probe_result);
    } else {
      snprintf(prog_.message, sizeof(prog_.message),
               "Write complete: %u written (%u verified), %u unchanged, %u skipped, %u errors.",
               prog_.count_written, prog_.count_verified, prog_.count_unchanged,
               prog_.count_skipped, prog_.count_errors);
    }
  }

  void fail_job_(const char *reason) {
    prog_.has_error = true;
    prog_.running = false;
    prog_.done = true;
    snprintf(prog_.message, sizeof(prog_.message), "ERROR: %s", reason);
    prog_.table_rev = ++rev_counter_;
    if (bus_ != nullptr) {
      bus_->cancel_tx();
    }
    state_ = ST_IDLE;
  }

  Micron8zBus *bus_ = nullptr;
  State state_ = ST_IDLE;
  ProgProgress prog_{};
  uint32_t rev_counter_ = 0;

  char admin_code_[5]{};
  uint16_t next_idx_ = 0;
  uint16_t cur_idx_ = 0;
  uint16_t probe_idx_ = 0;
  LocDef cur_loc_{};
  bool first_loc_ = true;
  bool exit_only_ = false;

  uint8_t digit_idx_ = 0;
  uint8_t write_limit_ = 0;
  uint8_t consec_erased_ = 0;
  bool loc_modified_ = false;
  uint8_t led_retry_ = 0;
  bool need_verify_jump_ = false;
  uint8_t verify_digit_idx_ = 0;
  bool verify_ok_ = true;

  uint8_t seq_[16]{};
  uint8_t seq_len_ = 0;
  uint8_t seq_pos_ = 0;
  uint32_t last_key_ms_ = 0;
  bool waiting_settle_ = false;
  uint16_t settle_wait_ms_ = 380;
  uint32_t settle_start_ms_ = 0;
  uint32_t settle_start_frames_ = 0;

  // Compact static RAM buffers (~1.4 KB total!)
  uint8_t current_buf_[Z8020_BUF_SIZE]{};
  uint8_t raw_leds_buf_[Z8020_BUF_SIZE]{};
  uint8_t target_buf_[Z8020_BUF_SIZE]{};
  uint8_t upload_buf_[Z8020_BUF_SIZE]{};
  uint8_t upload_present_[(Z8020_LOC_COUNT + 7) / 8]{};
  uint8_t write_mask_[(Z8020_LOC_COUNT + 7) / 8]{};
  uint8_t row_state_[Z8020_LOC_COUNT]{};

  uint16_t upload_row_count_ = 0;
  CsvParseResult upload_parse_res_{};
  uint16_t upload_line_num_ = 0;
  bool has_read_data_ = false;
};

}  // namespace micron8z
