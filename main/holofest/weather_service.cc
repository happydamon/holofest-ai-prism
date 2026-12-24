#include "weather_service.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

#include <cJSON.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_timer.h>
#include <esp_wifi.h>

#include "application.h"
#include "board.h"
#include "device_state.h"

namespace holofest {

namespace {

constexpr const char* kTag = "HoloFestWx";
constexpr uint32_t kRefreshIntervalMs = 30u * 60u * 1000u;  // 30 minutes
constexpr uint32_t kRetryIntervalMs = 90u * 1000u;          // 90s retry on transient failure
constexpr uint32_t kTaskStackBytes = 6144;
constexpr UBaseType_t kTaskPriority = 2;  // Strictly lower than audio/LVGL/Wi-Fi

struct BuiltinCity {
    const char* zh;
    const char* en;
    double lat;
    double lon;
};

constexpr BuiltinCity kBuiltinCities[] = {
    {"北京", "beijing", 39.9042, 116.4074},
    {"上海", "shanghai", 31.2304, 121.4737},
    {"广州", "guangzhou", 23.1291, 113.2644},
    {"深圳", "shenzhen", 22.5431, 114.0579},
    {"杭州", "hangzhou", 30.2741, 120.1551},
    {"成都", "chengdu", 30.5728, 104.0668},
    {"重庆", "chongqing", 29.5630, 106.5516},
    {"武汉", "wuhan", 30.5928, 114.3055},
    {"南京", "nanjing", 32.0603, 118.7969},
    {"西安", "xian", 34.3416, 108.9398},
    {"郑州", "zhengzhou", 34.7466, 113.6253},
    {"天津", "tianjin", 39.3434, 117.3616},
    {"苏州", "suzhou", 31.2989, 120.5853},
    {"长沙", "changsha", 28.2282, 112.9388},
    {"沈阳", "shenyang", 41.8057, 123.4315},
    {"青岛", "qingdao", 36.0671, 120.3826},
    {"大连", "dalian", 38.9140, 121.6147},
    {"宁波", "ningbo", 29.8683, 121.5440},
    {"厦门", "xiamen", 24.4798, 118.0894},
    {"福州", "fuzhou", 26.0745, 119.2965},
    {"济南", "jinan", 36.6512, 117.1201},
    {"合肥", "hefei", 31.8206, 117.2272},
    {"昆明", "kunming", 25.0389, 102.7183},
    {"哈尔滨", "harbin", 45.8038, 126.5349},
    {"长春", "changchun", 43.8171, 125.3235},
    {"石家庄", "shijiazhuang", 38.0428, 114.5149},
    {"太原", "taiyuan", 37.8706, 112.5489},
    {"南昌", "nanchang", 28.6829, 115.8582},
    {"南宁", "nanning", 22.8170, 108.3665},
    {"贵阳", "guiyang", 26.6470, 106.6302},
    {"海口", "haikou", 20.0440, 110.1999},
    {"三亚", "sanya", 18.2528, 109.5119},
    {"兰州", "lanzhou", 36.0611, 103.8343},
    {"银川", "yinchuan", 38.4872, 106.2309},
    {"西宁", "xining", 36.6171, 101.7782},
    {"乌鲁木齐", "urumqi", 43.8256, 87.6168},
    {"拉萨", "lhasa", 29.6520, 91.1721},
    {"呼和浩特", "hohhot", 40.8424, 111.7492},
    {"无锡", "wuxi", 31.4912, 120.3119},
    {"佛山", "foshan", 23.0215, 113.1214},
    {"东莞", "dongguan", 23.0207, 113.7518},
    {"珠海", "zhuhai", 22.2710, 113.5767},
    {"香港", "hongkong", 22.3193, 114.1694},
    {"澳门", "macau", 22.1987, 113.5439},
    {"台北", "taipei", 25.0330, 121.5654},
};

std::string TrimCitySuffix(const std::string& input) {
    std::string s = input;
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
    // Strip trailing "市" so "郑州市" matches "郑州"
    static constexpr const char* kShi = "市";
    const size_t shi_len = std::strlen(kShi);
    if (s.size() > shi_len && s.compare(s.size() - shi_len, shi_len, kShi) == 0) {
        s.resize(s.size() - shi_len);
    }
    return s;
}

std::string ToLowerAscii(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        if (c == ' ' || c == '-' || c == '_') continue;
        out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

bool IsStaReadyNow() {
    wifi_mode_t mode = WIFI_MODE_NULL;
    if (esp_wifi_get_mode(&mode) == ESP_OK && (mode == WIFI_MODE_AP || mode == WIFI_MODE_APSTA)) {
        return false;
    }
    esp_netif_t* sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t ip_info = {};
    return sta != nullptr && esp_netif_get_ip_info(sta, &ip_info) == ESP_OK && ip_info.ip.addr != 0;
}

}  // namespace

WeatherService::~WeatherService() { Stop(); }

void WeatherService::Initialize(const std::string& city, double lat, double lon,
                                bool use_manual_coords, UpdateCallback on_updated) {
    std::lock_guard<std::mutex> lock(mutex_);
    cfg_city_ = city.empty() ? "北京" : city;
    cfg_lat_ = std::clamp(lat, -90.0, 90.0);
    cfg_lon_ = std::clamp(lon, -180.0, 180.0);
    cfg_manual_coords_ = use_manual_coords;
    need_geocode_ = false;
    data_.city = cfg_city_;
    data_.lat = cfg_lat_;
    data_.lon = cfg_lon_;
    on_updated_ = std::move(on_updated);
}

void WeatherService::Start() {
    if (running_.load()) return;

    if (!events_registered_) {
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &WeatherService::OnNetEvent, this);
        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED,
                                   &WeatherService::OnNetEvent, this);
        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_START, &WeatherService::OnNetEvent,
                                   this);
        events_registered_ = true;
    }

    sta_connected_.store(IsStaReadyNow());
    running_.store(true);

    if (task_handle_ == nullptr) {
        BaseType_t ok = xTaskCreate(&WeatherService::TaskEntry, "holo_weather", kTaskStackBytes,
                                    this, kTaskPriority, &task_handle_);
        if (ok != pdPASS) {
            ESP_LOGE(kTag, "Failed to create weather task");
            running_.store(false);
            task_handle_ = nullptr;
            return;
        }
    }
    if (sta_connected_.load()) {
        RequestRefresh();
    }
    ESP_LOGI(kTag, "WeatherService started (city=%s, sta=%d)", cfg_city_.c_str(),
             sta_connected_.load() ? 1 : 0);
}

