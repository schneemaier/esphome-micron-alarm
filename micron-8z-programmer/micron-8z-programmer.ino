// ============================================================================
// Micron 8-Zone (SCORPION Z8020C / Z6020C / Z4120C) Standalone Settings
// Reader & Writer for ESP8266 (Wemos D1 Mini — 1 MB or 4 MB Flash)
// ============================================================================
// Wiring (identical to main ESPHome Schematic.png):
//   D1 (GPIO5)  -> Bus CLOCK IN  (inverted: true)
//   D2 (GPIO4)  -> Bus DATA IN   (inverted: true)
//   D5 (GPIO14) -> Bus DATA OUT  (NPN open-collector driver, non-inverted)
//   GND         -> Alarm panel GND
//
// No external libraries required — uses only standard ESP8266 Arduino core.
// Default AP Web UI: http://192.168.4.1  (SSID: Micron-8Z-Prog / Pass: micron1234)
// ============================================================================

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>

#include "micron_bus.h"
#include "z8020_map.h"
#include "prog_engine.h"
#include "web_ui.h"

// ---- Wi-Fi Credentials ----
// Copy wifi_secrets.h.example -> wifi_secrets.h (git-ignored) to configure home Wi-Fi
// without modifying tracked files. Leave WIFI_STA_SSID empty for standalone AP mode.
#if defined(__has_include)
#if __has_include("wifi_secrets.h")
#include "wifi_secrets.h"
#endif
#endif

#ifndef WIFI_STA_SSID
#define WIFI_STA_SSID ""
#endif
#ifndef WIFI_STA_PASS
#define WIFI_STA_PASS ""
#endif
#ifndef WIFI_AP_SSID
#define WIFI_AP_SSID  "Micron-8Z-Prog"
#endif
#ifndef WIFI_AP_PASS
#define WIFI_AP_PASS  "micron1234"
#endif

// ---- Hardware Pin Mapping (Wemos D1 Mini, matches main Schematic.png) ----
static const uint8_t PIN_CLK      = 5;   // D1 / GPIO5
static const uint8_t PIN_DATA_IN  = 4;   // D2 / GPIO4
static const uint8_t PIN_DATA_OUT = 14;  // D5 / GPIO14

static const bool CLK_INVERTED      = true;
static const bool DATA_IN_INVERTED  = true;
static const bool DATA_OUT_INVERTED = false;

using namespace micron8z;

static ESP8266WebServer server(80);
static Micron8zBus bus;
static Z8020Programmer programmer;

// Streaming CSV upload line buffer (zero heap bloat)
static char g_up_line[256];
static size_t g_up_len = 0;
static CsvParseResult g_last_up_res{};
static bool g_up_active = false;

// ---- Helpers ----

static void json_escape(const char *src, char *dst, size_t dst_sz) {
  size_t pos = 0;
  for (const char *p = src; *p != '\0' && pos + 2 < dst_sz; p++) {
    if (*p == '"' || *p == '\\') {
      dst[pos++] = '\\';
      dst[pos++] = *p;
    } else if (static_cast<uint8_t>(*p) >= 0x20) {
      dst[pos++] = *p;
    }
  }
  dst[pos] = '\0';
}

static uint8_t parse_hex_u8(const String &s, uint8_t fallback) {
  if (s.length() == 0) return fallback;
  char *end = nullptr;
  unsigned long v = strtoul(s.c_str(), &end, 0);
  if (end == s.c_str() || v > 0x7FUL) return fallback;
  return static_cast<uint8_t>(v);
}

