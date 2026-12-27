#pragma once

#include "esphome/core/defines.h"

#if defined(USE_WEBSERVER) && !defined(MICRON_DISABLE_WEB_UI)

#include "esphome/components/web_server_base/web_server_base.h"
#include "micron.h"

namespace esphome {
namespace micron {

class MicronWebHandler final : public AsyncWebHandler {
 public:
  explicit MicronWebHandler(MicronComponent *micron) : micron_(micron) {}

  bool canHandle(AsyncWebServerRequest *request) const override;
  void handleRequest(AsyncWebServerRequest *request) override;
  bool isRequestHandlerTrivial() const override { return false; }

 protected:
  void handle_state_(AsyncWebServerRequest *request);
  void handle_key_(AsyncWebServerRequest *request);
  void handle_press_(AsyncWebServerRequest *request);
  void handle_partitions_(AsyncWebServerRequest *request);

  MicronComponent *micron_{nullptr};
};

}  // namespace micron
}  // namespace esphome

#endif  // defined(USE_WEBSERVER) && !defined(MICRON_DISABLE_WEB_UI)
