#pragma once

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>

#include "micron_bus.h"
#include "z8020_map.h"
#include "z16040_map.h"

// ============================================================================
// Non-blocking State Machine for Micron 8-Zone (Z8020C) & 16-Zone (Z16040C)
// ============================================================================
// Auto-detects 24-bit (8-zone Z8020C) vs 40-bit (16-zone Z16040C) panels on
// the bus and dispatches the exact panel-specific programming & user protocols:
//
//   8-Zone (Z8020C, 24-bit):
//     - Enter Prog:  <4-digit Installer> # #   -> S1 solid ON
//     - Select Loc:  [*] <addr> #              -> S1 blinking (Data Mode)
//     - Read/Write:  Z1..Z8 LEDs (or Z1..Z4 nibbles), 1+3 erase, # advance, * * * exit
//     - Utilities:   80# history, 89# faults, [Hold-6] clock, [Hold-7] auto-arm,
//                    [Hold-0] abort comms, 7#/71#/72#/1#/2#/81#/82#/91#/92#/99#
//
//   16-Zone (Z16040C, 40-bit, 12-bit keypad TX with DIP/partition mask):
//     - Enter Prog:  <2..8-digit Installer> #  -> AC OFF (b21=0), Fault OFF (b19=0)
//     - Select Loc:  [*] <addr> #              -> AC OFF (b21=0), Fault ON  (b19=1)
//     - Read LED:    Z1..Z8 LEDs, exit with *
//     - Write LED:   Toggle 1..8, save & return to Address Mode with #
//     - Read HEX:    Z1..Z4 binary (0..F), step multi-digit with # until b19=0 or len
//     - Write HEX:   Enter digits (0..9, *+0..*+5) + # (or [Hold-0] + # to erase)
//     - Exit Prog:   * * *
//     - Utilities:   *80 history (16 zones), *81 tamper (16 zones), *83 faults (8 LEDs),
//                    *50 clock, *51 auto-arm, *52 auto-disarm, *59 abort comms,
//                    *77 smoke reset, *71..*74 chime, 1#..4#/9# quick arm,
//                    *91..*94 delayed night, *96..*99 instant night, *00 answer
// ============================================================================

namespace micron8z {

enum JobType : uint8_t {
  JOB_NONE           = 0,
  JOB_READ_ALL       = 1,
  JOB_WRITE_DEFAULTS = 2,
  JOB_WRITE_CSV      = 3,
  JOB_PROBE_READ     = 4,
  JOB_PROBE_WRITE    = 5,
  JOB_READ_HISTORY   = 6,
  JOB_READ_FAULTS    = 7,
  JOB_USER_SEQ       = 8,
  JOB_READ_TAMPER    = 9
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
  uint16_t key_gap_ms      = 260;  // Quiet gap between keys (ms; 16-zone auto-clamps >=340ms)
  uint16_t settle_ms       = 380;  // Wait after last key before sampling panel LEDs (ms)
  uint8_t  settle_frames   = 4;    // Minimum filtered frames after TX completion (8-zone)
  uint8_t  hold_frames     = 85;   // Frames to hold key (8z ~2.7s for Hold-6/7/0; 16z ~2.1s for Hold-0 erase)
  bool     verify_prog_mode        = true; // Verify Address/Data Mode status indicators
  bool     verify_writes           = true; // Read back modified locations after writing
  bool     preserve_installer_code = true; // Skip Installer Code (Loc 160 / Loc 300) on bulk writes
  bool     fast_phone_list         = true; // 8-zone Loc 0: stop after 2 consecutive erased digits
  bool     disable_dialer_361      = true; // Disable dialer on factory defaults (8z: erase 361; 16z: 18=0 & erase 40/46)
  bool     allow_410_lockout       = false;// Allow factory-reset lockout bit change (8z: clear 410 LED3; 16z: set 661 LED4)
  KeyComboConfig combos{};
};

struct ProgProgress {
  JobType  job                 = JOB_NONE;
  bool     running             = false;
  bool     done                = false;
  bool     aborted             = false;
  bool     has_error           = false;
  uint16_t current_idx         = 0;
  uint16_t completed_items     = 0;
  uint16_t total_items         = 0;
  uint16_t current_addr        = 0;
  uint8_t  current_digit       = 0;
  uint8_t  current_digits_total = 0;
  uint16_t count_read          = 0;
  uint16_t count_written       = 0;
  uint16_t count_unchanged     = 0;
  uint16_t count_verified      = 0;
  uint16_t count_skipped       = 0;
  uint16_t count_errors        = 0;
  uint32_t table_rev           = 0;
  char     message[128]        = "Idle";
  char     probe_result[128]   = "";
};

class Z8020Programmer {
 public:
  static const uint8_t MAX_HISTORY_EVENTS = 128;

  void begin(Micron8zBus *bus) {
    bus_ = bus;
    active_panel_ = PANEL_8ZONE;
    manual_panel_ = PANEL_8ZONE;
    reset_all_tables_();
  }

  // Sync active_panel_ with detected bus (or manual_panel_ when disconnected & idle)
  void sync_panel_type() {
    if (bus_ == nullptr || prog_.running) return;
    BusSnapshot snap = bus_->snapshot();
    PanelType target = manual_panel_;
    if (snap.connected && snap.detected_bits == BUS_FRAME_BITS_16ZONE) {
      target = PANEL_16ZONE;
    } else if (snap.connected && snap.detected_bits == BUS_FRAME_BITS_8ZONE) {
      target = PANEL_8ZONE;
    }
    if (target != active_panel_) {
      active_panel_ = target;
      reset_all_tables_();
    }
  }

  void set_manual_panel(PanelType pt) {
    manual_panel_ = pt;
    sync_panel_type();
  }

  PanelType active_panel() const { return active_panel_; }
  bool is_16zone() const { return active_panel_ == PANEL_16ZONE; }
  uint16_t loc_count() const { return get_loc_count(active_panel_); }
  uint16_t buf_size() const { return get_buf_size(active_panel_); }

  static bool valid_admin_code(const char *code, PanelType pt = PANEL_8ZONE) {
    if (code == nullptr) return false;
    size_t n = strlen(code);
    size_t min_len = (pt == PANEL_16ZONE) ? 2 : 4;
    size_t max_len = (pt == PANEL_16ZONE) ? 8 : 4;
    if (n < min_len || n > max_len) return false;
    for (size_t i = 0; i < n; i++) {
      if (!isdigit(static_cast<unsigned char>(code[i]))) return false;
    }
    return true;
  }

  static bool valid_user_code(const char *code, PanelType pt = PANEL_8ZONE) {
    if (code == nullptr) return false;
    size_t n = strlen(code);
    size_t max_len = (pt == PANEL_16ZONE) ? 8 : 4;
    if (n < 2 || n > max_len) return false;
    for (size_t i = 0; i < n; i++) {
      if (!isdigit(static_cast<unsigned char>(code[i]))) return false;
    }
    return true;
  }

  static bool valid_hhmm(const char *hhmm, bool allow_disable) {
    if (hhmm == nullptr || strlen(hhmm) != 4) return false;
    for (int i = 0; i < 4; i++) {
      if (!isdigit(static_cast<unsigned char>(hhmm[i]))) return false;
    }
    if (allow_disable && (strcmp(hhmm, "9999") == 0 || strcmp(hhmm, "2500") == 0)) {
      return true;
    }
    int hh = (hhmm[0] - '0') * 10 + (hhmm[1] - '0');
    int mm = (hhmm[2] - '0') * 10 + (hhmm[3] - '0');
    return (hh >= 0 && hh <= 23 && mm >= 0 && mm <= 59);
  }

  // ---- Installer Programming Operations ----

  bool start_read_all(const char *admin_code, char *err, size_t err_sz) {
    if (!preflight_(admin_code, err, err_sz)) return false;

    uint16_t nloc = loc_count();
    memset(current_buf_, VAL_UNREAD, sizeof(current_buf_));
    memset(raw_leds_buf_, 0x00, sizeof(raw_leds_buf_));
    memset(row_state_, ROW_IDLE, sizeof(row_state_));
    has_read_data_ = false;

    init_job_(JOB_READ_ALL, admin_code, nloc);
    snprintf(prog_.message, sizeof(prog_.message),
             "Entering %s programming mode to read %u settings...",
             is_16zone() ? "16-zone" : "8-zone", nloc);
    return true;
  }