static void format_raw_leds(const LocDef &loc, const uint8_t *raw_buf, bool is_unread,
                            char *out, size_t out_sz) {
  if (is_unread) {
    snprintf(out, out_sz, "-");
    return;
  }
  if (loc.type == LOC_LED || loc.length == 1) {
    snprintf(out, out_sz, "0x%02x", raw_buf[loc.offset]);
    return;
  }
  // For multi-digit HEX fields, print up to first 4 raw LED bytes (plus "..." if Loc 0 > 4)
  uint8_t show = (loc.length <= 4) ? loc.length : 4;
  size_t pos = 0;
  for (uint8_t i = 0; i < show && pos + 6 < out_sz; i++) {
    pos += static_cast<size_t>(snprintf(out + pos, out_sz - pos, "%s0x%02x",
                                        (i > 0 ? ";" : ""), raw_buf[loc.offset + i]));
  }
  if (loc.length > 4 && pos + 4 < out_sz) {
    snprintf(out + pos, out_sz - pos, ";..");
  }
}

static void send_json_ok(bool ok, const char *err_msg = nullptr) {
  char buf[192];
  if (ok) {
    snprintf(buf, sizeof(buf), "{\"ok\":true}");
  } else {
    char esc[140];
    json_escape(err_msg ? err_msg : "Error", esc, sizeof(esc));
    snprintf(buf, sizeof(buf), "{\"ok\":false,\"error\":\"%s\"}", esc);
  }
  server.send(ok ? 200 : 400, "application/json", buf);
}

// ---- HTTP Handlers ----

static void handle_root() {
  server.send_P(200, "text/html", INDEX_HTML);
}

static void handle_status() {
  BusSnapshot b = bus.snapshot();
  const ProgProgress &j = programmer.progress();
  const ProgConfig &c = programmer.cfg;

  char msg_esc[180];
  char probe_esc[160];
  json_escape(j.message, msg_esc, sizeof(msg_esc));
  json_escape(j.probe_result, probe_esc, sizeof(probe_esc));

  char out[1280];
  snprintf(out, sizeof(out),
           "{\"bus\":{\"conn\":%s,\"bits\":%u,\"raw\":%u,\"solid\":%u,\"blink\":%u,"
           "\"cmd\":%u,\"sniff\":%u,\"pkts\":%lu,\"gl\":%lu,\"sent\":%lu},"
           "\"job\":{\"type\":%u,\"run\":%s,\"done\":%s,\"abort\":%s,\"err\":%s,"
           "\"idx\":%u,\"done_n\":%u,\"total\":%u,\"addr\":%u,\"dig\":%u,\"digs\":%u,"
           "\"read_n\":%u,\"wr_n\":%u,\"unch_n\":%u,\"ver_n\":%u,\"skip_n\":%u,\"err_n\":%u,"
           "\"rev\":%lu,\"has_read\":%s,\"up_n\":%u,\"msg\":\"%s\",\"probe\":\"%s\"},"
           "\"hist\":{\"n\":%u,\"rev\":%lu},"
           "\"flt\":{\"has\":%s,\"mask\":%u,\"rev\":%lu},"
           "\"cfg\":{\"gap\":%u,\"settle\":%u,\"hold\":%u,\"vprog\":%s,\"vwr\":%s,\"keep160\":%s,"
           "\"fast0\":%s,\"nodial\":%s,\"allow410\":%s,\"c_er\":%u,\"c_a\":%u,\"c_b\":%u,\"c_c\":%u,"
           "\"c_d\":%u,\"c_e\":%u,\"c_f\":%u}}",
           b.connected ? "true" : "false",
           b.detected_bits,
           b.raw_status,
           b.solid_status,
           b.blinking_status,
           b.last_cmd,
           b.last_nonzero_cmd,
           static_cast<unsigned long>(b.packets),
           static_cast<unsigned long>(b.glitches),
           static_cast<unsigned long>(b.commands_sent),
           static_cast<unsigned>(j.job),
           j.running ? "true" : "false",
           j.done ? "true" : "false",
           j.aborted ? "true" : "false",
           j.has_error ? "true" : "false",
           j.current_idx,
           j.completed_items,
           j.total_items,
           j.current_addr,
           j.current_digit,
           j.current_digits_total,
           j.count_read,
           j.count_written,
           j.count_unchanged,
           j.count_verified,
           j.count_skipped,
           j.count_errors,
           static_cast<unsigned long>(j.table_rev),
           programmer.has_read_data() ? "true" : "false",
           programmer.upload_row_count(),
           msg_esc,
           probe_esc,
           programmer.history_count(),
           static_cast<unsigned long>(programmer.history_rev()),
           programmer.has_faults() ? "true" : "false",
           programmer.faults_mask(),
           static_cast<unsigned long>(programmer.faults_rev()),
           c.key_gap_ms,
           c.settle_ms,
           c.hold_frames,
           c.verify_prog_mode ? "true" : "false",
           c.verify_writes ? "true" : "false",
           c.preserve_installer_code ? "true" : "false",
           c.fast_phone_list ? "true" : "false",
           c.disable_dialer_361 ? "true" : "false",
           c.allow_410_lockout ? "true" : "false",
           c.combos.erase_1_3,
           c.combos.hex_a,
           c.combos.hex_b,
           c.combos.hex_c,
           c.combos.hex_d,
           c.combos.hex_e,
           c.combos.hex_f);

  server.send(200, "application/json", out);
}

