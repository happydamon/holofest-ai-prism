#include "web_config_server.h"

#include <cstdio>
#include <cstring>
#include <memory>

#include <cJSON.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <mdns.h>

#include "application.h"
#include "festival_registry.h"
#include "holofest_manager.h"
#include "scene_recipe.h"

// Flash-embedded SPA HTML/CSS/JS (zero internal SRAM residency, zero external CDN).
extern const uint8_t web_config_ui_html_start[] asm("_binary_web_config_ui_html_start");
extern const uint8_t web_config_ui_html_end[] asm("_binary_web_config_ui_html_end");

namespace holofest {

namespace {
constexpr const char* kTag = "HoloFestWeb";
constexpr size_t kMaxSmallPostBytes = 512;
constexpr size_t kMaxStudioPostBytes = 6144;  // Ample for 64-pt doodle + 32x32 hex pixel JSON (~1.8KB)

struct PsramDeleter {
    void operator()(char* p) const {
        if (p != nullptr) heap_caps_free(p);
    }
};
using PsramBufPtr = std::unique_ptr<char, PsramDeleter>;
}  // namespace

WebConfigServer::~WebConfigServer() { Stop(); }

void WebConfigServer::RegisterNetworkEvents() {
    if (events_registered_) return;
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &WebConfigServer::OnNetEvent, this);
    esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED,
                               &WebConfigServer::OnNetEvent, this);
    esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_START, &WebConfigServer::OnNetEvent, this);
    events_registered_ = true;

    esp_netif_t* sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t ip_info = {};
    if (sta != nullptr && esp_netif_get_ip_info(sta, &ip_info) == ESP_OK &&
        ip_info.ip.addr != 0) {
        char ip_buf[20];
        std::snprintf(ip_buf, sizeof(ip_buf), IPSTR, IP2STR(&ip_info.ip));
        Start(ip_buf);
    }
}

void WebConfigServer::OnNetEvent(void* arg, esp_event_base_t base, int32_t id, void* data) {
    auto* self = static_cast<WebConfigServer*>(arg);
    if (self == nullptr) return;

    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP && data != nullptr) {
        const auto* event = static_cast<const ip_event_got_ip_t*>(data);
        char ip_buf[20];
        std::snprintf(ip_buf, sizeof(ip_buf), IPSTR, IP2STR(&event->ip_info.ip));
        std::string ip_str(ip_buf);
        Application::GetInstance().Schedule([self, ip_str = std::move(ip_str)]() {
            self->Start(ip_str);
        });
    } else if (base == WIFI_EVENT &&
               (id == WIFI_EVENT_STA_DISCONNECTED || id == WIFI_EVENT_AP_START)) {
        Application::GetInstance().Schedule([self]() { self->Stop(); });
    }
}

void WebConfigServer::StartMdns() {
    if (mdns_started_) return;
    esp_err_t err = mdns_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGW(kTag, "mdns_init failed: %s", esp_err_to_name(err));
        return;
    }
    mdns_hostname_set("holofest");
    mdns_instance_name_set("HoloFest 浮光节令");
    mdns_service_add("HoloFest Web Studio", "_http", "_tcp", 80, nullptr, 0);
    mdns_started_ = true;
    ESP_LOGI(kTag, "mDNS started: http://holofest.local");
}

void WebConfigServer::StopMdns() {
    if (!mdns_started_) return;
    mdns_service_remove("_http", "_tcp");
    mdns_free();
    mdns_started_ = false;
}

