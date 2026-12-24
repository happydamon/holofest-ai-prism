#ifndef HOLOFEST_WEB_CONFIG_SERVER_H
#define HOLOFEST_WEB_CONFIG_SERVER_H

#include <atomic>
#include <cstddef>
#include <mutex>
#include <string>

#include <esp_event.h>
#include <esp_http_server.h>

namespace holofest {

// Local LAN Web Settings & HoloFest Studio Server (esp_http_server + mDNS holofest.local).
// - Starts ONLY after Wi-Fi STA connects and gets an IP (NEVER in provisioning AP mode).
// - Serves SPA HTML/CSS/JS directly from Flash rodata (EMBED_FILES), zero external CDN.
// - Large DIY JSON / 32x32 pixel payloads are received into PSRAM buffers and freed immediately.
class WebConfigServer {
public:
    ~WebConfigServer();

    void RegisterNetworkEvents();
    void Start(const std::string& ip_addr);
    void Stop();

    bool IsRunning() const { return running_.load(); }
    std::string IpAddress() const;
    std::string MdnsUrl() const { return "http://holofest.local"; }
    std::string IpUrl() const;

private:
    static void OnNetEvent(void* arg, esp_event_base_t base, int32_t id, void* data);

    static esp_err_t HandleIndex(httpd_req_t* req);
    static esp_err_t HandleGetStatus(httpd_req_t* req);
    static esp_err_t HandleGetRecipe(httpd_req_t* req);
    static esp_err_t HandlePostTheme(httpd_req_t* req);
    static esp_err_t HandlePostEffect(httpd_req_t* req);
    static esp_err_t HandlePostDisplay(httpd_req_t* req);
    static esp_err_t HandlePostVolume(httpd_req_t* req);
    static esp_err_t HandlePostSensors(httpd_req_t* req);
    static esp_err_t HandlePostCustomDay(httpd_req_t* req);
    static esp_err_t HandlePostStudioPreview(httpd_req_t* req);
    static esp_err_t HandlePostStudioSave(httpd_req_t* req);
    static esp_err_t HandlePostStudioDelete(httpd_req_t* req);
    static esp_err_t HandlePostView(httpd_req_t* req);
    static esp_err_t HandlePostDisplayMode(httpd_req_t* req);
    static esp_err_t HandlePostWeatherConfig(httpd_req_t* req);
    static esp_err_t HandlePostWeatherPreview(httpd_req_t* req);

    // Allocates temporary receive buffer in PSRAM (fallback heap), null-terminated; caller frees via heap_caps_free.
    static char* ReadBodyPsram(httpd_req_t* req, size_t max_bytes);
    static esp_err_t SendJsonOk(httpd_req_t* req, const char* json_str);

    void StartMdns();
    void StopMdns();

    httpd_handle_t server_ = nullptr;
    bool events_registered_ = false;
    bool mdns_started_ = false;
    std::atomic<bool> running_{false};
    mutable std::mutex mutex_;
    std::string ip_addr_;
};

}  // namespace holofest

#endif  // HOLOFEST_WEB_CONFIG_SERVER_H