  // Write factory defaults (from_csv=false) or defaults overridden by uploaded CSV (from_csv=true)
  bool start_write_defaults(const char *admin_code, bool from_csv, bool fill_missing_with_builtin,
                            char *err, size_t err_sz) {
    if (!preflight_(admin_code, err, err_sz)) return false;

    if (from_csv && upload_row_count_ == 0) {
      snprintf(err, err_sz, "No CSV uploaded yet. Upload a CSV file first.");
      return false;
    }

    uint16_t nloc = loc_count();
    load_factory_defaults_panel(active_panel_, target_buf_);
    memset(write_mask_, 0x00, sizeof(write_mask_));

    // Optional dialer disable on factory defaults
    if (cfg.disable_dialer_361) {
      if (active_panel_ == PANEL_8ZONE) {
        int16_t idx361 = find_loc_by_addr_panel(PANEL_8ZONE, 361);
        if (idx361 >= 0) {
          LocDef l361 = get_loc_def_panel(PANEL_8ZONE, static_cast<uint16_t>(idx361));
          target_buf_[l361.offset] = 0x00;
        }
      } else {
        // 16-zone: Loc 18 = 0 (no reporting), erase Loc 40 (Phone 1 attempts) & Loc 46 (dial cycles)
        const uint16_t erase_addrs[2] = {40, 46};
        for (uint16_t a : erase_addrs) {
          int16_t idx = find_loc_by_addr_panel(PANEL_16ZONE, a);
          if (idx >= 0) {
            LocDef l = get_loc_def_panel(PANEL_16ZONE, static_cast<uint16_t>(idx));
            target_buf_[l.offset] = VAL16_ERASED;
          }
        }
      }
    }

    uint16_t total = 0;
    for (uint16_t i = 0; i < nloc; i++) {
      LocDef loc = get_loc_def_panel(active_panel_, i);
      if (from_csv && is_bit_set_(upload_present_, i)) {
        memcpy(&target_buf_[loc.offset], &upload_buf_[loc.offset], loc.length);
        set_bit_(write_mask_, i);
        total++;
      } else if (!from_csv || fill_missing_with_builtin) {
        set_bit_(write_mask_, i);
        total++;
      }
    }

    apply_lockout_guard_();

    memset(row_state_, ROW_IDLE, sizeof(row_state_));
    init_job_(from_csv ? JOB_WRITE_CSV : JOB_WRITE_DEFAULTS, admin_code, total);
    snprintf(prog_.message, sizeof(prog_.message),
             from_csv ? "Entering %s programming mode to write CSV settings (%u locs)..."
                      : "Entering %s programming mode to write factory defaults (%u locs)...",
             is_16zone() ? "16-zone" : "8-zone", total);
    return true;
  }

  bool start_write_csv(const char *admin_code, bool fill_missing_with_defaults,
                       char *err, size_t err_sz) {
    return start_write_defaults(admin_code, true, fill_missing_with_defaults, err, err_sz);
  }

  bool start_probe_read(const char *admin_code, uint16_t addr, char *err, size_t err_sz) {
    if (!preflight_(admin_code, err, err_sz)) return false;
    int16_t idx = find_loc_by_addr_panel(active_panel_, addr);
    if (idx < 0) {
      snprintf(err, err_sz, "Address %u is not a valid %s programming location.",
               addr, is_16zone() ? "Z16040C" : "Z8020C");
      return false;
    }
    probe_idx_ = static_cast<uint16_t>(idx);
    init_job_(JOB_PROBE_READ, admin_code, 1);
    snprintf(prog_.message, sizeof(prog_.message), "Probing read of address %u...", addr);
    return true;
  }

  bool start_probe_write(const char *admin_code, uint16_t addr, const char *val_str,
                         char *err, size_t err_sz) {
    if (!preflight_(admin_code, err, err_sz)) return false;
    int16_t idx = find_loc_by_addr_panel(active_panel_, addr);
    if (idx < 0) {
      snprintf(err, err_sz, "Address %u is not a valid %s programming location.",
               addr, is_16zone() ? "Z16040C" : "Z8020C");
      return false;
    }
    LocDef loc = get_loc_def_panel(active_panel_, static_cast<uint16_t>(idx));
    if (!parse_loc_value_panel(active_panel_, loc, val_str, target_buf_)) {
      snprintf(err, err_sz, "Invalid value '%s' for address %u.", val_str, addr);
      return false;
    }
    memset(write_mask_, 0x00, sizeof(write_mask_));
    set_bit_(write_mask_, static_cast<uint16_t>(idx));
    apply_lockout_guard_();

    probe_idx_ = static_cast<uint16_t>(idx);
    init_job_(JOB_PROBE_WRITE, admin_code, 1);
    snprintf(prog_.message, sizeof(prog_.message), "Probing write '%s' to address %u...", val_str, addr);
    return true;
  }

  // ---- Non-Programming Panel Utilities ----

  // Read Alarm Event History: 8z = 80# (8 zones), 16z = *80 (16 zones)
  bool start_read_history(uint8_t max_events, bool stop_on_empty, char *err, size_t err_sz) {
    if (!preflight_bus_only_(err, err_sz)) return false;
    if (max_events == 0) max_events = 16;
    if (max_events > MAX_HISTORY_EVENTS) max_events = MAX_HISTORY_EVENTS;

    memset(history_zones_, 0x00, sizeof(history_zones_));
    history_count_ = 0;
    history_max_ = max_events;
    history_stop_empty_ = stop_on_empty;
    history_empty_run_ = 0;
    history_rev_++;

    init_user_job_(JOB_READ_HISTORY, max_events);
    seq_len_ = 0;
    if (is_16zone()) {
      snprintf(prog_.message, sizeof(prog_.message), "Reading 16-zone alarm event history (*80)...");
      push_seq_key_(KEY_STAR, key_repeat_());
      push_seq_key_(KEY_8, key_repeat_());
      push_seq_key_(KEY_0, key_repeat_());
      start_seq_custom_(recall_settle_ms_(), true);
    } else {
      snprintf(prog_.message, sizeof(prog_.message), "Reading alarm event history (80#)...");
      push_seq_key_(KEY_8, key_repeat_());
      push_seq_key_(KEY_0, key_repeat_());
      push_seq_key_(KEY_HASH, key_repeat_());
      start_seq_custom_(cfg.settle_ms + 160U, false);
    }
    state_ = ST_HISTORY_WAIT;
    return true;
  }

  // Read Zone Tamper Recall (16-zone *81 only)
  bool start_read_tamper(char *err, size_t err_sz) {
    if (!preflight_bus_only_(err, err_sz)) return false;
    if (!is_16zone()) {
      snprintf(err, err_sz, "Zone Tamper Recall (*81) is only available on 16-zone (Z16040C) panels.");
      return false;
    }
    init_user_job_(JOB_READ_TAMPER, 1);
    snprintf(prog_.message, sizeof(prog_.message), "Reading 16-zone tamper history (*81)...");
    seq_len_ = 0;
    push_seq_key_(KEY_STAR, key_repeat_());
    push_seq_key_(KEY_8, key_repeat_());
    push_seq_key_(KEY_1, key_repeat_());
    start_seq_custom_(recall_settle_ms_(), true);
    state_ = ST_TAMPER_WAIT;
    return true;
  }

  // Read System Faults: 8z = 89# (LEDs 1..7), 16z = *83 (LEDs 1..8)
  bool start_read_faults(char *err, size_t err_sz) {
    if (!preflight_bus_only_(err, err_sz)) return false;

    init_user_job_(JOB_READ_FAULTS, 1);
    seq_len_ = 0;
    if (is_16zone()) {
      snprintf(prog_.message, sizeof(prog_.message), "Reading 16-zone system faults (*83)...");
      push_seq_key_(KEY_STAR, key_repeat_());
      push_seq_key_(KEY_8, key_repeat_());
      push_seq_key_(KEY_3, key_repeat_());
      start_seq_custom_(recall_settle_ms_(), true);
    } else {
      snprintf(prog_.message, sizeof(prog_.message), "Reading system faults (89#)...");
      push_seq_key_(KEY_8, key_repeat_());
      push_seq_key_(KEY_9, key_repeat_());
      push_seq_key_(KEY_HASH, key_repeat_());
      start_seq_custom_(cfg.settle_ms + 180U, false);
    }
    state_ = ST_FAULTS_WAIT;
    return true;
  }

  // Set Panel Clock: 8z = [Hold-6] <Master> # <HHMM> #, 16z = *50 <Master> # <HHMM> #
  bool start_set_clock(const char *master_code, const char *hhmm, char *err, size_t err_sz) {
    if (!preflight_bus_only_(err, err_sz)) return false;
    if (!valid_user_code(master_code, active_panel_)) {
      snprintf(err, err_sz, "Master User Code must be 2 to %u digits (0-9).", is_16zone() ? 8U : 4U);
      return false;
    }
    if (!valid_hhmm(hhmm, false)) {
      snprintf(err, err_sz, "Time must be valid 24-hour HHMM (0000-2359).");
      return false;
    }
    if (is_16zone()) {
      return start_star_time_cmd_('5', '0', master_code, hhmm, "Set Panel Clock (*50)");
    }
    return start_hold_time_cmd_(KEY_6, master_code, hhmm, "Set Panel Clock");
  }

