#include "holofest_config.h"

#include <algorithm>
#include <esp_log.h>

#include "settings.h"

namespace holofest {

namespace {
constexpr const char* kTag = "HoloFestConfig";

constexpr const char* kKeyScreenRot = "scr_rot";
constexpr const char* kKeyMirrorX = "mirror_x";
constexpr const char* kKeyMirrorY = "mirror_y";
constexpr const char* kKeyBrightness = "brightness";
constexpr const char* kKeyBurnIn = "burn_in";
constexpr const char* kKeyStageActive = "stage_on";
constexpr const char* kKeyHudMode = "hud_mode";
constexpr const char* kKeyThemeMode = "theme_mode";
constexpr const char* kKeyTapEnabled = "tap_on";
constexpr const char* kKeyTapSens = "tap_sens";
constexpr const char* kKeyBlowEnabled = "blow_on";
constexpr const char* kKeyBlowSens = "blow_sens";
constexpr const char* kKeyCustomEnabled = "cday_on";
constexpr const char* kKeyCustomMonth = "cday_mon";
constexpr const char* kKeyCustomDay = "cday_day";
constexpr const char* kKeyCustomName = "cday_name";
constexpr const char* kKeyDispMode = "disp_mode";
constexpr const char* kKeyAltSec = "alt_sec";
constexpr const char* kKeyVoicePet = "vpet_on";
constexpr const char* kKeyWxCity = "wx_city";
constexpr const char* kKeyWxLat = "wx_lat";
constexpr const char* kKeyWxLon = "wx_lon";
constexpr const char* kKeyWxManual = "wx_manual";
}  // namespace

void HoloFestConfig::Sanitize(HoloFestSettings& s) {
    if (s.screen_rotation != 0 && s.screen_rotation != 90 && s.screen_rotation != 180 &&
        s.screen_rotation != 270) {
        s.screen_rotation = 0;
    }
    s.brightness = static_cast<uint8_t>(std::clamp<int>(s.brightness, 10, 100));
    s.tap_sensitivity = std::clamp(s.tap_sensitivity, 1, 10);
    s.blow_sensitivity = std::clamp(s.blow_sensitivity, 1, 10);
    s.custom_day_month = std::clamp(s.custom_day_month, 1, 12);
    s.custom_day_day = std::clamp(s.custom_day_day, 1, 31);
    if (s.hud_mode != "always" && s.hud_mode != "auto_hide" && s.hud_mode != "off") {
        s.hud_mode = "always";
    }
    if (s.theme_mode.empty()) {
        s.theme_mode = "auto";
    }
    if (s.custom_day_name.empty()) {
        s.custom_day_name = "纪念日";
    } else if (s.custom_day_name.size() > 36) {
        s.custom_day_name.resize(36);
    }
    if (s.display_mode != "festival" && s.display_mode != "weather" &&
        s.display_mode != "clock" && s.display_mode != "pet" &&
        s.display_mode != "alternate" && s.display_mode != "cycle_all" &&
        s.display_mode != "cycle_full") {
        s.display_mode = "festival";
    }
    s.alternate_interval_sec = std::clamp(s.alternate_interval_sec, 10, 3600);
    if (s.weather_city.empty()) {
        s.weather_city = "北京";
    } else if (s.weather_city.size() > 36) {
        s.weather_city.resize(36);
    }
    s.weather_lat = std::clamp(s.weather_lat, -90.0, 90.0);
    s.weather_lon = std::clamp(s.weather_lon, -180.0, 180.0);
}

void HoloFestConfig::Load() {
    std::lock_guard<std::mutex> lock(mutex_);
    Settings nvs(kNamespace, false);
    HoloFestSettings s;
    s.screen_rotation = nvs.GetInt(kKeyScreenRot, 0);
    s.mirror_x = nvs.GetBool(kKeyMirrorX, false);
    s.mirror_y = nvs.GetBool(kKeyMirrorY, false);
    s.brightness = static_cast<uint8_t>(nvs.GetInt(kKeyBrightness, 50));
    s.burn_in_protect = nvs.GetBool(kKeyBurnIn, true);
    s.stage_active = nvs.GetBool(kKeyStageActive, true);
    s.hud_mode = nvs.GetString(kKeyHudMode, "always");
    s.theme_mode = nvs.GetString(kKeyThemeMode, "auto");
    s.tap_enabled = nvs.GetBool(kKeyTapEnabled, true);
    s.tap_sensitivity = nvs.GetInt(kKeyTapSens, 6);
    s.blow_enabled = nvs.GetBool(kKeyBlowEnabled, true);
    s.blow_sensitivity = nvs.GetInt(kKeyBlowSens, 6);
    s.custom_day_enabled = nvs.GetBool(kKeyCustomEnabled, false);
    s.custom_day_month = nvs.GetInt(kKeyCustomMonth, 1);
    s.custom_day_day = nvs.GetInt(kKeyCustomDay, 1);
    s.custom_day_name = nvs.GetString(kKeyCustomName, "纪念日");
    s.display_mode = nvs.GetString(kKeyDispMode, "festival");
    s.alternate_interval_sec = nvs.GetInt(kKeyAltSec, 30);
    s.voice_pet_enabled = nvs.GetBool(kKeyVoicePet, true);
    s.weather_city = nvs.GetString(kKeyWxCity, "北京");
    s.weather_lat = static_cast<double>(nvs.GetInt(kKeyWxLat, 399042)) / 10000.0;
    s.weather_lon = static_cast<double>(nvs.GetInt(kKeyWxLon, 1164074)) / 10000.0;
    s.weather_use_manual_coords = nvs.GetBool(kKeyWxManual, false);
    Sanitize(s);
    settings_ = std::move(s);
    ESP_LOGI(kTag, "Loaded config: mode=%s mirror=(%d,%d) bri=%u burn_in=%d tap=(%d,%d) blow=(%d,%d)",
             settings_.theme_mode.c_str(), settings_.mirror_x, settings_.mirror_y,
             settings_.brightness, settings_.burn_in_protect, settings_.tap_enabled,
             settings_.tap_sensitivity, settings_.blow_enabled, settings_.blow_sensitivity);
}

void HoloFestConfig::PersistLocked(const HoloFestSettings& s) {
    Settings nvs(kNamespace, true);
    nvs.SetInt(kKeyScreenRot, s.screen_rotation);
    nvs.SetBool(kKeyMirrorX, s.mirror_x);
    nvs.SetBool(kKeyMirrorY, s.mirror_y);
    nvs.SetInt(kKeyBrightness, s.brightness);
    nvs.SetBool(kKeyBurnIn, s.burn_in_protect);
    nvs.SetBool(kKeyStageActive, s.stage_active);
    nvs.SetString(kKeyHudMode, s.hud_mode);
    nvs.SetString(kKeyThemeMode, s.theme_mode);
    nvs.SetBool(kKeyTapEnabled, s.tap_enabled);
    nvs.SetInt(kKeyTapSens, s.tap_sensitivity);
    nvs.SetBool(kKeyBlowEnabled, s.blow_enabled);
    nvs.SetInt(kKeyBlowSens, s.blow_sensitivity);
    nvs.SetBool(kKeyCustomEnabled, s.custom_day_enabled);
    nvs.SetInt(kKeyCustomMonth, s.custom_day_month);
    nvs.SetInt(kKeyCustomDay, s.custom_day_day);
    nvs.SetString(kKeyCustomName, s.custom_day_name);
    nvs.SetString(kKeyDispMode, s.display_mode);
    nvs.SetInt(kKeyAltSec, s.alternate_interval_sec);
    nvs.SetBool(kKeyVoicePet, s.voice_pet_enabled);
    nvs.SetString(kKeyWxCity, s.weather_city);
    nvs.SetInt(kKeyWxLat, static_cast<int32_t>(s.weather_lat * 10000.0));
    nvs.SetInt(kKeyWxLon, static_cast<int32_t>(s.weather_lon * 10000.0));
    nvs.SetBool(kKeyWxManual, s.weather_use_manual_coords);
}

void HoloFestConfig::Save(const HoloFestSettings& settings) {
    std::lock_guard<std::mutex> lock(mutex_);
    settings_ = settings;
    Sanitize(settings_);
    PersistLocked(settings_);
}

HoloFestSettings HoloFestConfig::Get() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return settings_;
}