void WeatherService::Stop() {
    running_.store(false);
    if (task_handle_ != nullptr) {
        xTaskNotifyGive(task_handle_);
        for (int i = 0; i < 20 && task_handle_ != nullptr; ++i) {
            vTaskDelay(pdMS_TO_TICKS(50));
        }
    }
}

void WeatherService::OnNetEvent(void* arg, esp_event_base_t base, int32_t id, void* /*data*/) {
    auto* self = static_cast<WeatherService*>(arg);
    if (self == nullptr) return;
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        self->sta_connected_.store(true);
        self->RequestRefresh();
    } else if (base == WIFI_EVENT &&
               (id == WIFI_EVENT_STA_DISCONNECTED || id == WIFI_EVENT_AP_START)) {
        self->sta_connected_.store(false);
    }
}

void WeatherService::SetLocation(const std::string& city, double lat, double lon,
                                 bool use_manual_coords, bool trigger_refresh) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const std::string clean_city = city.empty() ? "北京" : TrimCitySuffix(city);
        cfg_city_ = clean_city;
        cfg_manual_coords_ = use_manual_coords;
        if (use_manual_coords) {
            cfg_lat_ = std::clamp(lat, -90.0, 90.0);
            cfg_lon_ = std::clamp(lon, -180.0, 180.0);
            need_geocode_ = false;
        } else {
            double bl = 0.0, bo = 0.0;
            std::string canonical;
            if (LookupBuiltinChineseCity(clean_city, bl, bo, canonical)) {
                cfg_city_ = canonical;
                cfg_lat_ = bl;
                cfg_lon_ = bo;
                need_geocode_ = false;
            } else {
                // Unknown city: will geocode online via Open-Meteo Geocoding API on background task!
                if (std::isfinite(lat) && std::isfinite(lon) && (lat != 0.0 || lon != 0.0)) {
                    cfg_lat_ = std::clamp(lat, -90.0, 90.0);
                    cfg_lon_ = std::clamp(lon, -180.0, 180.0);
                }
                need_geocode_ = true;
            }
        }
        data_.city = cfg_city_;
        data_.lat = cfg_lat_;
        data_.lon = cfg_lon_;
    }
    if (trigger_refresh) {
        RequestRefresh();
    }
}