  // Set Auto-Arm Time: 8z = [Hold-7] <Master> # <HHMM> #, 16z = *51 <Master> # <HHMM> #
  bool start_set_auto_arm(const char *master_code, const char *hhmm, char *err, size_t err_sz) {
    if (!preflight_bus_only_(err, err_sz)) return false;
    if (!valid_user_code(master_code, active_panel_)) {
      snprintf(err, err_sz, "Master User Code must be 2 to %u digits (0-9).", is_16zone() ? 8U : 4U);
      return false;
    }
    if (!valid_hhmm(hhmm, true)) {
      snprintf(err, err_sz, "Auto-Arm time must be HHMM (0000-2359) or 9999 to disable.");
      return false;
    }
    if (is_16zone()) {
      return start_star_time_cmd_('5', '1', master_code, hhmm, "Set Auto-Arm Time (*51)");
    }
    return start_hold_time_cmd_(KEY_7, master_code, hhmm, "Set Auto-Arm Time");
  }

  // Set Auto-Disarm Time (16-zone *52 only)
  bool start_set_auto_disarm(const char *master_code, const char *hhmm, char *err, size_t err_sz) {
    if (!preflight_bus_only_(err, err_sz)) return false;
    if (!is_16zone()) {
      snprintf(err, err_sz, "Auto-Disarm Time (*52) is only available on 16-zone (Z16040C) panels.");
      return false;
    }
    if (!valid_user_code(master_code, PANEL_16ZONE)) {
      snprintf(err, err_sz, "Master User Code must be 2 to 8 digits (0-9).");
      return false;
    }
    if (!valid_hhmm(hhmm, true)) {
      snprintf(err, err_sz, "Auto-Disarm time must be HHMM (0000-2359) or 9999 to disable.");
      return false;
    }
    return start_star_time_cmd_('5', '2', master_code, hhmm, "Set Auto-Disarm Time (*52)");
  }

  // Abort Comms: 8z = [Hold-0] <Master> #, 16z = *59 <Master> #
  bool start_abort_comms(const char *master_code, char *err, size_t err_sz) {
    if (!preflight_bus_only_(err, err_sz)) return false;
    if (!valid_user_code(master_code, active_panel_)) {
      snprintf(err, err_sz, "Master User Code must be 2 to %u digits (0-9).", is_16zone() ? 8U : 4U);
      return false;
    }
    init_user_job_(JOB_USER_SEQ, 1);
    seq_len_ = 0;
    if (is_16zone()) {
      snprintf(user_label_, sizeof(user_label_), "Abort Comms (*59 + Master Code #)");
      push_seq_key_(KEY_STAR, key_repeat_());
      push_seq_key_(KEY_5, key_repeat_());
      push_seq_key_(KEY_9, key_repeat_());
    } else {
      snprintf(user_label_, sizeof(user_label_), "Abort Comms ([Hold-0] + Master Code #)");
      push_seq_key_(KEY_0, cfg.hold_frames);
    }
    snprintf(prog_.message, sizeof(prog_.message), "Sending %s...", user_label_);
    for (const char *p = master_code; *p != '\0'; p++) {
      push_seq_key_(char_to_single_key(*p), key_repeat_());
    }
    push_seq_key_(KEY_HASH, key_repeat_());
    start_seq_custom_(cfg.settle_ms, false);
    state_ = ST_USER_SEQ_WAIT;
    return true;
  }

  // Named standby user shortcuts (automatically maps to 8-zone or 16-zone key sequences)
  bool start_user_cmd(const char *cmd_name, const char *user_code, char *err, size_t err_sz) {
    if (!preflight_bus_only_(err, err_sz)) return false;
    if (cmd_name == nullptr || cmd_name[0] == '\0') {
      snprintf(err, err_sz, "Missing command name.");
      return false;
    }

    if (strcmp(cmd_name, "arm_disarm") == 0) {
      if (!valid_user_code(user_code, active_panel_)) {
        snprintf(err, err_sz, "User/Master Code must be 2 to %u digits (0-9).", is_16zone() ? 8U : 4U);
        return false;
      }
      init_user_job_(JOB_USER_SEQ, 1);
      snprintf(user_label_, sizeof(user_label_), "Arm / Disarm (User Code #)");
      snprintf(prog_.message, sizeof(prog_.message), "Sending %s...", user_label_);
      seq_len_ = 0;
      for (const char *p = user_code; *p != '\0'; p++) {
        push_seq_key_(char_to_single_key(*p), key_repeat_());
      }
      push_seq_key_(KEY_HASH, key_repeat_());
      start_seq_custom_(cfg.settle_ms, false);
      state_ = ST_USER_SEQ_WAIT;
      return true;
    }

    const char *keys = nullptr;
    const char *label = nullptr;
    if (is_16zone()) {
      if      (strcmp(cmd_name, "smoke_reset") == 0)   { keys = "*77"; label = "Smoke Detector Reset (*77)"; }
      else if (strcmp(cmd_name, "answer_call") == 0)   { keys = "*00"; label = "Force Modem Answer (*00)"; }
      else if (strcmp(cmd_name, "chime_a") == 0)       { keys = "*71"; label = "Toggle Chime Area A (*71)"; }
      else if (strcmp(cmd_name, "chime_b") == 0)       { keys = "*72"; label = "Toggle Chime Area B (*72)"; }
      else if (strcmp(cmd_name, "chime_c") == 0)       { keys = "*73"; label = "Toggle Chime Area C (*73)"; }
      else if (strcmp(cmd_name, "chime_d") == 0)       { keys = "*74"; label = "Toggle Chime Area D (*74)"; }
      else if (strcmp(cmd_name, "quick_arm_a") == 0)   { keys = "1#";  label = "Quick Arm Area A (1#)"; }
      else if (strcmp(cmd_name, "quick_arm_b") == 0)   { keys = "2#";  label = "Quick Arm Area B (2#)"; }
      else if (strcmp(cmd_name, "quick_arm_c") == 0)   { keys = "3#";  label = "Quick Arm Area C (3#)"; }
      else if (strcmp(cmd_name, "quick_arm_d") == 0)   { keys = "4#";  label = "Quick Arm Area D (4#)"; }
      else if (strcmp(cmd_name, "quick_arm_all") == 0) { keys = "9#";  label = "Quick Arm All Areas (9#)"; }
      else if (strcmp(cmd_name, "night_del_a") == 0)   { keys = "*91"; label = "Delayed Night Arm Area A (*91)"; }
      else if (strcmp(cmd_name, "night_del_b") == 0)   { keys = "*92"; label = "Delayed Night Arm Area B (*92)"; }
      else if (strcmp(cmd_name, "night_del_c") == 0)   { keys = "*93"; label = "Delayed Night Arm Area C (*93)"; }
      else if (strcmp(cmd_name, "night_del_d") == 0)   { keys = "*94"; label = "Delayed Night Arm Area D (*94)"; }
      else if (strcmp(cmd_name, "night_inst_a") == 0)  { keys = "*96"; label = "Instant Night Arm Area A (*96)"; }
      else if (strcmp(cmd_name, "night_inst_b") == 0)  { keys = "*97"; label = "Instant Night Arm Area B (*97)"; }
      else if (strcmp(cmd_name, "night_inst_c") == 0)  { keys = "*98"; label = "Instant Night Arm Area C (*98)"; }
      else if (strcmp(cmd_name, "night_inst_d") == 0)  { keys = "*99"; label = "Instant Night Arm Area D (*99)"; }
    } else {
      if      (strcmp(cmd_name, "smoke_reset") == 0)   { keys = "7#";  label = "Smoke Detector Reset (7#)"; }
      else if (strcmp(cmd_name, "answer_call") == 0)   { keys = "99#"; label = "Force Modem Answer (99#)"; }
      else if (strcmp(cmd_name, "chime_a") == 0)       { keys = "71#"; label = "Toggle Chime Area A (71#)"; }
      else if (strcmp(cmd_name, "chime_b") == 0)       { keys = "72#"; label = "Toggle Chime Area B (72#)"; }
      else if (strcmp(cmd_name, "quick_arm_a") == 0)   { keys = "1#";  label = "Quick Arm Area A (1#)"; }
      else if (strcmp(cmd_name, "quick_arm_b") == 0)   { keys = "2#";  label = "Quick Arm Area B (2#)"; }
      else if (strcmp(cmd_name, "night_inst_a") == 0)  { keys = "81#"; label = "Instant Night Arm Area A (81#)"; }
      else if (strcmp(cmd_name, "night_inst_b") == 0)  { keys = "82#"; label = "Instant Night Arm Area B (82#)"; }
      else if (strcmp(cmd_name, "night_del_a") == 0)   { keys = "91#"; label = "Delayed Night Arm Area A (91#)"; }
      else if (strcmp(cmd_name, "night_del_b") == 0)   { keys = "92#"; label = "Delayed Night Arm Area B (92#)"; }
    }

    if (keys == nullptr) {
      snprintf(err, err_sz, "Command '%s' is not supported on %s panel.",
               cmd_name, is_16zone() ? "16-zone" : "8-zone");
      return false;
    }

    init_user_job_(JOB_USER_SEQ, 1);
    snprintf(user_label_, sizeof(user_label_), "%s", label);
    snprintf(prog_.message, sizeof(prog_.message), "Sending %s...", user_label_);
    seq_len_ = 0;
    for (const char *p = keys; *p != '\0'; p++) {
      push_seq_key_(char_to_single_key(*p), key_repeat_());
    }
    start_seq_custom_(cfg.settle_ms, false);
    state_ = ST_USER_SEQ_WAIT;
    return true;
  }