void WebConfigServer::Start(const std::string& ip_addr) {
    std::lock_guard<std::mutex> lock(mutex_);
    ip_addr_ = ip_addr;

    wifi_mode_t mode = WIFI_MODE_NULL;
    if (esp_wifi_get_mode(&mode) == ESP_OK &&
        (mode == WIFI_MODE_AP || mode == WIFI_MODE_APSTA)) {
        ESP_LOGI(kTag, "Skipping WebConfigServer in AP config mode");
        return;
    }

    if (server_ != nullptr) {
        ESP_LOGI(kTag, "WebConfigServer already active at http://%s", ip_addr_.c_str());
        return;
    }

    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.server_port = 80;
    cfg.max_open_sockets = 4;
    cfg.stack_size = 6144;
    cfg.task_priority = 3;
    cfg.lru_purge_enable = true;
    cfg.max_uri_handlers = 18;

    esp_err_t err = httpd_start(&server_, &cfg);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "httpd_start failed: %s", esp_err_to_name(err));
        server_ = nullptr;
        return;
    }

    static const httpd_uri_t kRoutes[] = {
        {"/", HTTP_GET, HandleIndex, nullptr},
        {"/api/status", HTTP_GET, HandleGetStatus, nullptr},
        {"/api/recipe", HTTP_GET, HandleGetRecipe, nullptr},
        {"/api/theme", HTTP_POST, HandlePostTheme, nullptr},
        {"/api/effect", HTTP_POST, HandlePostEffect, nullptr},
        {"/api/display", HTTP_POST, HandlePostDisplay, nullptr},
        {"/api/volume", HTTP_POST, HandlePostVolume, nullptr},
        {"/api/sensors", HTTP_POST, HandlePostSensors, nullptr},
        {"/api/custom_day", HTTP_POST, HandlePostCustomDay, nullptr},
        {"/api/studio/preview", HTTP_POST, HandlePostStudioPreview, nullptr},
        {"/api/studio/save", HTTP_POST, HandlePostStudioSave, nullptr},
        {"/api/studio/delete", HTTP_POST, HandlePostStudioDelete, nullptr},
        {"/api/view", HTTP_POST, HandlePostView, nullptr},
        {"/api/display_mode", HTTP_POST, HandlePostDisplayMode, nullptr},
        {"/api/weather/config", HTTP_POST, HandlePostWeatherConfig, nullptr},
        {"/api/weather/preview", HTTP_POST, HandlePostWeatherPreview, nullptr},
    };
    for (const auto& r : kRoutes) {
        httpd_register_uri_handler(server_, &r);
    }

    StartMdns();
    running_.store(true);
    ESP_LOGI(kTag, "HoloFest Studio ready: http://%s and http://holofest.local", ip_addr_.c_str());
}

void WebConfigServer::Stop() {
    std::lock_guard<std::mutex> lock(mutex_);
    running_.store(false);
    StopMdns();
    if (server_ != nullptr) {
        httpd_stop(server_);
        server_ = nullptr;
        ESP_LOGI(kTag, "WebConfigServer stopped");
    }
    ip_addr_.clear();
}

std::string WebConfigServer::IpAddress() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return ip_addr_;
}

std::string WebConfigServer::IpUrl() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return ip_addr_.empty() ? std::string() : ("http://" + ip_addr_);
}

char* WebConfigServer::ReadBodyPsram(httpd_req_t* req, size_t max_bytes) {
    if (req->content_len <= 0 || static_cast<size_t>(req->content_len) > max_bytes) {
        return nullptr;
    }
    const size_t total = static_cast<size_t>(req->content_len);
    // Explicitly prefer PSRAM so DIY JSON / 32x32 pixel uploads never pressure internal SRAM!
    char* buf = static_cast<char*>(heap_caps_malloc(total + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (buf == nullptr) {
        buf = static_cast<char*>(heap_caps_malloc(total + 1, MALLOC_CAP_8BIT));
    }
    if (buf == nullptr) {
        return nullptr;
    }

    size_t received = 0;
    while (received < total) {
        int ret = httpd_req_recv(req, buf + received, total - received);
        if (ret <= 0) {
            if (ret == HTTPD_SOCK_ERR_TIMEOUT) continue;
            heap_caps_free(buf);
            return nullptr;
        }
        received += static_cast<size_t>(ret);
    }
    buf[total] = '\0';
    return buf;
}

esp_err_t WebConfigServer::SendJsonOk(httpd_req_t* req, const char* json_str) {
    httpd_resp_set_type(req, "application/json; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, json_str);
}

esp_err_t WebConfigServer::HandleIndex(httpd_req_t* req) {
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    const size_t len = static_cast<size_t>(web_config_ui_html_end - web_config_ui_html_start);
    return httpd_resp_send(req, reinterpret_cast<const char*>(web_config_ui_html_start),
                           static_cast<ssize_t>(len));
}

esp_err_t WebConfigServer::HandleGetStatus(httpd_req_t* req) {
    cJSON* root = HoloFestManager::GetInstance().BuildWebStatusJson();
    if (root == nullptr) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "OOM");
        return ESP_FAIL;
    }
    char* text = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (text == nullptr) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON encode failed");
        return ESP_FAIL;
    }
    esp_err_t err = SendJsonOk(req, text);
    cJSON_free(text);
    return err;
}