void WeatherService::RequestRefresh() {
    refresh_requested_.store(true);
    if (task_handle_ != nullptr) {
        xTaskNotifyGive(task_handle_);
    }
}

WeatherData WeatherService::GetData() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return data_;
}

void WeatherService::TaskEntry(void* arg) {
    auto* self = static_cast<WeatherService*>(arg);
    if (self != nullptr) {
        self->RunLoop();
    }
    if (self != nullptr) {
        self->task_handle_ = nullptr;
    }
    vTaskDelete(nullptr);
}

void WeatherService::RunLoop() {
    // Brief startup grace so OTA / MQTT / AFE settle first without competing for TLS memory.
    vTaskDelay(pdMS_TO_TICKS(5000));

    int64_t next_fetch_ms = 0;
    while (running_.load()) {
        const int64_t now_ms = esp_timer_get_time() / 1000;
        const bool due = refresh_requested_.load() || (next_fetch_ms > 0 && now_ms >= next_fetch_ms) ||
                         (next_fetch_ms == 0);

        if (sta_connected_.load() && due && IsStaReadyNow()) {
            // Audio priority: strictly defer network fetch while xiaozhi is in active voice dialogue!
            const auto dev_state = Application::GetInstance().GetDeviceState();
            if (dev_state == kDeviceStateListening || dev_state == kDeviceStateSpeaking ||
                dev_state == kDeviceStateConnecting) {
                vTaskDelay(pdMS_TO_TICKS(2000));
                continue;
            }

            refresh_requested_.store(false);
            const bool ok = PerformFetch();
            const int64_t after_ms = esp_timer_get_time() / 1000;
            next_fetch_ms = after_ms + (ok ? kRefreshIntervalMs : kRetryIntervalMs);
        }

        const uint32_t wait_ms = sta_connected_.load() ? 15000u : 5000u;
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(wait_ms));
    }
}

bool WeatherService::PerformFetch() {
    std::string city;
    double lat = 39.9042;
    double lon = 116.4074;
    bool need_geo = false;
    bool manual = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        city = cfg_city_;
        lat = cfg_lat_;
        lon = cfg_lon_;
        need_geo = need_geocode_;
        manual = cfg_manual_coords_;
    }

    bool coords_resolved = false;
    if (need_geo && !manual && !city.empty()) {
        double glat = 0.0, glon = 0.0;
        std::string gname;
        if (GeocodeCityOnline(city, glat, glon, gname)) {
            lat = glat;
            lon = glon;
            if (!gname.empty()) {
                city = TrimCitySuffix(gname);
            }
            coords_resolved = true;
            std::lock_guard<std::mutex> lock(mutex_);
            cfg_lat_ = lat;
            cfg_lon_ = lon;
            cfg_city_ = city;
            need_geocode_ = false;
            ESP_LOGI(kTag, "Geocoded '%s' -> (%.4f, %.4f)", city.c_str(), lat, lon);
        } else {
            ESP_LOGW(kTag, "Geocoding failed for '%s'; falling back to (%.4f, %.4f)", city.c_str(),
                     lat, lon);
        }
    }

    WeatherData fresh;
    fresh.city = city;
    fresh.lat = lat;
    fresh.lon = lon;
    if (!FetchOpenMeteo(lat, lon, fresh)) {
        std::lock_guard<std::mutex> lock(mutex_);
        data_.last_error = fresh.last_error;
        return false;
    }

    UpdateCallback cb;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        data_ = fresh;
        cb = on_updated_;
    }
    ESP_LOGI(kTag, "Live weather: %s %.1fC %s (wmo=%d day=%d wind=%.1f)", fresh.city.c_str(),
             fresh.temperature_c, fresh.condition_zh.c_str(), fresh.wmo_code,
             fresh.is_day ? 1 : 0, fresh.wind_speed_kmh);
    if (cb) {
        cb(fresh, coords_resolved);
    }
    return true;
}