  void abort() {
    if (!prog_.running) {
      if (bus_ != nullptr) {
        bus_->cancel_tx();
        start_exit_only_();
      }
      return;
    }
    prog_.aborted = true;
    bool is_non_prog = (prog_.job == JOB_READ_HISTORY || prog_.job == JOB_READ_FAULTS ||
                        prog_.job == JOB_READ_TAMPER || prog_.job == JOB_USER_SEQ);
    snprintf(prog_.message, sizeof(prog_.message),
             is_non_prog ? "Aborting — returning to standby (*)..." : "Aborting — exiting programming mode...");
    if (bus_ != nullptr) {
      bus_->cancel_tx();
    }
    if (is_non_prog) {
      begin_exit_recall_();
    } else {
      begin_exit_prog_();
    }
  }

  // ---- Streaming CSV Upload Helpers ----

  void begin_csv_upload() {
    sync_panel_type();
    memset(upload_buf_, is_16zone() ? VAL16_ERASED : 0x00, sizeof(upload_buf_));
    memset(upload_present_, 0x00, sizeof(upload_present_));
    upload_row_count_ = 0;
    upload_parse_res_ = CsvParseResult{};
    upload_line_num_ = 0;
  }

  void feed_csv_line(const char *line) {
    upload_line_num_++;
    bool ignored = false;
    if (parse_csv_line_panel(active_panel_, line, upload_buf_, upload_present_, ignored)) {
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
    uint16_t nloc = loc_count();
    for (uint16_t i = 0; i < nloc; i++) {
      if (is_bit_set_(upload_present_, i)) cnt++;
    }
    upload_row_count_ = cnt;
    prog_.table_rev = ++rev_counter_;
    return upload_parse_res_;
  }

  // ---- Main Non-Blocking Tick ----

  void tick() {
    if (bus_ == nullptr) return;
    bus_->poll();

    if (state_ == ST_IDLE) {
      sync_panel_type();
      return;
    }

    BusSnapshot snap = bus_->snapshot();

    if (!snap.connected && state_ != ST_EXIT_SEND && state_ != ST_EXIT_WAIT) {
      fail_job_("Bus disconnected during operation!");
      return;
    }

    // Step 1: Drain queued key sequence
    if (seq_pos_ < seq_len_) {
      uint32_t now = millis();
      if (snap.tx_busy) {
        last_key_ms_ = now;
        return;
      }
      uint16_t base_gap = key_gap_ms_();
      uint16_t required_gap = (prev_key_rep_ > key_repeat_() && base_gap < 550U) ? 550U : base_gap;
      if ((now - last_key_ms_) >= required_gap) {
        uint8_t rep = seq_rep_[seq_pos_];
        if (rep == 0) rep = key_repeat_();
        if (bus_->send_key(seq_[seq_pos_], rep)) {
          prev_key_rep_ = rep;
          seq_pos_++;
          last_key_ms_ = now;
          if (seq_pos_ == seq_len_) {
            settle_start_ms_ = now;
            settle_start_frames_ = snap.filtered_frames;
            need_reset_blink_after_tx_ = reset_blink_on_settle_;
          }
        }
      }
      return;
    }

    // Step 2: Wait for TX completion + settle window
    if (waiting_settle_) {
      uint32_t now = millis();
      if (snap.tx_busy) {
        settle_start_ms_ = now;
        settle_start_frames_ = snap.filtered_frames;
        return;
      }
      if (need_reset_blink_after_tx_) {
        need_reset_blink_after_tx_ = false;
        bus_->reset_blink_window();
        snap = bus_->snapshot();
        settle_start_ms_ = now;
        settle_start_frames_ = snap.filtered_frames;
        return;
      }
      if ((now - settle_start_ms_) < settle_wait_ms_) return;
      uint8_t min_frames = settle_frames_needed_;
      if ((snap.filtered_frames - settle_start_frames_) < min_frames) {
        if ((now - settle_start_ms_) < (settle_wait_ms_ + 1500U)) return;
      }
      waiting_settle_ = false;
    }

    // Step 3: Advance active state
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
      case ST_16Z_SAVE_WAIT:
        on_16z_save_settled_(snap);
        break;
      case ST_VERIFY_GOTO_WAIT:
        on_verify_goto_settled_(snap);
        break;
      case ST_VERIFY_DIGIT_WAIT:
        on_verify_digit_settled_(snap);
        break;
      case ST_HISTORY_WAIT:
        on_history_step_(snap);
        break;
      case ST_TAMPER_WAIT:
        on_tamper_settled_(snap);
        break;
      case ST_FAULTS_WAIT:
        on_faults_settled_(snap);
        break;
      case ST_USER_SEQ_WAIT:
        on_user_seq_done_(snap);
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

  // ---- Accessors ----
  const ProgProgress &progress() const { return prog_; }
  const uint8_t *current_buf() const { return current_buf_; }
  const uint8_t *raw_leds_buf() const { return raw_leds_buf_; }
  const uint8_t *upload_buf() const { return upload_buf_; }
  const uint8_t *upload_present() const { return upload_present_; }
  const uint8_t *row_states() const { return row_state_; }
  uint16_t upload_row_count() const { return upload_row_count_; }
  bool has_read_data() const { return has_read_data_; }
  bool is_row_in_upload(uint16_t idx) const { return is_bit_set_(upload_present_, idx); }

  // Event history, tamper & system faults accessors
  const uint16_t *history_zones() const { return history_zones_; }
  uint8_t history_count() const { return history_count_; }
  uint32_t history_rev() const { return history_rev_; }
  uint8_t faults_mask() const { return faults_mask_; }
  bool has_faults() const { return has_faults_; }
  uint32_t faults_rev() const { return faults_rev_; }
  uint16_t tamper_mask() const { return tamper_mask_; }
  bool has_tamper() const { return has_tamper_; }
  uint32_t tamper_rev() const { return tamper_rev_; }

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
    ST_16Z_SAVE_WAIT,
    ST_VERIFY_GOTO_WAIT,
    ST_VERIFY_DIGIT_WAIT,
    ST_HISTORY_WAIT,
    ST_TAMPER_WAIT,
    ST_FAULTS_WAIT,
    ST_USER_SEQ_WAIT,
    ST_EXIT_SEND,
    ST_EXIT_WAIT
  };

  void reset_all_tables_() {
    memset(current_buf_, VAL_UNREAD, sizeof(current_buf_));
    memset(raw_leds_buf_, 0x00, sizeof(raw_leds_buf_));
    memset(target_buf_, is_16zone() ? VAL16_ERASED : 0x00, sizeof(target_buf_));
    memset(upload_buf_, is_16zone() ? VAL16_ERASED : 0x00, sizeof(upload_buf_));
    memset(upload_present_, 0x00, sizeof(upload_present_));
    memset(write_mask_, 0x00, sizeof(write_mask_));
    memset(row_state_, ROW_IDLE, sizeof(row_state_));
    upload_row_count_ = 0;
    has_read_data_ = false;
    memset(history_zones_, 0x00, sizeof(history_zones_));
    history_count_ = 0;
    history_rev_++;
    faults_mask_ = 0;
    has_faults_ = false;
    faults_rev_++;
    tamper_mask_ = 0;
    has_tamper_ = false;
    tamper_rev_++;
    prog_.table_rev = ++rev_counter_;
  }

  uint8_t key_repeat_() const {
    return is_16zone() ? 8 : 2;
  }

  uint16_t key_gap_ms_() const {
    if (is_16zone()) {
      return (cfg.key_gap_ms < 340U) ? 340U : cfg.key_gap_ms;
    }
    return cfg.key_gap_ms;
  }

  uint16_t recall_settle_ms_() const {
    // 16-zone flashing LEDs are ~400ms ON / 400ms OFF; wait ~900ms after reset_blink_window()
    return (cfg.settle_ms < 900U) ? 900U : cfg.settle_ms;
  }

  static bool is_16z_addr_mode_(const BusSnapshot &snap) {
    uint32_t st = snap.latest_filtered;
    return ((st & MASK16_AC_MAINS) == 0) && ((st & MASK16_FAULT) == 0);
  }

  static bool is_16z_data_mode_(const BusSnapshot &snap) {
    uint32_t st = snap.latest_filtered;
    return ((st & MASK16_AC_MAINS) == 0) && ((st & MASK16_FAULT) != 0);
  }

  void apply_lockout_guard_() {
    if (cfg.allow_410_lockout) return;
    if (active_panel_ == PANEL_8ZONE) {
      int16_t idx410 = find_loc_by_addr_panel(PANEL_8ZONE, 410);
      if (idx410 >= 0 && is_bit_set_(write_mask_, static_cast<uint16_t>(idx410))) {
        LocDef l410 = get_loc_def_panel(PANEL_8ZONE, static_cast<uint16_t>(idx410));
        // Keep LED 3 (0x04) ON so factory default reset remains allowed
        target_buf_[l410.offset] |= 0x04U;
      }
    } else {
      int16_t idx661 = find_loc_by_addr_panel(PANEL_16ZONE, Z16040_LOCKOUT_ADDR);
      if (idx661 >= 0 && is_bit_set_(write_mask_, static_cast<uint16_t>(idx661))) {
        LocDef l661 = get_loc_def_panel(PANEL_16ZONE, static_cast<uint16_t>(idx661));
        // Keep LED 4 (0x08) OFF so *10 31 * # factory reset is NOT locked out
        target_buf_[l661.offset] = static_cast<uint8_t>(target_buf_[l661.offset] & ~Z16040_LOCKOUT_BIT);
      }
    }
  }

  static bool is_bit_set_(const uint8_t *bm, uint16_t idx) {
    return (bm[idx >> 3] & (1U << (idx & 7))) != 0;
  }
  static void set_bit_(uint8_t *bm, uint16_t idx) {
    bm[idx >> 3] |= static_cast<uint8_t>(1U << (idx & 7));
  }

  bool preflight_bus_only_(char *err, size_t err_sz) {
    if (prog_.running) {
      snprintf(err, err_sz, "Another operation is already running.");
      return false;
    }
    if (bus_ == nullptr) {
      snprintf(err, err_sz, "Bus driver not initialized.");
      return false;
    }
    sync_panel_type();
    BusSnapshot snap = bus_->snapshot();
    if (!snap.connected) {
      snprintf(err, err_sz, "Alarm panel not detected on bus (check D1/D2/GND wiring).");
      return false;
    }
    if (snap.detected_bits != BUS_FRAME_BITS_8ZONE && snap.detected_bits != BUS_FRAME_BITS_16ZONE) {
      snprintf(err, err_sz, "Waiting for frame length lock (detected %u-bit frames).", snap.detected_bits);
      return false;
    }
    return true;
  }

  bool preflight_(const char *admin_code, char *err, size_t err_sz) {
    if (!preflight_bus_only_(err, err_sz)) return false;
    if (!valid_admin_code(admin_code, active_panel_)) {
      if (is_16zone()) {
        snprintf(err, err_sz, "16-zone Installer Code must be 2 to 8 digits (0-9).");
      } else {
        snprintf(err, err_sz, "8-zone Installer Code must be exactly 4 digits (0-9).");
      }
      return false;
    }
    return true;
  }

  void init_user_job_(JobType job, uint16_t total) {
    prog_ = ProgProgress{};
    prog_.job = job;
    prog_.running = true;
    prog_.total_items = total;
    prog_.table_rev = ++rev_counter_;
    exit_only_ = false;
  }

  void push_seq_key_(uint8_t key, uint8_t repeat) {
    if (seq_len_ < sizeof(seq_)) {
      seq_[seq_len_] = key;
      seq_rep_[seq_len_] = repeat;
      seq_len_++;
    }
  }

  bool start_hold_time_cmd_(uint8_t hold_key, const char *master_code, const char *hhmm, const char *label) {
    init_user_job_(JOB_USER_SEQ, 1);
    snprintf(user_label_, sizeof(user_label_), "%s (%c%c:%c%c)",
             label, hhmm[0], hhmm[1], hhmm[2], hhmm[3]);
    snprintf(prog_.message, sizeof(prog_.message), "Holding key & sending %s...", user_label_);

    seq_len_ = 0;
    push_seq_key_(hold_key, cfg.hold_frames);
    for (const char *p = master_code; *p != '\0'; p++) {
      push_seq_key_(char_to_single_key(*p), 2);
    }
    push_seq_key_(KEY_HASH, 2);
    for (int i = 0; i < 4; i++) {
      push_seq_key_(char_to_single_key(hhmm[i]), 2);
    }
    push_seq_key_(KEY_HASH, 2);
    start_seq_custom_(cfg.settle_ms, false);
    state_ = ST_USER_SEQ_WAIT;
    return true;
  }

  bool start_star_time_cmd_(char d1, char d2, const char *master_code, const char *hhmm, const char *label) {
    init_user_job_(JOB_USER_SEQ, 1);
    snprintf(user_label_, sizeof(user_label_), "%s (%c%c:%c%c)",
             label, hhmm[0], hhmm[1], hhmm[2], hhmm[3]);
    snprintf(prog_.message, sizeof(prog_.message), "Sending %s...", user_label_);

    uint8_t rep = key_repeat_();
    seq_len_ = 0;
    push_seq_key_(KEY_STAR, rep);
    push_seq_key_(char_to_single_key(d1), rep);
    push_seq_key_(char_to_single_key(d2), rep);
    for (const char *p = master_code; *p != '\0'; p++) {
      push_seq_key_(char_to_single_key(*p), rep);
    }
    push_seq_key_(KEY_HASH, rep);
    for (int i = 0; i < 4; i++) {
      push_seq_key_(char_to_single_key(hhmm[i]), rep);
    }
    push_seq_key_(KEY_HASH, rep);
    start_seq_custom_(cfg.settle_ms, false);
    state_ = ST_USER_SEQ_WAIT;
    return true;
  }

  void init_job_(JobType job, const char *admin_code, uint16_t total) {
    prog_ = ProgProgress{};
    prog_.job = job;
    prog_.running = true;
    prog_.total_items = total;
    prog_.table_rev = ++rev_counter_;
    strncpy(admin_code_, admin_code, sizeof(admin_code_) - 1);
    admin_code_[sizeof(admin_code_) - 1] = '\0';

    next_idx_ = (job == JOB_PROBE_READ || job == JOB_PROBE_WRITE) ? probe_idx_ : 0;
    first_loc_ = true;
    in_data_mode_ = false;
    exit_only_ = false;

    // 8-zone:  <4-digit admin> # #
    // 16-zone: <2..8-digit admin> #
    seq_len_ = 0;
    for (const char *p = admin_code_; *p != '\0'; p++) {
      push_seq_key_(char_to_single_key(*p), key_repeat_());
    }
    push_seq_key_(KEY_HASH, key_repeat_());
    if (!is_16zone()) {
      push_seq_key_(KEY_HASH, key_repeat_());
    }
    start_seq_custom_(cfg.settle_ms + 150U, false);
    state_ = ST_ENTER_WAIT;
  }

  void start_exit_only_() {
    exit_only_ = true;
    begin_exit_prog_();
  }

  void start_seq_(uint16_t settle_ms) {
    uint8_t rep = key_repeat_();
    for (uint8_t i = 0; i < seq_len_; i++) {
      seq_rep_[i] = rep;
    }
    start_seq_custom_(settle_ms, false);
  }

  void start_seq_custom_(uint16_t settle_ms, bool reset_blink) {
    seq_pos_ = 0;
    prev_key_rep_ = key_repeat_();
    waiting_settle_ = true;
    settle_wait_ms_ = settle_ms;
    reset_blink_on_settle_ = reset_blink;
    need_reset_blink_after_tx_ = false;
    if (is_16zone()) {
      settle_frames_needed_ = reset_blink ? 8 : 2;
    } else {
      settle_frames_needed_ = cfg.settle_frames;
    }
    last_key_ms_ = millis() - key_gap_ms_(); // Send first key immediately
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
      if (is_16zone()) {
        if (!is_16z_addr_mode_(snap)) {
          fail_job_("Failed to enter 16-zone Address Mode (expected AC=OFF & Fault=OFF; check Installer Code & disarm panel).");
          return;
        }
      } else {
        bool s1_solid = ((snap.solid_status & MASK_ZONE_A_S1) != 0) &&
                        ((snap.blinking_status & MASK_ZONE_A_S1) == 0);
        if (!s1_solid) {
          fail_job_("Failed to enter Programming Mode (wrong admin password or panel armed).");
          return;
        }
      }
    }
    in_data_mode_ = false;
    state_ = ST_NEXT_LOC;
  }

