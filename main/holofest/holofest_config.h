#ifndef HOLOFEST_CONFIG_H
#define HOLOFEST_CONFIG_H

#include <cstdint>
#include <mutex>
#include <string>

namespace holofest {

struct HoloFestSettings {
    // Optical & display
    int screen_rotation = 0;       // 0 (上按钮下Type-C, default) | 90 | 180 | 270
    bool mirror_x = false;
    bool mirror_y = false;
    uint8_t brightness = 50;       // 10..100 (default ~50% minimizes glass prism ghosting)
    bool burn_in_protect = true;   // periodic 2-4px shift
    bool stage_active = true;      // true = HoloFest stage, false = xiaozhi native UI
    std::string hud_mode = "always";  // "always" (default) | "auto_hide" (3s fade) | "off" (completely hidden)

    // Theme mode ("auto" or specific theme_id)
    std::string theme_mode = "auto";

    // Interactions
    bool tap_enabled = true;
    int tap_sensitivity = 6;       // 1..10 (10 = most sensitive)
    bool blow_enabled = true;
    int blow_sensitivity = 6;      // 1..10 (10 = most sensitive)

    // Custom anniversary / birthday
    bool custom_day_enabled = false;
    int custom_day_month = 1;      // 1..12
    int custom_day_day = 1;        // 1..31
    std::string custom_day_name = "纪念日";

    // Display mode & live weather (incremental; default keeps existing festival behavior!)
    // "festival" | "weather" | "clock" | "pet" | "alternate" | "cycle_all" | "cycle_full"
    std::string display_mode = "festival";
    int alternate_interval_sec = 30;        // 10..3600 seconds
    bool voice_pet_enabled = true;          // Auto-show ElectronBot particle face during XiaoZhi voice
    std::string weather_city = "北京";
    double weather_lat = 39.9042;
    double weather_lon = 116.4074;
    bool weather_use_manual_coords = false;
};

class HoloFestConfig {
public:
    static constexpr const char* kNamespace = "holofest";

    void Load();
    void Save(const HoloFestSettings& settings);
    HoloFestSettings Get() const;

    // Convenience partial updaters (thread-safe + NVS persist)
    HoloFestSettings UpdateDisplay(bool mirror_x, bool mirror_y, uint8_t brightness,
                                   bool burn_in_protect, bool stage_active,
                                   const std::string& hud_mode = "always",
                                   int screen_rotation = -1);
    HoloFestSettings UpdateMirror(bool mirror_x, bool mirror_y);
    HoloFestSettings UpdateStageActive(bool stage_active);
    HoloFestSettings UpdateThemeMode(const std::string& theme_mode);
    HoloFestSettings UpdateSensors(bool tap_enabled, int tap_sensitivity, bool blow_enabled,
                                   int blow_sensitivity);
    HoloFestSettings UpdateCustomDay(bool enabled, int month, int day, const std::string& name);
    HoloFestSettings UpdateDisplayMode(const std::string& display_mode, int alternate_interval_sec);
    HoloFestSettings UpdateVoicePetEnabled(bool enabled);
    HoloFestSettings UpdateWeatherLocation(const std::string& city, double lat, double lon,
                                           bool use_manual_coords);

private:
    static void Sanitize(HoloFestSettings& s);
    void PersistLocked(const HoloFestSettings& s);

    mutable std::mutex mutex_;
    HoloFestSettings settings_;
};

}  // namespace holofest

#endif  // HOLOFEST_CONFIG_H
