#pragma once
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/components/api/api_server.h"
#include "esphome/components/wifi/wifi_component.h"
#include "esphome/core/application.h"
#include "esphome/core/version.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include <atomic>
#include <mutex>
#include "page.h"

namespace dashboard {
using namespace esphome;
// HTTP runs on a different task. Only the ESPHome loop reads climate objects.
inline std::mutex lock;
inline std::string snapshot{"{}"};
inline std::atomic<bool> restart{false};
inline std::atomic<bool> online{false};
inline const char *key;

class Handler final : public AsyncWebHandler {
 public:
  bool canHandle(AsyncWebServerRequest *req) const override {
    if (!online.load()) return false;  // Leave Wi-Fi provisioning to the captive portal.
    char buf[AsyncWebServerRequest::URL_BUF_SIZE];
    const auto path = req->url_to(buf);
    return (req->method() == HTTP_GET && (path == "/" || path == "/status.json")) ||
           (req->method() == HTTP_POST && path == "/restart");
  }
  void handleRequest(AsyncWebServerRequest *req) override {
    if (req->method() == HTTP_POST) {
      const auto supplied = req->get_header("X-Restart-Key");
      if (!key || strlen(key) < 20 || !supplied || *supplied != key) {
        req->send(403, "text/plain", "Invalid restart key");
        return;
      }
      req->send(200, "text/plain", "Restarting");
      restart.store(true);
      return;
    }
    char buf[AsyncWebServerRequest::URL_BUF_SIZE];
    AsyncWebServerResponse *response;
    std::string data;
    if (req->url_to(buf) == "/") {
      response = req->beginResponse(200, "text/html; charset=utf-8",
          reinterpret_cast<const uint8_t *>(PAGE), sizeof(PAGE) - 1);
    } else {
      {
        std::lock_guard<std::mutex> guard(lock);
        data = snapshot;
      }
      response = req->beginResponse(200, "application/json", data);
    }
    response->addHeader("Cache-Control", "no-store");
    response->addHeader("X-Frame-Options", "DENY");
    response->addHeader("Referrer-Policy", "no-referrer");
    req->send(response);
  }
};

inline void start(const char *password) {
  static Handler handler;
  key = password;
  auto *server = web_server_base::global_web_server_base;
  server->init();
  server->add_handler(&handler);
}

template<typename Unit> void sample(Unit *first, Unit *second, Unit *third) {
  if (restart.exchange(false)) {
    App.safe_reboot();
    return;
  }
  auto *wifi = wifi::global_wifi_component;
  online.store(wifi->is_connected());
  if (!online.load()) return;
  char buf[280];
  snprintf(buf, sizeof(buf),
      R"({"uptime":%llu,"version":"%s","rssi":%d,"heap":%u,"api":%s,"zones":[)",
      (unsigned long long)(esp_timer_get_time() / 1000000), ESPHOME_VERSION, wifi->wifi_rssi(),
      unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
      api::global_api_server->is_connected_with_state_subscription() ? "true" : "false");
  std::string json(buf);
  const uint32_t now = millis();
  for (auto *ac : {first, second, third}) {
    const auto last = ac->last_status_ms();
    const bool fresh = last && now - last <= 15000 && std::isfinite(ac->current_temperature) &&
                       std::isfinite(ac->target_temperature);
    snprintf(buf, sizeof(buf),
        R"(%s{"age":%d,"ok":%u,"miss":%u,"mode":%d,"action":%d,"fan":%d,"room":%.1f,"target":%.1f,"confirmed":%u,"retries":%u,"failures":%u,"outages":%u})",
        ac == first ? "" : ",", fresh ? int((now - last) / 1000) : -1,
        unsigned(ac->valid_polls()), unsigned(ac->missed_polls()), int(ac->mode), int(ac->estimated_action()),
        ac->fan_mode.has_value() ? int(ac->fan_mode.value()) : -1,
        fresh ? ac->current_temperature : 0, fresh ? ac->target_temperature : 0,
        unsigned(ac->confirmed()), unsigned(ac->retries()), unsigned(ac->failures()), unsigned(ac->outages()));
    json += buf;
  }
  json += "]}";
  std::lock_guard<std::mutex> guard(lock);
  snapshot.swap(json);
}
}  // namespace dashboard