  void advance_to_next_loc_() {
    bool is_probe = (prog_.job == JOB_PROBE_READ || prog_.job == JOB_PROBE_WRITE);
    if (is_probe && !first_loc_) {
      begin_exit_prog_();
      return;
    }

    uint16_t nloc = loc_count();
    uint16_t inst_addr = get_installer_addr(active_panel_);

    while (next_idx_ < nloc) {
      uint16_t idx = next_idx_++;
      cur_loc_ = get_loc_def_panel(active_panel_, idx);
      cur_idx_ = idx;

      bool is_write = (prog_.job == JOB_WRITE_DEFAULTS || prog_.job == JOB_WRITE_CSV || prog_.job == JOB_PROBE_WRITE);
      if (is_write) {
        if (!is_bit_set_(write_mask_, idx)) {
          continue;
        }
        if (cur_loc_.addr == inst_addr && cfg.preserve_installer_code && prog_.job != JOB_PROBE_WRITE) {
          row_state_[idx] = ROW_SKIPPED;
          prog_.count_skipped++;
          prog_.completed_items++;
          prog_.table_rev = ++rev_counter_;
          continue;
        }
      }

      prog_.current_idx = idx;
      prog_.current_addr = cur_loc_.addr;
      prog_.current_digit = 0;
      prog_.current_digits_total = cur_loc_.length;
      row_state_[idx] = ROW_WORKING;
      prog_.table_rev = ++rev_counter_;

      char name_tmp[48];
      format_loc_name_panel(active_panel_, cur_loc_, name_tmp, sizeof(name_tmp));
      snprintf(prog_.message, sizeof(prog_.message), "%s addr %u (%s)...",
               is_write ? "Writing" : "Reading", cur_loc_.addr, name_tmp);

      digit_idx_ = 0;
      consec_erased_ = 0;
      loc_modified_ = false;
      led_retry_ = 0;

      write_limit_ = cur_loc_.length;
      if (!is_16zone() && is_write && cur_loc_.addr == 0 && cfg.fast_phone_list) {
        int last_nz = -1;
        for (int k = 0; k < cur_loc_.length; k++) {
          if (target_buf_[cur_loc_.offset + k] != 0x00) last_nz = k;
        }
        write_limit_ = static_cast<uint8_t>((last_nz + 3 < cur_loc_.length) ? (last_nz + 3) : cur_loc_.length);
      }

      bool send_star = is_16zone() ? in_data_mode_ : !first_loc_;
      queue_goto_addr_(cur_loc_.addr, send_star);
      first_loc_ = false;
      state_ = ST_GOTO_WAIT;
      return;
    }

    begin_exit_prog_();
  }