esp_err_t WebConfigServer::HandleGetRecipe(httpd_req_t* req) {
    char query[64] = {};
    char slot_val[24] = "active";
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK) {
        httpd_query_key_value(query, "slot", slot_val, sizeof(slot_val));
    }
    cJSON* root = HoloFestManager::GetInstance().BuildRecipeJson(slot_val);
    if (root == nullptr) {
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "Slot empty");
        return ESP_FAIL;
    }
    char* text = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (text == nullptr) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON encode failed");
        return ESP_FAIL;
    }
    esp_err_t err = SendJsonOk(req, text);
    cJSON_free(text);
    return err;
}

esp_err_t WebConfigServer::HandlePostTheme(httpd_req_t* req) {
    PsramBufPtr body(ReadBodyPsram(req, kMaxSmallPostBytes));
    if (!body) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid body");
        return ESP_FAIL;
    }
    cJSON* root = cJSON_Parse(body.get());
    if (root == nullptr) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
        return ESP_FAIL;
    }
    const cJSON* tid = cJSON_GetObjectItemCaseSensitive(root, "theme_id");
    bool ok = false;
    if (cJSON_IsString(tid) && tid->valuestring != nullptr) {
        ok = HoloFestManager::GetInstance().SwitchTheme(tid->valuestring);
    }
    cJSON_Delete(root);
    return SendJsonOk(req, ok ? "{\"ok\":true}" : "{\"ok\":false}");
}

esp_err_t WebConfigServer::HandlePostEffect(httpd_req_t* req) {
    PsramBufPtr body(ReadBodyPsram(req, kMaxSmallPostBytes));
    if (!body) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid body");
        return ESP_FAIL;
    }
    cJSON* root = cJSON_Parse(body.get());
    if (root == nullptr) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
        return ESP_FAIL;
    }
    const cJSON* eff = cJSON_GetObjectItemCaseSensitive(root, "effect");
    bool ok = false;
    if (cJSON_IsString(eff) && eff->valuestring != nullptr) {
        EffectType t = FestivalRegistry::ParseEffect(eff->valuestring);
        if (t != EffectType::kNone) {
            HoloFestManager::GetInstance().TriggerEffect(t, true);
            ok = true;
        }
    }
    cJSON_Delete(root);
    return SendJsonOk(req, ok ? "{\"ok\":true}" : "{\"ok\":false}");
}

esp_err_t WebConfigServer::HandlePostDisplay(httpd_req_t* req) {
    PsramBufPtr body(ReadBodyPsram(req, kMaxSmallPostBytes));
    if (!body) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid body");
        return ESP_FAIL;
    }
    cJSON* root = cJSON_Parse(body.get());
    if (root == nullptr) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
        return ESP_FAIL;
    }
    auto cur = HoloFestManager::GetInstance().GetSettings();
    const cJSON* sr = cJSON_GetObjectItemCaseSensitive(root, "screen_rotation");
    const cJSON* mx = cJSON_GetObjectItemCaseSensitive(root, "mirror_x");
    const cJSON* my = cJSON_GetObjectItemCaseSensitive(root, "mirror_y");
    const cJSON* bri = cJSON_GetObjectItemCaseSensitive(root, "brightness");
    const cJSON* bi = cJSON_GetObjectItemCaseSensitive(root, "burn_in_protect");
    const cJSON* st = cJSON_GetObjectItemCaseSensitive(root, "stage_active");
    const cJSON* hm = cJSON_GetObjectItemCaseSensitive(root, "hud_mode");
    const cJSON* hh = cJSON_GetObjectItemCaseSensitive(root, "hud_auto_hide");
    const cJSON* vol = cJSON_GetObjectItemCaseSensitive(root, "volume");

    const int screen_rot = cJSON_IsNumber(sr) ? sr->valueint : cur.screen_rotation;
    const bool mirror_x = cJSON_IsBool(mx) ? cJSON_IsTrue(mx) : cur.mirror_x;
    const bool mirror_y = cJSON_IsBool(my) ? cJSON_IsTrue(my) : cur.mirror_y;
    const uint8_t brightness =
        cJSON_IsNumber(bri) ? static_cast<uint8_t>(bri->valueint) : cur.brightness;
    const bool burn_in = cJSON_IsBool(bi) ? cJSON_IsTrue(bi) : cur.burn_in_protect;
    const bool stage_active = cJSON_IsBool(st) ? cJSON_IsTrue(st) : cur.stage_active;
    std::string hud_mode = cur.hud_mode;
    if (cJSON_IsString(hm) && hm->valuestring != nullptr) {
        hud_mode = hm->valuestring;
    } else if (cJSON_IsBool(hh)) {
        hud_mode = cJSON_IsTrue(hh) ? "auto_hide" : "always";
    }
    const bool has_vol = cJSON_IsNumber(vol);
    const int vol_val = has_vol ? vol->valueint : -1;
    cJSON_Delete(root);

    HoloFestManager::GetInstance().ApplyDisplaySettings(mirror_x, mirror_y, brightness, burn_in,
                                                        stage_active, hud_mode, screen_rot);
    if (has_vol) {
        HoloFestManager::GetInstance().SetOutputVolume(vol_val, true);
    }
    return SendJsonOk(req, "{\"ok\":true}");
}