std::string WeatherService::UrlEncode(const std::string& s) {
    std::string out;
    out.reserve(s.size() * 3);
    static constexpr char kHex[] = "0123456789ABCDEF";
    for (unsigned char c : s) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            out.push_back(static_cast<char>(c));
        } else {
            out.push_back('%');
            out.push_back(kHex[c >> 4]);
            out.push_back(kHex[c & 0x0Fu]);
        }
    }
    return out;
}

bool WeatherService::GeocodeCityOnline(const std::string& city, double& out_lat, double& out_lon,
                                       std::string& out_name) {
    auto network = Board::GetInstance().GetNetwork();
    if (network == nullptr) return false;

    std::string url = "https://geocoding-api.open-meteo.com/v1/search?name=" + UrlEncode(city) +
                      "&count=1&language=zh&format=json";
    auto http = network->CreateHttp(0);
    if (!http) return false;
    http->SetTimeout(10000);
    http->SetHeader("User-Agent", "HoloFest/1.0");
    if (auto opened = http->Open("GET", url); !opened) {
        ESP_LOGW(kTag, "Geocode HTTP open failed: %s", opened.error().ToString().c_str());
        return false;
    }
    auto status = http->GetStatusCode();
    if (!status || *status != 200) {
        http->Close();
        return false;
    }
    std::string body = http->ReadAll();
    http->Close();
    http.reset();  // Free TLS/socket buffers immediately before parsing JSON!

    cJSON* root = cJSON_Parse(body.c_str());
    body.clear();
    body.shrink_to_fit();
    if (root == nullptr) return false;

    bool ok = false;
    const cJSON* results = cJSON_GetObjectItemCaseSensitive(root, "results");
    if (cJSON_IsArray(results) && cJSON_GetArraySize(results) > 0) {
        const cJSON* first = cJSON_GetArrayItem(results, 0);
        const cJSON* jlat = cJSON_GetObjectItemCaseSensitive(first, "latitude");
        const cJSON* jlon = cJSON_GetObjectItemCaseSensitive(first, "longitude");
        const cJSON* jname = cJSON_GetObjectItemCaseSensitive(first, "name");
        if (cJSON_IsNumber(jlat) && cJSON_IsNumber(jlon)) {
            out_lat = jlat->valuedouble;
            out_lon = jlon->valuedouble;
            if (cJSON_IsString(jname) && jname->valuestring != nullptr) {
                out_name = jname->valuestring;
            }
            ok = true;
        }
    }
    cJSON_Delete(root);
    return ok;
}