  void on_goto_settled_(const BusSnapshot &snap) {
    if (cfg.verify_prog_mode) {
      bool ok_data = is_16zone()
                       ? is_16z_data_mode_(snap)
                       : ((snap.blinking_status & MASK_ZONE_A_S1) != 0);
      if (!ok_data) {
        if (led_retry_ == 0) {
          led_retry_ = 1;
          // On 16-zone, only prepend '*' if panel is actually in Data Mode; otherwise just re-send addr#
          bool send_star = is_16zone() ? is_16z_data_mode_(snap) : true;
          queue_goto_addr_(cur_loc_.addr, send_star);
          return;
        }
        in_data_mode_ = is_16zone() ? is_16z_data_mode_(snap) : false;
        row_state_[cur_idx_] = ROW_ERROR;
        prog_.count_errors++;
        prog_.completed_items++;
        prog_.table_rev = ++rev_counter_;
        if (prog_.job == JOB_PROBE_READ || prog_.job == JOB_PROBE_WRITE) {
          snprintf(prog_.probe_result, sizeof(prog_.probe_result),
                   "ERROR: Panel did not enter Data Mode for addr %u (status 0x%08lx)",
                   cur_loc_.addr, static_cast<unsigned long>(snap.raw_status));
        }
        state_ = ST_NEXT_LOC;
        return;
      }
    }

    in_data_mode_ = true;
    bool is_write = (prog_.job == JOB_WRITE_DEFAULTS || prog_.job == JOB_WRITE_CSV || prog_.job == JOB_PROBE_WRITE);
    if (!is_write) {
      on_read_digit_settled_(snap);
    } else if (cur_loc_.type == LOC_LED) {
      on_write_led_step_(snap);
    } else if (is_16zone()) {
      on_write_hex_16z_(snap);
    } else {
      on_write_digit_check_(snap);
    }
  }

  void on_read_digit_settled_(const BusSnapshot &snap) {
    if (is_16zone()) {
      on_read_digit_16z_(snap);
      return;
    }

    // ---- 8-Zone Readback ----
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
        format_loc_value_panel(PANEL_8ZONE, cur_loc_, current_buf_, val_s, sizeof(val_s));
        snprintf(prog_.probe_result, sizeof(prog_.probe_result),
                 "Addr %u (LED): value='%s' raw_leds=0x%02x bus=0x%04lx",
                 cur_loc_.addr, val_s, zones, static_cast<unsigned long>(snap.raw_status));
      }
      state_ = ST_NEXT_LOC;
      return;
    }

