#ifndef HOLOFEST_WEATHER_SERVICE_H
#define HOLOFEST_WEATHER_SERVICE_H

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>

#include <esp_event.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace holofest {

enum class WeatherCondition : uint8_t {
    kSunnyDay = 0,
    kClearNight,
    kCloudy,
    kRain,
    kThunderstorm,
    kSnow,
    kFogWind,
};

struct WeatherData {
    bool valid = false;
    std::string city = "北京";
    double lat = 39.9042;
    double lon = 116.4074;
    float temperature_c = 0.0f;
    float wind_speed_kmh = 0.0f;
    int wmo_code = 0;
    bool is_day = true;
    WeatherCondition condition = WeatherCondition::kSunnyDay;
    std::string condition_zh = "晴";
    int64_t updated_ms = 0;
    std::string last_error;
};

// Keyless Open-Meteo real-time weather & Chinese city geocoding service.
// - Runs ONLY after Wi-Fi STA gets IP (never in provisioning AP mode).
// - Low-priority background task refreshes every 30 minutes and defers while xiaozhi is speaking/listening.
// - All HTTP clients, response bodies, and cJSON trees are freed immediately after each fetch.
class WeatherService {
public:
    using UpdateCallback = std::function<void(const WeatherData& data, bool coords_resolved)>;

    ~WeatherService();

    void Initialize(const std::string& city, double lat, double lon, bool use_manual_coords,
                    UpdateCallback on_updated);
    void Start();
    void Stop();

    void SetLocation(const std::string& city, double lat, double lon, bool use_manual_coords,
                     bool trigger_refresh = true);
    void RequestRefresh();

    WeatherData GetData() const;

    static const char* ConditionId(WeatherCondition cond);
    static const char* ConditionNameZh(WeatherCondition cond);
    static const char* ConditionSealChar(WeatherCondition cond);
    static bool ParseCondition(const std::string& name, WeatherCondition& out);
    static WeatherCondition NextCondition(WeatherCondition cur, int delta);
    static bool LookupBuiltinChineseCity(const std::string& city, double& out_lat, double& out_lon,
                                         std::string& out_canonical);

private:
    static void OnNetEvent(void* arg, esp_event_base_t base, int32_t id, void* data);
    static void TaskEntry(void* arg);
    void RunLoop();
    bool PerformFetch();
    bool GeocodeCityOnline(const std::string& city, double& out_lat, double& out_lon,
                           std::string& out_name);
    bool FetchOpenMeteo(double lat, double lon, WeatherData& out);

    static std::string UrlEncode(const std::string& s);
    static void MapWmoCode(int code, bool is_day, float wind_kmh, WeatherCondition& out_cond,
                           std::string& out_zh);

    mutable std::mutex mutex_;
    std::string cfg_city_ = "北京";
    double cfg_lat_ = 39.9042;
    double cfg_lon_ = 116.4074;
    bool cfg_manual_coords_ = false;
    bool need_geocode_ = false;

    WeatherData data_{};
    UpdateCallback on_updated_;

    TaskHandle_t task_handle_ = nullptr;
    bool events_registered_ = false;
    std::atomic<bool> running_{false};
    std::atomic<bool> sta_connected_{false};
    std::atomic<bool> refresh_requested_{false};
};

}  // namespace holofest

#endif  // HOLOFEST_WEATHER_SERVICE_H