bool WeatherService::FetchOpenMeteo(double lat, double lon, WeatherData& out) {
    auto network = Board::GetInstance().GetNetwork();
    if (network == nullptr) {
        out.last_error = "network unavailable";
        return false;
    }

    char url[220];
    std::snprintf(
        url, sizeof(url),
        "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
        "&current=temperature_2m,weather_code,is_day,wind_speed_10m&timezone=auto",
        lat, lon);

    auto http = network->CreateHttp(0);
    if (!http) {
        out.last_error = "http create failed";
        return false;
    }
    http->SetTimeout(10000);
    http->SetHeader("User-Agent", "HoloFest/1.0");
    if (auto opened = http->Open("GET", url); !opened) {
        out.last_error = opened.error().ToString();
        ESP_LOGW(kTag, "Open-Meteo open failed: %s", out.last_error.c_str());
        return false;
    }
    auto status = http->GetStatusCode();
    if (!status || *status != 200) {
        out.last_error = status ? ("HTTP " + std::to_string(*status)) : "status error";
        http->Close();
        return false;
    }
    std::string body = http->ReadAll();
    http->Close();
    http.reset();  // Immediately release TLS buffers!

    cJSON* root = cJSON_Parse(body.c_str());
    body.clear();
    body.shrink_to_fit();
    if (root == nullptr) {
        out.last_error = "invalid json";
        return false;
    }

    bool ok = false;
    const cJSON* cur = cJSON_GetObjectItemCaseSensitive(root, "current");
    if (cJSON_IsObject(cur)) {
        const cJSON* jtemp = cJSON_GetObjectItemCaseSensitive(cur, "temperature_2m");
        const cJSON* jcode = cJSON_GetObjectItemCaseSensitive(cur, "weather_code");
        const cJSON* jday = cJSON_GetObjectItemCaseSensitive(cur, "is_day");
        const cJSON* jwind = cJSON_GetObjectItemCaseSensitive(cur, "wind_speed_10m");
        if (cJSON_IsNumber(jtemp) && cJSON_IsNumber(jcode)) {
            out.temperature_c = static_cast<float>(jtemp->valuedouble);
            out.wmo_code = jcode->valueint;
            out.is_day = !cJSON_IsNumber(jday) || (jday->valueint != 0);
            out.wind_speed_kmh = cJSON_IsNumber(jwind) ? static_cast<float>(jwind->valuedouble) : 0.0f;
            MapWmoCode(out.wmo_code, out.is_day, out.wind_speed_kmh, out.condition, out.condition_zh);
            out.valid = true;
            out.updated_ms = esp_timer_get_time() / 1000;
            out.last_error.clear();
            ok = true;
        }
    }
    if (!ok) {
        out.last_error = "missing current block";
    }
    cJSON_Delete(root);
    return ok;
}

void WeatherService::MapWmoCode(int code, bool is_day, float wind_kmh, WeatherCondition& out_cond,
                                std::string& out_zh) {
    if (code >= 95) {
        out_cond = WeatherCondition::kThunderstorm;
        out_zh = "雷阵雨";
    } else if ((code >= 71 && code <= 77) || code == 85 || code == 86) {
        out_cond = WeatherCondition::kSnow;
        out_zh = (code == 75 || code == 86) ? "大雪" : "小雪";
    } else if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) {
        out_cond = WeatherCondition::kRain;
        if (code == 65 || code == 82) out_zh = "大雨";
        else if (code == 63 || code == 81) out_zh = "中雨";
        else out_zh = "小雨";
    } else if (code == 45 || code == 48) {
        out_cond = WeatherCondition::kFogWind;
        out_zh = "雾";
    } else if (wind_kmh >= 30.0f) {
        out_cond = WeatherCondition::kFogWind;
        out_zh = "大风";
    } else if (code == 0 || code == 1) {
        out_cond = is_day ? WeatherCondition::kSunnyDay : WeatherCondition::kClearNight;
        out_zh = "晴";
    } else {
        out_cond = WeatherCondition::kCloudy;
        out_zh = (code == 3) ? "阴" : "多云";
    }
}

bool WeatherService::LookupBuiltinChineseCity(const std::string& city, double& out_lat,
                                              double& out_lon, std::string& out_canonical) {
    const std::string trimmed = TrimCitySuffix(city);
    const std::string lower = ToLowerAscii(trimmed);
    for (const auto& c : kBuiltinCities) {
        if (trimmed == c.zh || lower == c.en) {
            out_lat = c.lat;
            out_lon = c.lon;
            out_canonical = c.zh;
            return true;
        }
    }
    return false;
}