static void handle_rows() {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  server.sendContent("[");

  const uint8_t *cur = programmer.current_buf();
  const uint8_t *raw = programmer.raw_leds_buf();
  const uint8_t *up  = programmer.upload_buf();
  const uint8_t *st  = programmer.row_states();

  char chunk[320];
  char name_tmp[64];
  char name_esc[72];
  char cur_val[72];
  char def_val[16];
  char up_val[72];
  char raw_s[32];

  for (uint16_t i = 0; i < Z8020_LOC_COUNT; i++) {
    LocDef loc = get_loc_def(i);
    strncpy_P(name_tmp, loc.name, sizeof(name_tmp) - 1);
    name_tmp[sizeof(name_tmp) - 1] = '\0';
    json_escape(name_tmp, name_esc, sizeof(name_esc));

    strncpy_P(def_val, loc.def_val, sizeof(def_val) - 1);
    def_val[sizeof(def_val) - 1] = '\0';

    bool unread = (st[i] == ROW_IDLE && cur[loc.offset] == VAL_UNREAD);
    if (unread) {
      cur_val[0] = '\0';
    } else {
      format_loc_value(loc, cur, cur_val, sizeof(cur_val));
    }

    format_raw_leds(loc, raw, unread, raw_s, sizeof(raw_s));

    bool has_up = programmer.is_row_in_upload(i);
    if (has_up) {
      format_loc_value(loc, up, up_val, sizeof(up_val));
      snprintf(chunk, sizeof(chunk),
               "%s[%u,\"%s\",%u,\"%s\",\"%s\",\"%s\",\"%s\",\"%s\",%u]",
               (i > 0 ? "," : ""),
               loc.addr,
               (loc.type == LOC_LED) ? "LED" : "HEX",
               loc.length,
               name_esc,
               cur_val,
               def_val,
               up_val,
               raw_s,
               st[i]);
    } else {
      snprintf(chunk, sizeof(chunk),
               "%s[%u,\"%s\",%u,\"%s\",\"%s\",\"%s\",null,\"%s\",%u]",
               (i > 0 ? "," : ""),
               loc.addr,
               (loc.type == LOC_LED) ? "LED" : "HEX",
               loc.length,
               name_esc,
               cur_val,
               def_val,
               raw_s,
               st[i]);
    }
    server.sendContent(chunk);
    if ((i & 0x0F) == 0) {
      programmer.tick();
      yield();
    }
  }

  server.sendContent("]");
  server.sendContent("");
}

