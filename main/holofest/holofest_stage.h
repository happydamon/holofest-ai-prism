#ifndef HOLOFEST_STAGE_H
#define HOLOFEST_STAGE_H

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include <lvgl.h>

#include "holo_renderer.h"
#include "holofest_display.h"
#include "scene_recipe.h"
#include "weather_service.h"

class Display;
class LvglFont;

namespace holofest {

// Pure-black (#000000) 480x480 holographic prism stage backed by HoloRenderer:
// - Center: Tall 1:1 360x440 RGB565 PSRAM 3D hologram stretching near top & bottom edges.
// - Left Flank: Sleek vertical glowing neon architectural clock (48x124 PSRAM buffer).
// - Right Flank: Traditional Chinese vertical scroll colophon (cinnabar seal + vertical KaiTi).
// - Top Pill: Transient OSD toast (1.8s) for physical button volume / prism / HUD feedback.
class HoloFestStage {
public:
    static constexpr int kScreenSize = 480;
    static constexpr int kClockW = 44;
    static constexpr int kClockH = 124;

    using EdgeTapCallback = std::function<void(int rx, int ry)>;
    using EdgeSwipeCallback = std::function<void(int delta)>;
    using EdgeVerticalSwipeCallback = std::function<void(int delta)>;
    using EdgeLongPressCallback = std::function<void()>;

    ~HoloFestStage();

    void Initialize(Display* display, HoloFestDisplay* optical_display, lv_obj_t* parent,
                    const lv_font_t* initial_font);
    void RefreshFonts();

    void SetVisible(bool visible);
    bool IsVisible() const { return visible_; }

    void ApplyRecipe(const SceneRecipe& recipe, bool immediate = false);
    void ApplyWeather(const WeatherData& data, bool is_preview, WeatherCondition preview_cond,
                      bool immediate = false);
    void ApplyClock(bool immediate = false);
    void ApplyPet(HoloRenderer::PetEmotion emotion, bool speaking, bool immediate = false);
    void UpdatePetEmotion(HoloRenderer::PetEmotion emotion, bool speaking);
    void TriggerEffect(EffectType effect);
    void TriggerEffectAt(EffectType effect, float fx, float fy);
    void SetVoiceState(bool active, bool speaking, const char* status_text);
    void SetEdgeSubtitle(const std::string& text);
    void SetHudMode(const std::string& mode);  // "always" | "auto_hide" | "off"
    void WakeHud(int64_t duration_ms = 3000);
    void ShowOsdToast(const std::string& text, int64_t duration_ms = 1800);

    void SetEdgeCallbacks(EdgeTapCallback on_tap, EdgeSwipeCallback on_swipe,
                          EdgeLongPressCallback on_long_press,
                          EdgeVerticalSwipeCallback on_vswipe = nullptr);

    int ActiveCloudCount() const { return renderer_ ? renderer_->ActiveCloudCount() : 0; }

private:
    static void OnAnimTimer(lv_timer_t* timer);
    static void OnStageTouchEvent(lv_event_t* e);

    void CommitRecipeLocked(const SceneRecipe& recipe);
    void CommitWeatherLocked(const WeatherData& data, bool is_preview,
                             WeatherCondition preview_cond, bool reset_intro);
    void CommitClockLocked(bool reset_intro);
    void CommitPetLocked(HoloRenderer::PetEmotion emotion, bool speaking, bool reset_intro);
    uint32_t WeatherAccentColor(WeatherCondition cond) const;
    void RenderFrame();
    void UpdateArtisticClock(int64_t now_ms, bool force = false);
    void RenderClockVector(int hour, int minute, bool colon_bright, uint32_t accent_hex);
    void UpdateFooterPlaque();
    void UpdateHudFade(float dt_sec, int64_t now_ms, bool force = false);
    void UpdateOsdToast(int64_t now_ms);
    void WakeHudLocked(int64_t now_ms, int64_t duration_ms = 3000);
    void UpdateVoiceWave(float t_sec);