esp_err_t WebConfigServer::HandlePostVolume(httpd_req_t* req) {
    PsramBufPtr body(ReadBodyPsram(req, kMaxSmallPostBytes));
    if (!body) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid body");
        return ESP_FAIL;
    }
    cJSON* root = cJSON_Parse(body.get());
    if (root == nullptr) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
        return ESP_FAIL;
    }
    const cJSON* jv = cJSON_GetObjectItemCaseSensitive(root, "volume");
    const cJSON* jd = cJSON_GetObjectItemCaseSensitive(root, "delta");
    int final_vol = HoloFestManager::GetInstance().GetOutputVolume();
    if (cJSON_IsNumber(jv)) {
        final_vol = HoloFestManager::GetInstance().SetOutputVolume(jv->valueint, true);
    } else if (cJSON_IsNumber(jd)) {
        final_vol = HoloFestManager::GetInstance().AdjustOutputVolume(jd->valueint);
    }
    cJSON_Delete(root);
    char resp[48];
    std::snprintf(resp, sizeof(resp), "{\"ok\":true,\"volume\":%d}", final_vol);
    return SendJsonOk(req, resp);
}

esp_err_t WebConfigServer::HandlePostSensors(httpd_req_t* req) {
    PsramBufPtr body(ReadBodyPsram(req, kMaxSmallPostBytes));
    if (!body) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid body");
        return ESP_FAIL;
    }
    cJSON* root = cJSON_Parse(body.get());
    if (root == nullptr) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
        return ESP_FAIL;
    }
    auto cur = HoloFestManager::GetInstance().GetSettings();
    const cJSON* te = cJSON_GetObjectItemCaseSensitive(root, "tap_enabled");
    const cJSON* ts = cJSON_GetObjectItemCaseSensitive(root, "tap_sensitivity");
    const cJSON* be = cJSON_GetObjectItemCaseSensitive(root, "blow_enabled");
    const cJSON* bs = cJSON_GetObjectItemCaseSensitive(root, "blow_sensitivity");

    const bool tap_on = cJSON_IsBool(te) ? cJSON_IsTrue(te) : cur.tap_enabled;
    const int tap_s = cJSON_IsNumber(ts) ? ts->valueint : cur.tap_sensitivity;
    const bool blow_on = cJSON_IsBool(be) ? cJSON_IsTrue(be) : cur.blow_enabled;
    const int blow_s = cJSON_IsNumber(bs) ? bs->valueint : cur.blow_sensitivity;
    cJSON_Delete(root);

    HoloFestManager::GetInstance().ApplySensorSettings(tap_on, tap_s, blow_on, blow_s);
    return SendJsonOk(req, "{\"ok\":true}");
}

esp_err_t WebConfigServer::HandlePostCustomDay(httpd_req_t* req) {
    PsramBufPtr body(ReadBodyPsram(req, kMaxSmallPostBytes));
    if (!body) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid body");
        return ESP_FAIL;
    }
    cJSON* root = cJSON_Parse(body.get());
    if (root == nullptr) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
        return ESP_FAIL;
    }
    auto cur = HoloFestManager::GetInstance().GetSettings();
    const cJSON* en = cJSON_GetObjectItemCaseSensitive(root, "enabled");
    const cJSON* mo = cJSON_GetObjectItemCaseSensitive(root, "month");
    const cJSON* dy = cJSON_GetObjectItemCaseSensitive(root, "day");
    const cJSON* nm = cJSON_GetObjectItemCaseSensitive(root, "name");

    const bool enabled = cJSON_IsBool(en) ? cJSON_IsTrue(en) : cur.custom_day_enabled;
    const int month = cJSON_IsNumber(mo) ? mo->valueint : cur.custom_day_month;
    const int day = cJSON_IsNumber(dy) ? dy->valueint : cur.custom_day_day;
    const std::string name =
        (cJSON_IsString(nm) && nm->valuestring != nullptr) ? nm->valuestring : cur.custom_day_name;
    cJSON_Delete(root);

    HoloFestManager::GetInstance().ApplyCustomDaySettings(enabled, month, day, name);
    return SendJsonOk(req, "{\"ok\":true}");
}