static void stream_csv(bool use_defaults) {
  server.sendHeader("Content-Disposition",
                    use_defaults
                      ? "attachment; filename=\"micron_8zone_defaults.csv\""
                      : "attachment; filename=\"micron_8zone_settings.csv\"");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/csv; charset=utf-8", "");
  server.sendContent("address,type,length,name,value,default_value,raw_leds\r\n");

  const uint8_t *cur = programmer.current_buf();
  const uint8_t *raw = programmer.raw_leds_buf();
  const uint8_t *st  = programmer.row_states();

  char line[256];
  char name_tmp[64];
  char val_s[72];
  char def_s[16];
  char raw_s[32];

  for (uint16_t i = 0; i < Z8020_LOC_COUNT; i++) {
    LocDef loc = get_loc_def(i);
    strncpy_P(name_tmp, loc.name, sizeof(name_tmp) - 1);
    name_tmp[sizeof(name_tmp) - 1] = '\0';
    strncpy_P(def_s, loc.def_val, sizeof(def_s) - 1);
    def_s[sizeof(def_s) - 1] = '\0';

    if (use_defaults) {
      if (loc.addr == 361 && programmer.cfg.disable_dialer_361) {
        val_s[0] = '\0';
      } else {
        strncpy(val_s, def_s, sizeof(val_s) - 1);
        val_s[sizeof(val_s) - 1] = '\0';
      }
      snprintf(raw_s, sizeof(raw_s), "-");
    } else {
      bool unread = (st[i] == ROW_IDLE && cur[loc.offset] == VAL_UNREAD);
      if (unread) {
        val_s[0] = '\0';
      } else {
        format_loc_value(loc, cur, val_s, sizeof(val_s));
      }
      format_raw_leds(loc, raw, unread, raw_s, sizeof(raw_s));
    }

    snprintf(line, sizeof(line), "%u,%s,%u,\"%s\",%s,%s,%s\r\n",
             loc.addr,
             (loc.type == LOC_LED) ? "LED" : "HEX",
             loc.length,
             name_tmp,
             val_s,
             def_s,
             raw_s);
    server.sendContent(line);
    if ((i & 0x0F) == 0) {
      programmer.tick();
      yield();
    }
  }
  server.sendContent("");
}

static void handle_export_csv() {
  stream_csv(false);
}

static void handle_defaults_csv() {
  stream_csv(true);
}

// Streaming multipart CSV upload chunk handler
static void handle_upload_chunk() {
  HTTPUpload &upload = server.upload();
  if (upload.status == UPLOAD_FILE_START) {
    programmer.begin_csv_upload();
    g_up_len = 0;
    g_up_active = true;
  } else if (upload.status == UPLOAD_FILE_WRITE && g_up_active) {
    for (size_t i = 0; i < upload.currentSize; i++) {
      char c = static_cast<char>(upload.buf[i]);
      if (c == '\n') {
        g_up_line[g_up_len] = '\0';
        programmer.feed_csv_line(g_up_line);
        g_up_len = 0;
      } else if (c != '\r') {
        if (g_up_len + 1 < sizeof(g_up_line)) {
          g_up_line[g_up_len++] = c;
        }
      }
    }
    programmer.tick();
  } else if (upload.status == UPLOAD_FILE_END && g_up_active) {
    if (g_up_len > 0) {
      g_up_line[g_up_len] = '\0';
      programmer.feed_csv_line(g_up_line);
      g_up_len = 0;
    }
    g_last_up_res = programmer.finish_csv_upload();
    g_up_active = false;
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    g_up_len = 0;
    g_up_active = false;
  }
}

static void handle_upload_done() {
  // Also support raw text/csv POST body (if not multipart)
  if (server.hasArg("plain") && programmer.upload_row_count() == 0 && g_last_up_res.parsed_rows == 0) {
    const String &body = server.arg("plain");
    if (body.length() > 0) {
      programmer.begin_csv_upload();
      g_up_len = 0;
      for (size_t i = 0; i < body.length(); i++) {
        char c = body[i];
        if (c == '\n') {
          g_up_line[g_up_len] = '\0';
          programmer.feed_csv_line(g_up_line);
          g_up_len = 0;
        } else if (c != '\r' && g_up_len + 1 < sizeof(g_up_line)) {
          g_up_line[g_up_len++] = c;
        }
      }
      if (g_up_len > 0) {
        g_up_line[g_up_len] = '\0';
        programmer.feed_csv_line(g_up_line);
      }
      g_last_up_res = programmer.finish_csv_upload();
    }
  }

  char buf[192];
  snprintf(buf, sizeof(buf),
           "{\"ok\":true,\"parsed\":%u,\"skipped\":%u,\"errors\":%u,"
           "\"first_err_line\":%u,\"uploaded_count\":%u}",
           g_last_up_res.parsed_rows,
           g_last_up_res.skipped_rows,
           g_last_up_res.error_rows,
           g_last_up_res.first_error_line,
           programmer.upload_row_count());
  server.send(200, "application/json", buf);
}