const char* WeatherService::ConditionId(WeatherCondition cond) {
    switch (cond) {
        case WeatherCondition::kSunnyDay:     return "sunny_day";
        case WeatherCondition::kClearNight:   return "clear_night";
        case WeatherCondition::kCloudy:       return "cloudy";
        case WeatherCondition::kRain:         return "rain";
        case WeatherCondition::kThunderstorm: return "thunderstorm";
        case WeatherCondition::kSnow:         return "snow";
        case WeatherCondition::kFogWind:      return "fog_wind";
    }
    return "sunny_day";
}

const char* WeatherService::ConditionNameZh(WeatherCondition cond) {
    switch (cond) {
        case WeatherCondition::kSunnyDay:     return "晴天";
        case WeatherCondition::kClearNight:   return "晴夜";
        case WeatherCondition::kCloudy:       return "多云";
        case WeatherCondition::kRain:         return "雨天";
        case WeatherCondition::kThunderstorm: return "雷阵雨";
        case WeatherCondition::kSnow:         return "下雪";
        case WeatherCondition::kFogWind:      return "雾风";
    }
    return "晴天";
}

const char* WeatherService::ConditionSealChar(WeatherCondition cond) {
    switch (cond) {
        case WeatherCondition::kSunnyDay:     return "晴";
        case WeatherCondition::kClearNight:   return "夜";
        case WeatherCondition::kCloudy:       return "云";
        case WeatherCondition::kRain:         return "雨";
        case WeatherCondition::kThunderstorm: return "雷";
        case WeatherCondition::kSnow:         return "雪";
        case WeatherCondition::kFogWind:      return "风";
    }
    return "天";
}

bool WeatherService::ParseCondition(const std::string& name, WeatherCondition& out) {
    const std::string n = ToLowerAscii(name);
    if (n == "sunny" || n == "sunnyday" || n == "sun" || n == "clear" ||
        name.find("晴天") != std::string::npos || name.find("太阳") != std::string::npos ||
        name == "晴") {
        out = WeatherCondition::kSunnyDay;
        return true;
    }
    if (n == "night" || n == "clearnight" || n == "moon" ||
        name.find("晴夜") != std::string::npos || name.find("星月") != std::string::npos ||
        name.find("夜晚") != std::string::npos) {
        out = WeatherCondition::kClearNight;
        return true;
    }
    if (n == "cloudy" || n == "overcast" || n == "cloud" ||
        name.find("多云") != std::string::npos || name.find("阴") != std::string::npos) {
        out = WeatherCondition::kCloudy;
        return true;
    }
    if (n == "thunderstorm" || n == "thunder" || n == "storm" ||
        name.find("雷") != std::string::npos || name.find("电") != std::string::npos) {
        out = WeatherCondition::kThunderstorm;
        return true;
    }
    if (n == "rain" || n == "rainy" || name.find("雨") != std::string::npos) {
        out = WeatherCondition::kRain;
        return true;
    }
    if (n == "snow" || n == "snowy" || name.find("雪") != std::string::npos) {
        out = WeatherCondition::kSnow;
        return true;
    }
    if (n == "fog" || n == "wind" || n == "fogwind" || n == "mist" || n == "windy" ||
        name.find("雾") != std::string::npos || name.find("风") != std::string::npos) {
        out = WeatherCondition::kFogWind;
        return true;
    }
    return false;
}

WeatherCondition WeatherService::NextCondition(WeatherCondition cur, int delta) {
    constexpr int kCount = 7;
    int idx = (static_cast<int>(cur) + delta) % kCount;
    if (idx < 0) idx += kCount;
    return static_cast<WeatherCondition>(idx);
}

}  // namespace holofest
