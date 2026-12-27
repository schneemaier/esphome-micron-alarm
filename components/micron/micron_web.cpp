#include "micron_web.h"

#if defined(USE_WEBSERVER) && !defined(MICRON_DISABLE_WEB_UI)

#include "micron_web_ui.h"
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include "esphome/core/progmem.h"

#ifdef USE_ESP8266
#include <Esp.h>
#elif defined(USE_ESP32)
#include <esp_system.h>
#endif

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>

namespace esphome {
namespace micron {

static const char *const WEB_TAG = "micron.web";

static uint32_t get_free_heap_bytes_() {
#ifdef USE_ESP8266
  return ESP.getFreeHeap();
#elif defined(USE_ESP32)
  return esp_get_free_heap_size();
#else
  return 0;
#endif
}

static bool is_web_ota_enabled_() {
#if defined(USE_WEBSERVER_OTA) && !defined(USE_WEBSERVER_OTA_DISABLED)
  return true;
#else
  return false;
#endif
}

static uint8_t parse_single_key_str_(const char *s) {
  if (s == nullptr || s[0] == '\0') return 0;
  if (s[1] == '\0') {
    return key_to_command(s[0]);
  }
  if ((s[0] == 'F' || s[0] == 'f') && s[2] == '\0') {
    if (s[1] == '1') return MICRON_KEYPAD_F1;
    if (s[1] == '2') return MICRON_KEYPAD_F2;
    if (s[1] == '3') return MICRON_KEYPAD_F3;
  }
  return 0;
}

static std::vector<uint8_t> parse_press_sequence_(const char *s) {
  std::vector<uint8_t> out;
  if (s == nullptr) return out;
  for (size_t i = 0; s[i] != '\0'; i++) {
    char c = s[i];
    if (c == ' ' || c == '\t' || c == ',' || c == '-' || c == '\r' || c == '\n') {
      continue;
    }
    if ((c == 'F' || c == 'f') && (s[i + 1] == '1' || s[i + 1] == '2' || s[i + 1] == '3')) {
      char d = s[++i];
      if (d == '1') out.push_back(MICRON_KEYPAD_F1);
      else if (d == '2') out.push_back(MICRON_KEYPAD_F2);
      else if (d == '3') out.push_back(MICRON_KEYPAD_F3);
      continue;
    }
    uint8_t cmd = key_to_command(c);
    if (cmd != 0) {
      out.push_back(cmd);
    }
  }
  return out;
}

bool MicronWebHandler::canHandle(AsyncWebServerRequest *request) const {
#ifdef USE_ESP32
  char url_buf[AsyncWebServerRequest::URL_BUF_SIZE];
  StringRef url = request->url_to(url_buf);
#else
  const auto &url = request->url();
#endif
  const auto method = request->method();

  if (method == HTTP_GET) {
    return url == ESPHOME_F("/micron/ui.js") ||
           url == ESPHOME_F("/micron/state") ||
           url == ESPHOME_F("/micron") ||
           url == ESPHOME_F("/micron/");
  }
  if (method == HTTP_POST) {
    return url == ESPHOME_F("/micron/key") ||
           url == ESPHOME_F("/micron/press") ||
           url == ESPHOME_F("/micron/partitions");
  }
  return false;
}

void MicronWebHandler::handleRequest(AsyncWebServerRequest *request) {
#ifdef USE_ESP32
  char url_buf[AsyncWebServerRequest::URL_BUF_SIZE];
  StringRef url = request->url_to(url_buf);
#else
  const auto &url = request->url();
#endif
  const auto method = request->method();

  if (method == HTTP_GET) {
    if (url == ESPHOME_F("/micron/ui.js")) {
      auto *response = request->beginResponse(
          200, ESPHOME_F("text/javascript"), MICRON_WEB_UI_JS_GZ, MICRON_WEB_UI_JS_GZ_SIZE);
      response->addHeader(ESPHOME_F("Content-Encoding"), ESPHOME_F("gzip"));
      response->addHeader(ESPHOME_F("Cache-Control"), ESPHOME_F("public, max-age=3600"));
      request->send(response);
      return;
    }
    if (url == ESPHOME_F("/micron") || url == ESPHOME_F("/micron/")) {
      auto *response = request->beginResponse(
          200, ESPHOME_F("text/html"), MICRON_WEB_INDEX_HTML, MICRON_WEB_INDEX_HTML_SIZE);
      request->send(response);
      return;
    }
    if (url == ESPHOME_F("/micron/state")) {
      this->handle_state_(request);
      return;
    }
  } else if (method == HTTP_POST) {
    if (url == ESPHOME_F("/micron/key")) {
      this->handle_key_(request);
      return;
    }
    if (url == ESPHOME_F("/micron/press")) {
      this->handle_press_(request);
      return;
    }
    if (url == ESPHOME_F("/micron/partitions")) {
      this->handle_partitions_(request);
      return;
    }
  }

  request->send(404, ESPHOME_F("text/plain"), ESPHOME_F("Not Found"));
}

void MicronWebHandler::handle_state_(AsyncWebServerRequest *request) {
  char buf[640];
  this->micron_->format_web_state_json(
      buf, sizeof(buf), App.get_name().c_str(), is_web_ota_enabled_(), get_free_heap_bytes_());
  request->send(200, ESPHOME_F("application/json"), buf);
}

void MicronWebHandler::handle_key_(AsyncWebServerRequest *request) {
  uint8_t cmd = 0;
  if (request->hasArg(ESPHOME_F("code"))) {
    const auto &arg = request->arg(ESPHOME_F("code"));
    if (arg.length() > 0) {
      char *endp = nullptr;
      unsigned long val = std::strtoul(arg.c_str(), &endp, 0);
      if (endp != arg.c_str() && val > 0 && val <= 0xFFUL) {
        cmd = static_cast<uint8_t>(val);
      }
    }
  } else if (request->hasArg(ESPHOME_F("key"))) {
    const auto &arg = request->arg(ESPHOME_F("key"));
    cmd = parse_single_key_str_(arg.c_str());
  }

  if (cmd == 0) {
    request->send(400, ESPHOME_F("application/json"), ESPHOME_F("{\"ok\":false,\"err\":\"invalid key\"}"));
    return;
  }

  MicronComponent *micron = this->micron_;
  micron->defer([micron, cmd]() { micron->write(cmd); });
  request->send(200, ESPHOME_F("application/json"), ESPHOME_F("{\"ok\":true}"));
}

void MicronWebHandler::handle_press_(AsyncWebServerRequest *request) {
  if (!request->hasArg(ESPHOME_F("keys"))) {
    request->send(400, ESPHOME_F("application/json"), ESPHOME_F("{\"ok\":false,\"err\":\"missing keys\"}"));
    return;
  }
  const auto &arg = request->arg(ESPHOME_F("keys"));
  std::vector<uint8_t> cmds = parse_press_sequence_(arg.c_str());
  if (cmds.empty()) {
    request->send(400, ESPHOME_F("application/json"), ESPHOME_F("{\"ok\":false,\"err\":\"no valid keys\"}"));
    return;
  }

  const size_t count = cmds.size();
  MicronComponent *micron = this->micron_;
  micron->defer([micron, cmds = std::move(cmds)]() { micron->write(cmds); });

  char buf[40];
  snprintf(buf, sizeof(buf), "{\"ok\":true,\"count\":%u}", static_cast<unsigned>(count));
  request->send(200, ESPHOME_F("application/json"), buf);
}

void MicronWebHandler::handle_partitions_(AsyncWebServerRequest *request) {
  MicronComponent *micron = this->micron_;
  if (request->hasArg(ESPHOME_F("reset"))) {
    micron->defer([micron]() { micron->reset_partition_mask(); });
    char buf[40];
    snprintf(buf, sizeof(buf), "{\"ok\":true,\"mask\":%u}",
             static_cast<unsigned>(micron->get_default_partition_mask() & 0x0FU));
    request->send(200, ESPHOME_F("application/json"), buf);
    return;
  }

  if (!request->hasArg(ESPHOME_F("mask"))) {
    request->send(400, ESPHOME_F("application/json"), ESPHOME_F("{\"ok\":false,\"err\":\"missing mask\"}"));
    return;
  }
  const auto &arg = request->arg(ESPHOME_F("mask"));
  char *endp = nullptr;
  unsigned long val = std::strtoul(arg.c_str(), &endp, 0);
  if (endp == arg.c_str() || val > 0x0FUL) {
    request->send(400, ESPHOME_F("application/json"), ESPHOME_F("{\"ok\":false,\"err\":\"invalid mask\"}"));
    return;
  }

  const uint8_t mask = static_cast<uint8_t>(val);
  micron->defer([micron, mask]() { micron->set_partition_mask(mask); });
  char buf[40];
  snprintf(buf, sizeof(buf), "{\"ok\":true,\"mask\":%u}", static_cast<unsigned>(mask));
  request->send(200, ESPHOME_F("application/json"), buf);
}

void MicronComponent::setup_web_ui_() {
  auto *base = web_server_base::global_web_server_base;
  if (base == nullptr) {
    ESP_LOGW(WEB_TAG, "WebServerBase not found; Micron MX-900 web UI disabled");
    return;
  }
  if (this->web_handler_ == nullptr) {
    this->web_handler_ = new MicronWebHandler(this);
    base->add_handler(this->web_handler_);
    ESP_LOGI(WEB_TAG, "Micron MX-900 Web UI registered (/micron, /micron/ui.js, /micron/state)");
  }
}

}  // namespace micron
}  // namespace esphome

#endif  // defined(USE_WEBSERVER) && !defined(MICRON_DISABLE_WEB_UI)