esp_err_t WebConfigServer::HandlePostStudioPreview(httpd_req_t* req) {
    PsramBufPtr body(ReadBodyPsram(req, kMaxStudioPostBytes));
    if (!body) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Payload too large or empty");
        return ESP_FAIL;
    }
    cJSON* root = cJSON_Parse(body.get());
    body.reset();  // Free raw body immediately before dispatching!
    if (root == nullptr) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
        return ESP_FAIL;
    }
    const cJSON* recipe_obj = cJSON_GetObjectItemCaseSensitive(root, "recipe");
    auto recipe = std::make_shared<SceneRecipe>();
    const bool ok = SceneRecipe::FromJson(recipe_obj ? recipe_obj : root, *recipe);
    cJSON_Delete(root);
    if (!ok) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid SceneRecipe");
        return ESP_FAIL;
    }
    HoloFestManager::GetInstance().PreviewRecipe(std::move(recipe));
    return SendJsonOk(req, "{\"ok\":true}");
}

esp_err_t WebConfigServer::HandlePostStudioSave(httpd_req_t* req) {
    PsramBufPtr body(ReadBodyPsram(req, kMaxStudioPostBytes));
    if (!body) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Payload too large or empty");
        return ESP_FAIL;
    }
    cJSON* root = cJSON_Parse(body.get());
    body.reset();
    if (root == nullptr) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
        return ESP_FAIL;
    }
    const cJSON* j_slot = cJSON_GetObjectItemCaseSensitive(root, "slot");
    const cJSON* j_act = cJSON_GetObjectItemCaseSensitive(root, "activate");
    const cJSON* j_rec = cJSON_GetObjectItemCaseSensitive(root, "recipe");

    const int slot = cJSON_IsNumber(j_slot) ? j_slot->valueint : 1;
    const bool activate = cJSON_IsBool(j_act) ? cJSON_IsTrue(j_act) : true;
    auto recipe = std::make_shared<SceneRecipe>();
    const bool parsed = SceneRecipe::FromJson(j_rec ? j_rec : root, *recipe);
    cJSON_Delete(root);
    if (!parsed || slot < 1 || slot > SceneSlotStore::kSlotCount) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid slot or recipe");
        return ESP_FAIL;
    }

    const bool saved =
        HoloFestManager::GetInstance().SaveRecipeToSlot(slot, std::move(recipe), activate);
    return SendJsonOk(req, saved ? "{\"ok\":true}" : "{\"ok\":false}");
}

esp_err_t WebConfigServer::HandlePostStudioDelete(httpd_req_t* req) {
    PsramBufPtr body(ReadBodyPsram(req, kMaxSmallPostBytes));
    if (!body) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid body");
        return ESP_FAIL;
    }
    cJSON* root = cJSON_Parse(body.get());
    if (root == nullptr) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
        return ESP_FAIL;
    }
    const cJSON* j_slot = cJSON_GetObjectItemCaseSensitive(root, "slot");
    const int slot = cJSON_IsNumber(j_slot) ? j_slot->valueint : 0;
    cJSON_Delete(root);
    const bool ok = HoloFestManager::GetInstance().DeleteSlot(slot);
    return SendJsonOk(req, ok ? "{\"ok\":true}" : "{\"ok\":false}");
}

esp_err_t WebConfigServer::HandlePostView(httpd_req_t* req) {
    PsramBufPtr body(ReadBodyPsram(req, kMaxSmallPostBytes));
    if (!body) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid body");
        return ESP_FAIL;
    }
    cJSON* root = cJSON_Parse(body.get());
    if (root == nullptr) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
        return ESP_FAIL;
    }
    const cJSON* jv = cJSON_GetObjectItemCaseSensitive(root, "view");
    bool ok = false;
    if (cJSON_IsString(jv) && jv->valuestring != nullptr) {
        ok = HoloFestManager::GetInstance().SwitchView(jv->valuestring, true);
    }
    cJSON_Delete(root);
    return SendJsonOk(req, ok ? "{\"ok\":true}" : "{\"ok\":false}");
}