HoloFestSettings HoloFestConfig::UpdateDisplay(bool mirror_x, bool mirror_y, uint8_t brightness,
                                               bool burn_in_protect, bool stage_active,
                                               const std::string& hud_mode, int screen_rotation) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (screen_rotation >= 0) {
        settings_.screen_rotation = screen_rotation;
    }
    settings_.mirror_x = mirror_x;
    settings_.mirror_y = mirror_y;
    settings_.brightness = brightness;
    settings_.burn_in_protect = burn_in_protect;
    settings_.stage_active = stage_active;
    settings_.hud_mode = hud_mode;
    Sanitize(settings_);
    Settings nvs(kNamespace, true);
    nvs.SetInt(kKeyScreenRot, settings_.screen_rotation);
    nvs.SetBool(kKeyMirrorX, settings_.mirror_x);
    nvs.SetBool(kKeyMirrorY, settings_.mirror_y);
    nvs.SetInt(kKeyBrightness, settings_.brightness);
    nvs.SetBool(kKeyBurnIn, settings_.burn_in_protect);
    nvs.SetBool(kKeyStageActive, settings_.stage_active);
    nvs.SetString(kKeyHudMode, settings_.hud_mode);
    return settings_;
}

HoloFestSettings HoloFestConfig::UpdateMirror(bool mirror_x, bool mirror_y) {
    std::lock_guard<std::mutex> lock(mutex_);
    settings_.mirror_x = mirror_x;
    settings_.mirror_y = mirror_y;
    Settings nvs(kNamespace, true);
    nvs.SetBool(kKeyMirrorX, settings_.mirror_x);
    nvs.SetBool(kKeyMirrorY, settings_.mirror_y);
    return settings_;
}