static void handle_read_all() {
  char err[128]{};
  String admin = server.arg("admin");
  bool ok = programmer.start_read_all(admin.c_str(), err, sizeof(err));
  send_json_ok(ok, err);
}

static void handle_write_defaults() {
  char err[128]{};
  String admin = server.arg("admin");
  bool from_csv = (server.arg("mode") == "csv");
  bool fill_missing = (server.arg("fill_missing") != "0");
  bool ok = programmer.start_write_defaults(admin.c_str(), from_csv, fill_missing, err, sizeof(err));
  send_json_ok(ok, err);
}

static void handle_write_csv() {
  char err[128]{};
  String admin = server.arg("admin");
  bool fill_missing = (server.arg("fill_missing") == "1");
  bool ok = programmer.start_write_csv(admin.c_str(), fill_missing, err, sizeof(err));
  send_json_ok(ok, err);
}

static void handle_probe_read() {
  char err[128]{};
  String admin = server.arg("admin");
  uint16_t addr = static_cast<uint16_t>(server.arg("addr").toInt());
  bool ok = programmer.start_probe_read(admin.c_str(), addr, err, sizeof(err));
  send_json_ok(ok, err);
}

static void handle_probe_write() {
  char err[128]{};
  String admin = server.arg("admin");
  uint16_t addr = static_cast<uint16_t>(server.arg("addr").toInt());
  String val = server.arg("val");
  bool ok = programmer.start_probe_write(admin.c_str(), addr, val.c_str(), err, sizeof(err));
  send_json_ok(ok, err);
}

static void handle_history() {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  server.sendContent("[");

  const uint8_t *hz = programmer.history_zones();
  uint8_t n = programmer.history_count();
  char chunk[24];
  for (uint8_t i = 0; i < n; i++) {
    snprintf(chunk, sizeof(chunk), "%s[%u,%u]", (i > 0 ? "," : ""),
             static_cast<unsigned>(i + 1), static_cast<unsigned>(hz[i]));
    server.sendContent(chunk);
  }
  server.sendContent("]");
  server.sendContent("");
}

static void handle_history_csv() {
  server.sendHeader("Content-Disposition", "attachment; filename=\"micron_8zone_history.csv\"");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/csv; charset=utf-8", "");
  server.sendContent("event_number,zones,raw_mask\r\n");

  const uint8_t *hz = programmer.history_zones();
  uint8_t n = programmer.history_count();
  char line[64];
  char zbuf[32];
  for (uint8_t i = 0; i < n; i++) {
    uint8_t m = hz[i];
    size_t pos = 0;
    zbuf[0] = '\0';
    for (uint8_t b = 0; b < 8; b++) {
      if ((m & (1U << b)) != 0) {
        if (pos > 0 && pos + 2 < sizeof(zbuf)) zbuf[pos++] = ' ';
        if (pos + 2 < sizeof(zbuf)) zbuf[pos++] = static_cast<char>('1' + b);
      }
    }
    zbuf[pos] = '\0';
    snprintf(line, sizeof(line), "%u,\"%s\",0x%02x\r\n",
             static_cast<unsigned>(i + 1), zbuf, static_cast<unsigned>(m));
    server.sendContent(line);
  }
  server.sendContent("");
}