    Display* display_ = nullptr;
    HoloFestDisplay* optical_display_ = nullptr;

    lv_obj_t* root_ = nullptr;
    lv_obj_t* stage_img_ = nullptr;
    lv_image_dsc_t img_dsc_{};

    // Left flank custom vertical glowing neon architectural clock (PSRAM)
    lv_obj_t* clock_img_ = nullptr;
    lv_image_dsc_t clock_dsc_{};
    uint16_t* clock_fb_ = nullptr;

    // Right flank traditional Chinese cinnabar seal + vertical KaiTi calligraphy scroll colophon
    lv_obj_t* footer_box_ = nullptr;
    lv_obj_t* seal_box_ = nullptr;
    lv_obj_t* seal_label_ = nullptr;
    lv_obj_t* title_wrap_ = nullptr;
    lv_obj_t* footer_glow_label_ = nullptr;
    lv_obj_t* footer_label_ = nullptr;

    // Transient top pill OSD toast for hardware button feedback (volume, prism mirror, HUD cycle)
    lv_obj_t* osd_box_ = nullptr;
    lv_obj_t* osd_label_ = nullptr;
    int64_t osd_until_ms_ = 0;

    lv_obj_t* voice_bar_box_ = nullptr;
    lv_obj_t* voice_bars_[7] = {};
    lv_timer_t* anim_timer_ = nullptr;

    const lv_font_t* font_ = nullptr;
    std::shared_ptr<LvglFont> font_holder_;

    std::unique_ptr<HoloRenderer> renderer_;
    std::unique_ptr<SceneRecipe> active_recipe_;
    std::unique_ptr<SceneRecipe> pending_recipe_;
    bool has_pending_recipe_ = false;

    enum class StageContent : uint8_t { kFestival = 0, kWeather = 1, kClock = 2, kPet = 3 };
    StageContent content_mode_ = StageContent::kFestival;
    StageContent pending_content_mode_ = StageContent::kFestival;
    bool has_pending_switch_ = false;
    bool showing_weather_ = false;
    HoloRenderer::PetEmotion active_pet_emo_ = HoloRenderer::PetEmotion::kNeutral;
    bool active_pet_speaking_ = false;
    HoloRenderer::PetEmotion pending_pet_emo_ = HoloRenderer::PetEmotion::kNeutral;
    bool pending_pet_speaking_ = false;
    WeatherData active_weather_{};
    bool weather_is_preview_ = false;
    WeatherCondition weather_preview_cond_ = WeatherCondition::kSunnyDay;
    bool has_pending_weather_ = false;
    WeatherData pending_weather_{};
    bool pending_weather_preview_ = false;
    WeatherCondition pending_weather_cond_ = WeatherCondition::kSunnyDay;
    bool pending_weather_reset_intro_ = true;

    enum class FadePhase : uint8_t { kSteady = 0, kFadeOut, kFadeIn };
    FadePhase fade_phase_ = FadePhase::kSteady;
    float fade_gain_ = 1.0f;

    bool visible_ = false;
    bool voice_active_ = false;
    bool voice_speaking_ = false;
    enum class HudMode : uint8_t { kAlways = 0, kAutoHide = 1, kOff = 2 };
    HudMode hud_mode_ = HudMode::kAlways;
    bool clock_time_valid_ = false;
    int64_t hud_wake_until_ms_ = 0;
    float hud_alpha_ = 1.0f;
    uint8_t last_hud_opa_ = 255;
    int64_t last_frame_ms_ = 0;
    int64_t last_clock_ms_ = 0;
    int last_clock_key_ = -2;

    lv_point_t press_pt_ = {0, 0};
    int64_t press_start_ms_ = 0;
    bool long_press_fired_ = false;
    EdgeTapCallback on_edge_tap_;
    EdgeSwipeCallback on_edge_swipe_;
    EdgeVerticalSwipeCallback on_edge_vswipe_;
    EdgeLongPressCallback on_edge_long_press_;
};

}  // namespace holofest

#endif  // HOLOFEST_STAGE_H