esp_err_t WebConfigServer::HandlePostDisplayMode(httpd_req_t* req) {
    PsramBufPtr body(ReadBodyPsram(req, kMaxSmallPostBytes));
    if (!body) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid body");
        return ESP_FAIL;
    }
    cJSON* root = cJSON_Parse(body.get());
    if (root == nullptr) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
        return ESP_FAIL;
    }
    const cJSON* jm = cJSON_GetObjectItemCaseSensitive(root, "mode");
    const cJSON* ji = cJSON_GetObjectItemCaseSensitive(root, "interval_sec");
    const cJSON* jvp = cJSON_GetObjectItemCaseSensitive(root, "voice_pet_enabled");
    bool ok = false;
    if (cJSON_IsBool(jvp)) {
        HoloFestManager::GetInstance().SetVoicePetEnabled(cJSON_IsTrue(jvp));
        ok = true;
    }
    if (cJSON_IsString(jm) && jm->valuestring != nullptr) {
        const int sec = cJSON_IsNumber(ji) ? ji->valueint : -1;
        ok = HoloFestManager::GetInstance().SetDisplayMode(jm->valuestring, sec);
    }
    cJSON_Delete(root);
    return SendJsonOk(req, ok ? "{\"ok\":true}" : "{\"ok\":false}");
}

esp_err_t WebConfigServer::HandlePostWeatherConfig(httpd_req_t* req) {
    PsramBufPtr body(ReadBodyPsram(req, kMaxSmallPostBytes));
    if (!body) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid body");
        return ESP_FAIL;
    }
    cJSON* root = cJSON_Parse(body.get());
    if (root == nullptr) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
        return ESP_FAIL;
    }
    const cJSON* jcity = cJSON_GetObjectItemCaseSensitive(root, "city");
    const cJSON* jmanual = cJSON_GetObjectItemCaseSensitive(root, "use_manual_coords");
    const cJSON* jlat = cJSON_GetObjectItemCaseSensitive(root, "lat");
    const cJSON* jlon = cJSON_GetObjectItemCaseSensitive(root, "lon");
    const cJSON* jref = cJSON_GetObjectItemCaseSensitive(root, "refresh");

    const bool refresh_only =
        (!cJSON_IsString(jcity) && !cJSON_IsBool(jmanual) && cJSON_IsTrue(jref));
    bool ok = true;
    if (refresh_only) {
        HoloFestManager::GetInstance().RequestWeatherRefresh();
    } else {
        auto cur = HoloFestManager::GetInstance().GetSettings();
        const std::string city =
            (cJSON_IsString(jcity) && jcity->valuestring != nullptr) ? jcity->valuestring : cur.weather_city;
        const bool manual =
            cJSON_IsBool(jmanual) ? cJSON_IsTrue(jmanual) : cur.weather_use_manual_coords;
        const double lat = cJSON_IsNumber(jlat) ? jlat->valuedouble : cur.weather_lat;
        const double lon = cJSON_IsNumber(jlon) ? jlon->valuedouble : cur.weather_lon;
        const bool do_ref = !cJSON_IsBool(jref) || cJSON_IsTrue(jref);
        ok = HoloFestManager::GetInstance().SetWeatherCity(city, manual, lat, lon, do_ref);
    }
    cJSON_Delete(root);
    return SendJsonOk(req, ok ? "{\"ok\":true}" : "{\"ok\":false}");
}

esp_err_t WebConfigServer::HandlePostWeatherPreview(httpd_req_t* req) {
    PsramBufPtr body(ReadBodyPsram(req, kMaxSmallPostBytes));
    if (!body) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid body");
        return ESP_FAIL;
    }
    cJSON* root = cJSON_Parse(body.get());
    if (root == nullptr) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
        return ESP_FAIL;
    }
    const cJSON* jc = cJSON_GetObjectItemCaseSensitive(root, "condition");
    bool ok = false;
    if (cJSON_IsString(jc) && jc->valuestring != nullptr) {
        ok = HoloFestManager::GetInstance().PreviewWeather(jc->valuestring);
    }
    cJSON_Delete(root);
    return SendJsonOk(req, ok ? "{\"ok\":true}" : "{\"ok\":false}");
}

}  // namespace holofest