static void handle_read_history() {
  char err[128]{};
  int max_ev = server.hasArg("max") ? server.arg("max").toInt() : 20;
  if (max_ev < 1) max_ev = 1;
  if (max_ev > Z8020Programmer::MAX_HISTORY_EVENTS) max_ev = Z8020Programmer::MAX_HISTORY_EVENTS;
  bool stop_empty = (server.arg("stop_empty") != "0");
  bool ok = programmer.start_read_history(static_cast<uint8_t>(max_ev), stop_empty, err, sizeof(err));
  send_json_ok(ok, err);
}

static void handle_read_faults() {
  char err[128]{};
  bool ok = programmer.start_read_faults(err, sizeof(err));
  send_json_ok(ok, err);
}

static void handle_set_clock() {
  char err[128]{};
  String code = server.arg("code");
  String hhmm = server.arg("hhmm");
  bool ok = programmer.start_set_clock(code.c_str(), hhmm.c_str(), err, sizeof(err));
  send_json_ok(ok, err);
}

static void handle_set_auto_arm() {
  char err[128]{};
  String code = server.arg("code");
  String hhmm = server.arg("hhmm");
  bool ok = programmer.start_set_auto_arm(code.c_str(), hhmm.c_str(), err, sizeof(err));
  send_json_ok(ok, err);
}

static void handle_abort_comms() {
  char err[128]{};
  String code = server.arg("code");
  bool ok = programmer.start_abort_comms(code.c_str(), err, sizeof(err));
  send_json_ok(ok, err);
}

static void handle_user_cmd() {
  char err[128]{};
  String cmd = server.arg("cmd");
  String code = server.arg("code");
  bool ok = programmer.start_user_cmd(cmd.c_str(), code.c_str(), err, sizeof(err));
  send_json_ok(ok, err);
}

static void handle_abort() {
  programmer.abort();
  send_json_ok(true);
}

static void handle_config() {
  ProgConfig &c = programmer.cfg;
  if (server.hasArg("gap")) {
    int v = server.arg("gap").toInt();
    if (v >= 140 && v <= 1000) c.key_gap_ms = static_cast<uint16_t>(v);
  }
  if (server.hasArg("settle")) {
    int v = server.arg("settle").toInt();
    if (v >= 180 && v <= 1500) c.settle_ms = static_cast<uint16_t>(v);
  }
  if (server.hasArg("hold")) {
    int v = server.arg("hold").toInt();
    if (v >= 40 && v <= 150) c.hold_frames = static_cast<uint8_t>(v);
  }
  if (server.hasArg("vprog"))    c.verify_prog_mode        = (server.arg("vprog") == "1");
  if (server.hasArg("vwr"))      c.verify_writes           = (server.arg("vwr") == "1");
  if (server.hasArg("keep160"))  c.preserve_installer_code = (server.arg("keep160") == "1");
  if (server.hasArg("fast0"))    c.fast_phone_list         = (server.arg("fast0") == "1");
  if (server.hasArg("nodial"))   c.disable_dialer_361      = (server.arg("nodial") == "1");
  if (server.hasArg("allow410")) c.allow_410_lockout       = (server.arg("allow410") == "1");

  if (server.hasArg("c_er")) c.combos.erase_1_3 = parse_hex_u8(server.arg("c_er"), c.combos.erase_1_3);
  if (server.hasArg("c_a"))  c.combos.hex_a     = parse_hex_u8(server.arg("c_a"),  c.combos.hex_a);
  if (server.hasArg("c_b"))  c.combos.hex_b     = parse_hex_u8(server.arg("c_b"),  c.combos.hex_b);
  if (server.hasArg("c_c"))  c.combos.hex_c     = parse_hex_u8(server.arg("c_c"),  c.combos.hex_c);
  if (server.hasArg("c_d"))  c.combos.hex_d     = parse_hex_u8(server.arg("c_d"),  c.combos.hex_d);
  if (server.hasArg("c_e"))  c.combos.hex_e     = parse_hex_u8(server.arg("c_e"),  c.combos.hex_e);
  if (server.hasArg("c_f"))  c.combos.hex_f     = parse_hex_u8(server.arg("c_f"),  c.combos.hex_f);

  send_json_ok(true);
}