HoloFestSettings HoloFestConfig::UpdateStageActive(bool stage_active) {
    std::lock_guard<std::mutex> lock(mutex_);
    settings_.stage_active = stage_active;
    Settings nvs(kNamespace, true);
    nvs.SetBool(kKeyStageActive, settings_.stage_active);
    return settings_;
}

HoloFestSettings HoloFestConfig::UpdateThemeMode(const std::string& theme_mode) {
    std::lock_guard<std::mutex> lock(mutex_);
    settings_.theme_mode = theme_mode.empty() ? "auto" : theme_mode;
    Settings nvs(kNamespace, true);
    nvs.SetString(kKeyThemeMode, settings_.theme_mode);
    return settings_;
}

HoloFestSettings HoloFestConfig::UpdateSensors(bool tap_enabled, int tap_sensitivity,
                                               bool blow_enabled, int blow_sensitivity) {
    std::lock_guard<std::mutex> lock(mutex_);
    settings_.tap_enabled = tap_enabled;
    settings_.tap_sensitivity = tap_sensitivity;
    settings_.blow_enabled = blow_enabled;
    settings_.blow_sensitivity = blow_sensitivity;
    Sanitize(settings_);
    Settings nvs(kNamespace, true);
    nvs.SetBool(kKeyTapEnabled, settings_.tap_enabled);
    nvs.SetInt(kKeyTapSens, settings_.tap_sensitivity);
    nvs.SetBool(kKeyBlowEnabled, settings_.blow_enabled);
    nvs.SetInt(kKeyBlowSens, settings_.blow_sensitivity);
    return settings_;
}

HoloFestSettings HoloFestConfig::UpdateCustomDay(bool enabled, int month, int day,
                                                 const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);
    settings_.custom_day_enabled = enabled;
    settings_.custom_day_month = month;
    settings_.custom_day_day = day;
    settings_.custom_day_name = name;
    Sanitize(settings_);
    Settings nvs(kNamespace, true);
    nvs.SetBool(kKeyCustomEnabled, settings_.custom_day_enabled);
    nvs.SetInt(kKeyCustomMonth, settings_.custom_day_month);
    nvs.SetInt(kKeyCustomDay, settings_.custom_day_day);
    nvs.SetString(kKeyCustomName, settings_.custom_day_name);
    return settings_;
}

HoloFestSettings HoloFestConfig::UpdateDisplayMode(const std::string& display_mode,
                                                   int alternate_interval_sec) {
    std::lock_guard<std::mutex> lock(mutex_);
    settings_.display_mode = display_mode;
    settings_.alternate_interval_sec = alternate_interval_sec;
    Sanitize(settings_);
    Settings nvs(kNamespace, true);
    nvs.SetString(kKeyDispMode, settings_.display_mode);
    nvs.SetInt(kKeyAltSec, settings_.alternate_interval_sec);
    return settings_;
}

HoloFestSettings HoloFestConfig::UpdateVoicePetEnabled(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    settings_.voice_pet_enabled = enabled;
    Settings nvs(kNamespace, true);
    nvs.SetBool(kKeyVoicePet, settings_.voice_pet_enabled);
    return settings_;
}

HoloFestSettings HoloFestConfig::UpdateWeatherLocation(const std::string& city, double lat,
                                                       double lon, bool use_manual_coords) {
    std::lock_guard<std::mutex> lock(mutex_);
    settings_.weather_city = city;
    settings_.weather_lat = lat;
    settings_.weather_lon = lon;
    settings_.weather_use_manual_coords = use_manual_coords;
    Sanitize(settings_);
    Settings nvs(kNamespace, true);
    nvs.SetString(kKeyWxCity, settings_.weather_city);
    nvs.SetInt(kKeyWxLat, static_cast<int32_t>(settings_.weather_lat * 10000.0));
    nvs.SetInt(kKeyWxLon, static_cast<int32_t>(settings_.weather_lon * 10000.0));
    nvs.SetBool(kKeyWxManual, settings_.weather_use_manual_coords);
    return settings_;
}

}  // namespace holofest