    uint8_t nib = static_cast<uint8_t>(zones & 0x0FU);
    current_buf_[cur_loc_.offset + digit_idx_] = nib;
    digit_idx_++;
    prog_.current_digit = digit_idx_;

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
      seq_len_ = 1;
      seq_[0] = KEY_HASH;
      start_seq_(cfg.settle_ms);
      state_ = ST_READ_DIGIT_WAIT;
      return;
    }

    row_state_[cur_idx_] = ROW_READ;
    prog_.count_read++;
    prog_.completed_items++;
    has_read_data_ = true;
    prog_.table_rev = ++rev_counter_;

    if (prog_.job == JOB_PROBE_READ) {
      char val_s[72];
      format_loc_value_panel(PANEL_8ZONE, cur_loc_, current_buf_, val_s, sizeof(val_s));
      snprintf(prog_.probe_result, sizeof(prog_.probe_result),
               "Addr %u (HEX x%u): value='%s' first_raw=0x%02x",
               cur_loc_.addr, cur_loc_.length, val_s, raw_leds_buf_[cur_loc_.offset]);
    }
    state_ = ST_NEXT_LOC;
  }

  // ---- 16-Zone (Z16040C) Readback ----
  void on_read_digit_16z_(const BusSnapshot &snap) {
    // Check if panel exited Data Mode back to Address Mode on the previous '#' step
    if (digit_idx_ > 0 && !is_16z_data_mode_(snap)) {
      in_data_mode_ = false;
      for (uint8_t k = digit_idx_; k < cur_loc_.length; k++) {
        current_buf_[cur_loc_.offset + k] = VAL16_ERASED;
        raw_leds_buf_[cur_loc_.offset + k] = 0x00;
      }
      finish_read_loc_16z_(snap);
      return;
    }

    uint16_t zones16 = extract_zone_leds_16z(snap.latest_filtered);
    uint8_t zones8 = static_cast<uint8_t>(zones16 & 0xFFU);
    raw_leds_buf_[cur_loc_.offset + digit_idx_] = zones8;

    if (cur_loc_.type == LOC_LED) {
      current_buf_[cur_loc_.offset] = static_cast<uint8_t>(zones8 & cur_loc_.valid_mask);
      in_data_mode_ = true; // Next loc will send '*' before next address
      row_state_[cur_idx_] = ROW_READ;
      prog_.count_read++;
      prog_.completed_items++;
      has_read_data_ = true;
      prog_.table_rev = ++rev_counter_;

      if (prog_.job == JOB_PROBE_READ) {
        char val_s[16];
        format_loc_value_panel(PANEL_16ZONE, cur_loc_, current_buf_, val_s, sizeof(val_s));
        snprintf(prog_.probe_result, sizeof(prog_.probe_result),
                 "Addr %u (LED): value='%s' zones16=0x%04x bus=0x%08lx",
                 cur_loc_.addr, val_s, zones16, static_cast<unsigned long>(snap.latest_filtered));
      }
      state_ = ST_NEXT_LOC;
      return;
    }

    // 16-zone LOC_HEX: Z1..Z4 binary (0..F)
    // Convention: if panel marks erased via Z16 or Z8 (upper bit while Z1..Z4=0) or returns
    // immediately on '#', we capture the nibble and preserve full raw_leds for diagnostics.
    uint8_t nib = static_cast<uint8_t>(zones16 & 0x0FU);
    current_buf_[cur_loc_.offset + digit_idx_] = nib;
    digit_idx_++;
    prog_.current_digit = digit_idx_;

    if (digit_idx_ < cur_loc_.length) {
      // Press '#' to step to next digit (panel returns to Address Mode when last digit ends!)
      seq_len_ = 1;
      seq_[0] = KEY_HASH;
      start_seq_(cfg.settle_ms);
      state_ = ST_READ_DIGIT_WAIT;
      return;
    }

    in_data_mode_ = is_16z_data_mode_(snap);
    finish_read_loc_16z_(snap);
  }

  void finish_read_loc_16z_(const BusSnapshot &snap) {
    row_state_[cur_idx_] = ROW_READ;
    prog_.count_read++;
    prog_.completed_items++;
    has_read_data_ = true;
    prog_.table_rev = ++rev_counter_;

    if (prog_.job == JOB_PROBE_READ) {
      char val_s[32];
      format_loc_value_panel(PANEL_16ZONE, cur_loc_, current_buf_, val_s, sizeof(val_s));
      snprintf(prog_.probe_result, sizeof(prog_.probe_result),
               "Addr %u (HEX x%u): value='%s' digits=%u raw=0x%02x bus=0x%08lx",
               cur_loc_.addr, cur_loc_.length, val_s, digit_idx_,
               raw_leds_buf_[cur_loc_.offset], static_cast<unsigned long>(snap.latest_filtered));
    }
    state_ = ST_NEXT_LOC;
  }

  // ---- 16-Zone (Z16040C) HEX Write ----
  // On Z16040C, entering <d0><d1>...<dn> # writes the location and returns to Address Mode!
  // Erasing uses [Hold-0] (until beep) + #.
  void on_write_hex_16z_(const BusSnapshot &snap) {
    uint16_t zones16 = extract_zone_leds_16z(snap.latest_filtered);
    uint8_t cur_nib = static_cast<uint8_t>(zones16 & 0x0FU);
    raw_leds_buf_[cur_loc_.offset] = static_cast<uint8_t>(zones16 & 0xFFU);

    // Count target digits up to last non-erased slot
    uint8_t tgt_len = 0;
    for (uint8_t k = 0; k < cur_loc_.length; k++) {
      if (target_buf_[cur_loc_.offset + k] != VAL16_ERASED) {
        tgt_len = static_cast<uint8_t>(k + 1);
      }
    }

    // For 1-digit non-zero targets, skip write if panel already displays exact same digit (saves EEPROM!)
    if (cur_loc_.length == 1 && tgt_len == 1) {
      uint8_t tgt = static_cast<uint8_t>(target_buf_[cur_loc_.offset] & 0x0FU);
      if (tgt != 0 && cur_nib == tgt) {
        current_buf_[cur_loc_.offset] = cur_nib;
        in_data_mode_ = true; // Next loc will send '*' to leave without modifying
        finish_write_loc_(ROW_UNCHANGED);
        state_ = ST_NEXT_LOC;
        return;
      }
    }

    seq_len_ = 0;
    if (tgt_len == 0) {
      // Erase location via [Hold-0] followed by '#' to commit and return to Address Mode
      push_seq_key_(KEY_0, cfg.hold_frames);
      push_seq_key_(KEY_HASH, key_repeat_());
      for (uint8_t k = 0; k < cur_loc_.length; k++) {
        current_buf_[cur_loc_.offset + k] = VAL16_ERASED;
      }
    } else {
      for (uint8_t k = 0; k < tgt_len; k++) {
        uint8_t d = target_buf_[cur_loc_.offset + k];
        if (d == VAL16_ERASED) d = 0;
        push_seq_key_(hex16_to_key(d, cfg.combos), key_repeat_());
        current_buf_[cur_loc_.offset + k] = d;
      }
      for (uint8_t k = tgt_len; k < cur_loc_.length; k++) {
        current_buf_[cur_loc_.offset + k] = VAL16_ERASED;
      }
      push_seq_key_(KEY_HASH, key_repeat_());
    }

    loc_modified_ = true;
    write_limit_ = tgt_len;
    start_seq_custom_(cfg.settle_ms + 120U, false);
    state_ = ST_16Z_SAVE_WAIT;
  }

  void on_16z_save_settled_(const BusSnapshot &snap) {
    in_data_mode_ = is_16z_data_mode_(snap);

    if (cur_loc_.type == LOC_LED) {
      // LED toggle already verified before pressing '#' to save
      finish_write_loc_(cfg.verify_writes ? ROW_VERIFIED : ROW_WRITTEN);
      state_ = ST_NEXT_LOC;
      return;
    }

    // HEX location saved! Optionally verify non-empty write via readback
    if (cfg.verify_writes && write_limit_ > 0) {
      verify_digit_idx_ = 0;
      verify_ok_ = true;
      need_verify_jump_ = true;
      state_ = ST_VERIFY_GOTO_WAIT;
      on_verify_goto_settled_(snap);
      return;
    }

    finish_write_loc_(ROW_WRITTEN);
    state_ = ST_NEXT_LOC;
  }

  // ---- 8-Zone HEX Write ----
  void on_write_digit_check_(const BusSnapshot &snap) {
    uint8_t zones = extract_zone_leds(snap.solid_status | snap.blinking_status);
    uint8_t cur_nib = static_cast<uint8_t>(zones & 0x0FU);
    uint8_t tgt_nib = static_cast<uint8_t>(target_buf_[cur_loc_.offset + digit_idx_] & 0x0FU);

    current_buf_[cur_loc_.offset + digit_idx_] = cur_nib;
    raw_leds_buf_[cur_loc_.offset + digit_idx_] = zones;

    uint8_t key_to_send;
    if (cur_nib == tgt_nib) {
      key_to_send = KEY_HASH;
    } else {
      key_to_send = nibble_to_key(tgt_nib, cfg.combos);
      loc_modified_ = true;
      current_buf_[cur_loc_.offset + digit_idx_] = tgt_nib;
    }

    digit_idx_++;
    prog_.current_digit = digit_idx_;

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

    if (key_to_send != KEY_HASH || loc_modified_) {
      seq_len_ = 1;
      seq_[0] = key_to_send;
      start_seq_(cfg.settle_ms);
      if (loc_modified_ && cfg.verify_writes) {
        verify_digit_idx_ = 0;
        verify_ok_ = true;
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

  // ---- LED-Toggle Write (Both 8-Zone and 16-Zone) ----
  void on_write_led_step_(const BusSnapshot &snap) {
    uint8_t zones = is_16zone()
                      ? static_cast<uint8_t>(extract_zone_leds_16z(snap.latest_filtered) & 0xFFU)
                      : extract_zone_leds(snap.solid_status | snap.blinking_status);
    uint8_t cur_mask = static_cast<uint8_t>(zones & cur_loc_.valid_mask);
    uint8_t tgt_mask = static_cast<uint8_t>(target_buf_[cur_loc_.offset] & cur_loc_.valid_mask);
    uint8_t diff = static_cast<uint8_t>(cur_mask ^ tgt_mask);

    current_buf_[cur_loc_.offset] = cur_mask;
    raw_leds_buf_[cur_loc_.offset] = zones;

    if (diff == 0) {
      if (!loc_modified_) {
        in_data_mode_ = true;
        finish_write_loc_(ROW_UNCHANGED);
        state_ = ST_NEXT_LOC;
        return;
      }
      if (is_16zone()) {
        // Z16040C requires '#' to save LED toggles and return to Address Mode!
        seq_len_ = 1;
        seq_[0] = KEY_HASH;
        start_seq_(cfg.settle_ms + 80U);
        state_ = ST_16Z_SAVE_WAIT;
        return;
      }
      finish_write_loc_(cfg.verify_writes ? ROW_VERIFIED : ROW_WRITTEN);
      state_ = ST_NEXT_LOC;
      return;
    }

    if (led_retry_ >= 2) {
      finish_write_loc_(ROW_ERROR);
      state_ = ST_NEXT_LOC;
      return;
    }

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
      bool send_star = is_16zone() ? in_data_mode_ : true;
      queue_goto_addr_(cur_loc_.addr, send_star);
      state_ = ST_VERIFY_GOTO_WAIT;
      return;
    }
    in_data_mode_ = true;
    on_verify_digit_settled_(snap);
  }

  void on_verify_digit_settled_(const BusSnapshot &snap) {
    if (is_16zone()) {
      if (verify_digit_idx_ > 0 && !is_16z_data_mode_(snap)) {
        in_data_mode_ = false;
        if (verify_digit_idx_ < write_limit_) verify_ok_ = false;
        finish_write_loc_(verify_ok_ ? ROW_VERIFIED : ROW_ERROR);
        state_ = ST_NEXT_LOC;
        return;
      }
      uint16_t zones16 = extract_zone_leds_16z(snap.latest_filtered);
      uint8_t got_nib = static_cast<uint8_t>(zones16 & 0x0FU);
      uint8_t exp_nib = static_cast<uint8_t>(target_buf_[cur_loc_.offset + verify_digit_idx_] & 0x0FU);
      current_buf_[cur_loc_.offset + verify_digit_idx_] = got_nib;
      raw_leds_buf_[cur_loc_.offset + verify_digit_idx_] = static_cast<uint8_t>(zones16 & 0xFFU);

      if (got_nib != exp_nib) verify_ok_ = false;
      verify_digit_idx_++;

      if (verify_digit_idx_ < write_limit_) {
        seq_len_ = 1;
        seq_[0] = KEY_HASH;
        start_seq_(cfg.settle_ms);
        state_ = ST_VERIFY_DIGIT_WAIT;
        return;
      }
      in_data_mode_ = is_16z_data_mode_(snap);
      finish_write_loc_(verify_ok_ ? ROW_VERIFIED : ROW_ERROR);
      state_ = ST_NEXT_LOC;
      return;
    }

    // 8-zone verify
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
      format_loc_value_panel(active_panel_, cur_loc_, current_buf_, got_s, sizeof(got_s));
      snprintf(prog_.probe_result, sizeof(prog_.probe_result),
               "Addr %u write %s -> readback='%s'",
               cur_loc_.addr,
               (st == ROW_VERIFIED) ? "VERIFIED" :
               (st == ROW_UNCHANGED) ? "UNCHANGED" :
               (st == ROW_WRITTEN) ? "WRITTEN" : "VERIFY ERROR",
               got_s);
    }
  }

  // ---- Non-Programming Recall Handlers ----

  void on_history_step_(const BusSnapshot &snap) {
    uint16_t zones = is_16zone()
                       ? extract_zone_leds_16z(snap.window_or_status | snap.solid_status | snap.blinking_status)
                       : static_cast<uint16_t>(extract_zone_leds(snap.blinking_status | snap.solid_status));
    if (history_count_ < MAX_HISTORY_EVENTS) {
      history_zones_[history_count_++] = zones;
    }
    prog_.completed_items = history_count_;
    prog_.count_read = history_count_;
    history_rev_++;

    if (zones == 0x0000U) {
      history_empty_run_++;
    } else {
      history_empty_run_ = 0;
    }

    bool done_reading = (history_count_ >= history_max_) ||
                        (history_stop_empty_ && history_empty_run_ >= 3);
    if (done_reading) {
      if (history_stop_empty_) {
        while (history_count_ > 0 && history_zones_[history_count_ - 1] == 0x0000U) {
          history_count_--;
        }
        prog_.count_read = history_count_;
        history_rev_++;
      }
      begin_exit_recall_();
      return;
    }

    snprintf(prog_.message, sizeof(prog_.message),
             "Reading alarm event history (%u / %u)...", history_count_, history_max_);
    seq_len_ = 0;
    push_seq_key_(KEY_HASH, key_repeat_());
    if (is_16zone()) {
      start_seq_custom_(recall_settle_ms_(), true);
    } else {
      start_seq_custom_(cfg.settle_ms + 100U, false);
    }
    state_ = ST_HISTORY_WAIT;
  }

  void on_tamper_settled_(const BusSnapshot &snap) {
    tamper_mask_ = extract_zone_leds_16z(snap.window_or_status | snap.solid_status | snap.blinking_status);
    has_tamper_ = true;
    tamper_rev_++;
    prog_.completed_items = 1;
    prog_.count_read = 1;
    begin_exit_recall_();
  }

  void on_faults_settled_(const BusSnapshot &snap) {
    if (is_16zone()) {
      uint16_t z = extract_zone_leds_16z(snap.window_or_status | snap.solid_status | snap.blinking_status);
      faults_mask_ = static_cast<uint8_t>(z & 0xFFU); // LEDs 1..8 (includes LED 8 Duress!)
    } else {
      uint8_t z = extract_zone_leds(snap.blinking_status | snap.solid_status);
      faults_mask_ = static_cast<uint8_t>(z & 0x7FU); // LEDs 1..7
    }
    has_faults_ = true;
    faults_rev_++;
    prog_.completed_items = 1;
    prog_.count_read = 1;
    begin_exit_recall_();
  }

  void on_user_seq_done_(const BusSnapshot &) {
    state_ = ST_IDLE;
    prog_.running = false;
    prog_.done = true;
    prog_.completed_items = 1;
    prog_.table_rev = ++rev_counter_;
    snprintf(prog_.message, sizeof(prog_.message), "Sent: %s", user_label_);
  }

  void begin_exit_recall_() {
    seq_len_ = 1;
    seq_[0] = KEY_STAR;
    start_seq_(cfg.settle_ms);
    state_ = ST_EXIT_WAIT;
  }

  void begin_exit_prog_() {
    // 8-zone: * * * is always safe (extra * in Standby is a no-op).
    // 16-zone: * in Standby opens a *xx command prefix, so send * * from Address Mode
    //          and * * * only when currently in Data Mode.
    uint8_t stars = 3;
    if (is_16zone()) {
      bool data_now = in_data_mode_;
      if (bus_ != nullptr) {
        BusSnapshot snap = bus_->snapshot();
        if (is_16z_data_mode_(snap)) data_now = true;
        else if (is_16z_addr_mode_(snap)) data_now = false;
      }
      stars = data_now ? 3 : 2;
    }
    seq_len_ = stars;
    for (uint8_t i = 0; i < stars; i++) {
      seq_[i] = KEY_STAR;
    }
    start_seq_(cfg.settle_ms);
    in_data_mode_ = false;
    state_ = ST_EXIT_WAIT;
  }

  void on_exit_settled_(const BusSnapshot &) {
    state_ = ST_IDLE;
    if (exit_only_) {
      exit_only_ = false;
      snprintf(prog_.message, sizeof(prog_.message), "Sent * * * (exit programming mode)");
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
    } else if (prog_.job == JOB_READ_HISTORY) {
      snprintf(prog_.message, sizeof(prog_.message),
               "Alarm history read complete: %u event(s) captured.", history_count_);
    } else if (prog_.job == JOB_READ_TAMPER) {
      if (tamper_mask_ == 0) {
        snprintf(prog_.message, sizeof(prog_.message),
                 "Zone tamper recall (*81): All OK — no tampered zones.");
      } else {
        snprintf(prog_.message, sizeof(prog_.message),
                 "Zone tamper recall (*81): Tampered zones mask 0x%04x.", tamper_mask_);
      }
    } else if (prog_.job == JOB_READ_FAULTS) {
      const char *cmd_str = is_16zone() ? "*83" : "89#";
      if (faults_mask_ == 0) {
        snprintf(prog_.message, sizeof(prog_.message),
                 "System status (%s): All OK — no active system faults.", cmd_str);
      } else {
        snprintf(prog_.message, sizeof(prog_.message),
                 "System status (%s): Fault flags detected (mask 0x%02x).", cmd_str, faults_mask_);
      }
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
  PanelType active_panel_ = PANEL_8ZONE;
  PanelType manual_panel_ = PANEL_8ZONE;
  State state_ = ST_IDLE;
  ProgProgress prog_{};
  uint32_t rev_counter_ = 0;

  char admin_code_[9]{};
  char user_label_[80]{};
  uint16_t next_idx_ = 0;
  uint16_t cur_idx_ = 0;
  uint16_t probe_idx_ = 0;
  LocDef cur_loc_{};
  bool first_loc_ = true;
  bool in_data_mode_ = false;
  bool exit_only_ = false;

  uint8_t digit_idx_ = 0;
  uint8_t write_limit_ = 0;
  uint8_t consec_erased_ = 0;
  bool loc_modified_ = false;
  uint8_t led_retry_ = 0;
  bool need_verify_jump_ = false;
  uint8_t verify_digit_idx_ = 0;
  bool verify_ok_ = true;

  uint8_t seq_[24]{};
  uint8_t seq_rep_[24]{};
  uint8_t seq_len_ = 0;
  uint8_t seq_pos_ = 0;
  uint8_t prev_key_rep_ = 2;
  uint32_t last_key_ms_ = 0;
  bool waiting_settle_ = false;
  bool reset_blink_on_settle_ = false;
  bool need_reset_blink_after_tx_ = false;
  uint16_t settle_wait_ms_ = 380;
  uint8_t settle_frames_needed_ = 4;
  uint32_t settle_start_ms_ = 0;
  uint32_t settle_start_frames_ = 0;

  // Event history (16-bit for Z1..Z16), tamper recall (*81) & system faults (89# / *83)
  uint16_t history_zones_[MAX_HISTORY_EVENTS]{};
  uint8_t history_count_ = 0;
  uint8_t history_max_ = 20;
  bool history_stop_empty_ = true;
  uint8_t history_empty_run_ = 0;
  uint32_t history_rev_ = 0;
  uint8_t faults_mask_ = 0;
  bool has_faults_ = false;
  uint32_t faults_rev_ = 0;
  uint16_t tamper_mask_ = 0;
  bool has_tamper_ = false;
  uint32_t tamper_rev_ = 0;

  // Shared static RAM buffers (~4.2 KB total across both 8-zone and 16-zone!)
  uint8_t current_buf_[MAX_BUF_SIZE]{};
  uint8_t raw_leds_buf_[MAX_BUF_SIZE]{};
  uint8_t target_buf_[MAX_BUF_SIZE]{};
  uint8_t upload_buf_[MAX_BUF_SIZE]{};
  uint8_t upload_present_[(MAX_LOC_COUNT + 7) / 8]{};
  uint8_t write_mask_[(MAX_LOC_COUNT + 7) / 8]{};
  uint8_t row_state_[MAX_LOC_COUNT]{};

  uint16_t upload_row_count_ = 0;
  CsvParseResult upload_parse_res_{};
  uint16_t upload_line_num_ = 0;
  bool has_read_data_ = false;
};

}  // namespace micron8z