static void handle_send_key() {
  if (server.arg("clear_sniff") == "1") {
    bus.clear_sniffed_cmd();
    send_json_ok(true);
    return;
  }
  if (programmer.progress().running) {
    send_json_ok(false, "Cannot send manual key while job is running.");
    return;
  }
  uint8_t k = parse_hex_u8(server.arg("key"), 0);
  if (k == 0) {
    send_json_ok(false, "Invalid hex keycode.");
    return;
  }
  bool ok = bus.send_key(k, 2);
  send_json_ok(ok, ok ? nullptr : "Bus TX busy.");
}

// ---- Wi-Fi Setup ----

static void setup_wifi() {
  WiFi.persistent(false);
  if (WIFI_STA_SSID[0] != '\0') {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_STA_SSID, WIFI_STA_PASS);
    Serial.printf("Connecting to Wi-Fi '%s'", WIFI_STA_SSID);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - t0) < 12000UL) {
      delay(250);
      Serial.print('.');
    }
    Serial.println();
    if (WiFi.status() == WL_CONNECTED) {
      Serial.printf("Connected! Web UI: http://%s/\n", WiFi.localIP().toString().c_str());
      return;
    }
    Serial.println("STA failed; falling back to AP mode.");
  }

  WiFi.mode(WIFI_AP);
  WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS);
  Serial.printf("AP ready! SSID='%s' PASS='%s' Web UI: http://%s/\n",
                WIFI_AP_SSID, WIFI_AP_PASS, WiFi.softAPIP().toString().c_str());
}

// ---- Arduino Entry Points ----

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println("\n=== Micron 8-Zone (Z8020C) Settings Programmer ===");
  Serial.printf("Locations mapped: %u (%u bytes)\n", Z8020_LOC_COUNT, Z8020_BUF_SIZE);

  bus.begin(PIN_CLK, PIN_DATA_IN, PIN_DATA_OUT, CLK_INVERTED, DATA_IN_INVERTED, DATA_OUT_INVERTED);
  programmer.begin(&bus);

  setup_wifi();

  server.on("/",                   HTTP_GET,  handle_root);
  server.on("/api/status",         HTTP_GET,  handle_status);
  server.on("/api/rows",           HTTP_GET,  handle_rows);
  server.on("/api/history",        HTTP_GET,  handle_history);
  server.on("/export.csv",         HTTP_GET,  handle_export_csv);
  server.on("/defaults.csv",       HTTP_GET,  handle_defaults_csv);
  server.on("/history.csv",        HTTP_GET,  handle_history_csv);
  server.on("/api/upload_csv",     HTTP_POST, handle_upload_done, handle_upload_chunk);
  server.on("/api/read_all",       HTTP_POST, handle_read_all);
  server.on("/api/write_defaults", HTTP_POST, handle_write_defaults);
  server.on("/api/write_csv",      HTTP_POST, handle_write_csv);
  server.on("/api/probe_read",     HTTP_POST, handle_probe_read);
  server.on("/api/probe_write",    HTTP_POST, handle_probe_write);
  server.on("/api/read_history",   HTTP_POST, handle_read_history);
  server.on("/api/read_faults",    HTTP_POST, handle_read_faults);
  server.on("/api/set_clock",      HTTP_POST, handle_set_clock);
  server.on("/api/set_auto_arm",   HTTP_POST, handle_set_auto_arm);
  server.on("/api/abort_comms",    HTTP_POST, handle_abort_comms);
  server.on("/api/user_cmd",       HTTP_POST, handle_user_cmd);
  server.on("/api/abort",          HTTP_POST, handle_abort);
  server.on("/api/config",         HTTP_POST, handle_config);
  server.on("/api/send_key",       HTTP_POST, handle_send_key);
  server.onNotFound([]() { server.send(404, "text/plain", "Not Found"); });
  server.begin();
  Serial.println("HTTP server started on port 80.");
}

void loop() {
  programmer.tick();
  server.handleClient();
}
