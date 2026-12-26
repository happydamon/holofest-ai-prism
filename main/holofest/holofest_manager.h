#ifndef HOLOFEST_MANAGER_H
#define HOLOFEST_MANAGER_H

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>

#include <cJSON.h>
#include <driver/i2c_master.h>
#include <esp_timer.h>
#include <lvgl.h>

#include "blow_detector.h"
#include "festival_registry.h"
#include "holofest_config.h"
#include "holofest_display.h"
#include "holofest_rtc.h"
#include "holofest_stage.h"
#include "motion_trigger.h"
#include "scene_recipe.h"
#include "weather_service.h"
#include "web_config_server.h"

class Backlight;
class Display;

namespace holofest {

// Top-level coordinator for 「浮光节令」 (HoloFest) + 「浮光工坊」 (HoloFest Studio).
class HoloFestManager {
public:
    static HoloFestManager& GetInstance() {
        static HoloFestManager instance;
        return instance;
    }

    HoloFestManager(const HoloFestManager&) = delete;
    HoloFestManager& operator=(const HoloFestManager&) = delete;

    void InitializeHardware(i2c_master_bus_handle_t i2c_bus, Display* display, Backlight* backlight,
                            HoloFestDisplay::TransformApplyFn transform_apply_fn);
    void InitializeStageUi(lv_obj_t* parent, const lv_font_t* initial_font);
    void StartServices();

    // Theme switching (supports "auto", 29 built-ins, and "custom_1".."custom_4" / "自定义1..4").
    bool SwitchTheme(const std::string& theme_id_or_auto, std::string* out_active_name = nullptr,
                     std::string* out_atmosphere = nullptr);
    void CycleTheme(int delta = 1);
    void HandleHorizontalSwipe(int delta);
    void HandleVerticalSwipe(int delta);
    void TriggerEffect(EffectType effect, bool ensure_stage_visible = false);
    void HandleTap();
    void HandleTapAt(float fx, float fy);
    void HandleDoubleTap();
    void HandleDoubleTapAt(float fx, float fy);
    void HandleBlow();

    // Live Holographic Weather, Dedicated 3D Clock, ElectronBot Particle Pet & Display Modes
    bool SwitchView(const std::string& view_name, bool ensure_stage_visible = true,
                    std::string* out_view = nullptr);
    bool SetDisplayMode(const std::string& mode, int interval_sec = -1);
    void SetVoicePetEnabled(bool enabled);
    bool SetWeatherCity(const std::string& city, bool use_manual_coords = false, double lat = 0.0,
                        double lon = 0.0, bool refresh_now = true);
    bool PreviewWeather(const std::string& condition_or_live, std::string* out_label = nullptr);
    void RequestWeatherRefresh();
    WeatherData GetWeatherData() const { return weather_.GetData(); }
    void OnEmotionChanged(const char* emotion);

    // HoloFest Studio DIY APIs
    void PreviewRecipe(std::shared_ptr<SceneRecipe> recipe);
    bool SaveRecipeToSlot(int slot_1_to_4, std::shared_ptr<SceneRecipe> recipe, bool activate);
    bool DeleteSlot(int slot_1_to_4);
    cJSON* BuildRecipeJson(const std::string& target) const;  // "active" or "1".."4" or "custom_1".."custom_4"

    void SetPrismMode(bool enable);
    void TogglePrismMode();
    void CycleHudMode();
    int GetOutputVolume() const;
    int SetOutputVolume(int volume, bool show_osd = true);
    int AdjustOutputVolume(int delta);
    void ShowStatusToast(const std::string& text, int64_t duration_ms = 1800);
    void ToggleStageVisibility();
    void SetStageVisible(bool visible);
    bool IsStageVisible() const { return stage_.IsVisible(); }
    void RefreshStageFonts() { stage_.RefreshFonts(); }
    void OnChatMessage(const char* role, const char* content);

    void ApplyDisplaySettings(bool mirror_x, bool mirror_y, uint8_t brightness,
                              bool burn_in_protect, bool stage_active,
                              const std::string& hud_mode = "always",
                              int screen_rotation = -1);
    void ApplySensorSettings(bool tap_enabled, int tap_sensitivity, bool blow_enabled,
                             int blow_sensitivity);
    void ApplyCustomDaySettings(bool enabled, int month, int day, const std::string& name);

    HoloFestSettings GetSettings() const { return config_.Get(); }

    cJSON* BuildMcpStatusJson() const;
    cJSON* BuildWebStatusJson() const;

private:
    HoloFestManager() = default;

    static void OnCalendarTimer(void* arg);
    static void OnAlternateTimer(void* arg);
    void RefreshActiveTheme(bool force_apply);
    void PushWeatherToStage(bool immediate);
    void OnWeatherUpdated(const WeatherData& data, bool coords_resolved);
    void GetCurrentCalendarDate(int& year, int& month, int& day) const;

    enum class ActiveView : uint8_t { kFestival = 0, kWeather = 1, kClock = 2, kPet = 3 };
    static const char* ViewIdString(ActiveView v);
    void RestoreActiveViewOnStage(bool immediate);

    HoloFestConfig config_;
    SceneSlotStore slots_;
    HoloFestDisplay optical_display_;
    HoloFestRtc rtc_;
    WeatherService weather_;
    HoloFestStage stage_;
    MotionTrigger motion_;
    BlowDetector blow_;
    WebConfigServer web_server_;

    Display* display_ = nullptr;
    i2c_master_bus_handle_t i2c_bus_ = nullptr;
    esp_timer_handle_t calendar_timer_ = nullptr;
    esp_timer_handle_t alternate_timer_ = nullptr;

    mutable std::mutex theme_mutex_;
    std::string active_id_ = "christmas";
    std::string active_name_ = "圣诞节";
    std::unique_ptr<SceneRecipe> active_recipe_;
    ActiveView active_view_ = ActiveView::kFestival;
    bool weather_preview_active_ = false;
    WeatherCondition weather_preview_cond_ = WeatherCondition::kSunnyDay;
    HoloRenderer::PetEmotion pet_emotion_ = HoloRenderer::PetEmotion::kNeutral;
    bool voice_speaking_ = false;
    bool voice_pet_active_ = false;
    int64_t voice_pet_restore_at_ms_ = 0;
    int64_t last_alternate_switch_ms_ = 0;
    bool services_started_ = false;
    int last_auto_day_key_ = -1;
};

}  // namespace holofest

#endif  // HOLOFEST_MANAGER_H
