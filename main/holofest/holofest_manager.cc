#include "holofest_manager.h"

#include <cstdio>
#include <ctime>
#include <vector>

#include <esp_heap_caps.h>
#include <esp_log.h>

#include "application.h"
#include "audio_codec.h"
#include "audio_service.h"
#include "board.h"
#include "device_state.h"
#include "display.h"

namespace holofest {

namespace {
constexpr const char* kTag = "HoloFestMgr";
}  // namespace

void HoloFestManager::InitializeHardware(i2c_master_bus_handle_t i2c_bus, Display* display,
                                         Backlight* backlight,
                                         HoloFestDisplay::TransformApplyFn transform_apply_fn) {
    i2c_bus_ = i2c_bus;
    display_ = display;

    active_recipe_ = std::make_unique<SceneRecipe>();
    SceneRecipe::FillFromThemeSpec(FestivalRegistry::At(0), "", *active_recipe_);

    config_.Load();
    slots_.LoadMetadata();
    const auto cfg = config_.Get();

    optical_display_.Bind(display, backlight, std::move(transform_apply_fn));
    optical_display_.SetDisplayTransform(cfg.screen_rotation, cfg.mirror_x, cfg.mirror_y);
    optical_display_.SetBrightness(cfg.brightness);
    optical_display_.SetBurnInProtection(cfg.burn_in_protect);

    if (rtc_.Initialize(i2c_bus_)) {
        rtc_.RestoreSystemTimeIfUnset();
    }

    motion_.SetEnabled(cfg.tap_enabled);
    motion_.SetSensitivity(cfg.tap_sensitivity);
    motion_.Initialize(
        i2c_bus_,
        [this](float nx, float ny) {
            const float fx = static_cast<float>(HoloRenderer::kWidth) * 0.5f + nx * 124.0f;
            const float fy = static_cast<float>(HoloRenderer::kHeight) * 0.5f + ny * 150.0f;
            Application::GetInstance().Schedule([this, fx, fy]() { HandleTapAt(fx, fy); });
        },
        [this](float nx, float ny) {
            const float fx = static_cast<float>(HoloRenderer::kWidth) * 0.5f + nx * 124.0f;
            const float fy = static_cast<float>(HoloRenderer::kHeight) * 0.5f + ny * 150.0f;
            Application::GetInstance().Schedule([this, fx, fy]() { HandleDoubleTapAt(fx, fy); });
        });

    blow_.SetEnabled(cfg.blow_enabled);
    blow_.SetSensitivity(cfg.blow_sensitivity);
    blow_.SetCallback([this]() {
        Application::GetInstance().Schedule([this]() { HandleBlow(); });
    });

    weather_.Initialize(cfg.weather_city, cfg.weather_lat, cfg.weather_lon,
                        cfg.weather_use_manual_coords,
                        [this](const WeatherData& data, bool coords_resolved) {
                            Application::GetInstance().Schedule([this, data, coords_resolved]() {
                                OnWeatherUpdated(data, coords_resolved);
                            });
                        });
    if (cfg.display_mode == "weather") {
        active_view_ = ActiveView::kWeather;
    } else if (cfg.display_mode == "clock") {
        active_view_ = ActiveView::kClock;
    } else if (cfg.display_mode == "pet") {
        active_view_ = ActiveView::kPet;
    } else {
        active_view_ = ActiveView::kFestival;
    }
    last_alternate_switch_ms_ = esp_timer_get_time() / 1000;
}

const char* HoloFestManager::ViewIdString(ActiveView v) {
    switch (v) {
        case ActiveView::kWeather: return "weather";
        case ActiveView::kClock:   return "clock";
        case ActiveView::kPet:     return "pet";
        default:                   return "festival";
    }
}

void HoloFestManager::RestoreActiveViewOnStage(bool immediate) {
    ActiveView target;
    HoloRenderer::PetEmotion pet_emo;
    SceneRecipe copy;
    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        target = active_view_;
        pet_emo = pet_emotion_;
        if (active_recipe_) copy = *active_recipe_;
    }
    if (target == ActiveView::kWeather) {
        PushWeatherToStage(immediate);
    } else if (target == ActiveView::kClock) {
        stage_.ApplyClock(immediate);
    } else if (target == ActiveView::kPet) {
        stage_.ApplyPet(pet_emo, false, immediate);
    } else {
        stage_.ApplyRecipe(copy, immediate);
    }
}

void HoloFestManager::InitializeStageUi(lv_obj_t* parent, const lv_font_t* initial_font) {
    stage_.Initialize(display_, &optical_display_, parent, initial_font);
    stage_.SetEdgeCallbacks(
        [this](int rx, int ry) {
            Application::GetInstance().Schedule(
                [this, rx, ry]() { HandleTapAt(static_cast<float>(rx), static_cast<float>(ry)); });
        },
        [this](int delta) {
            Application::GetInstance().Schedule([this, delta]() { HandleHorizontalSwipe(delta); });
        },
        [this]() { Application::GetInstance().Schedule([this]() { ToggleStageVisibility(); }); },
        [this](int delta) {
            Application::GetInstance().Schedule([this, delta]() { HandleVerticalSwipe(delta); });
        });

    RefreshActiveTheme(true);
    const auto cfg = config_.Get();
    stage_.SetHudMode(cfg.hud_mode);
    if (cfg.display_mode == "weather") {
        PushWeatherToStage(true);
    } else if (cfg.display_mode == "clock") {
        stage_.ApplyClock(true);
    } else if (cfg.display_mode == "pet") {
        stage_.ApplyPet(HoloRenderer::PetEmotion::kNeutral, false, true);
    }
    stage_.SetVisible(cfg.stage_active);
}

void HoloFestManager::StartServices() {
    if (services_started_) return;
    services_started_ = true;

    stage_.RefreshFonts();
    RefreshActiveTheme(true);

    motion_.Start();

    auto& app = Application::GetInstance();
    auto& audio = app.GetAudioService();
    blow_.SetIdleGate(app.GetDeviceState() == kDeviceStateIdle);
    audio.SetRawInputObserver([this, &audio](const int16_t* pcm, size_t samples, int channels) {
        blow_.FeedPcm(pcm, samples, channels, audio.IsPlaybackIdle());
    });

    app.RegisterStateChangeCallback([this](DeviceState /*old_state*/, DeviceState new_state) {
        const bool is_idle = (new_state == kDeviceStateIdle);
        blow_.SetIdleGate(is_idle);

        const bool voice_active =
            (new_state == kDeviceStateListening || new_state == kDeviceStateSpeaking ||
             new_state == kDeviceStateConnecting);
        const bool speaking = (new_state == kDeviceStateSpeaking);
        const char* status = nullptr;
        if (new_state == kDeviceStateListening) {
            status = "正在聆听...";
        } else if (new_state == kDeviceStateConnecting) {
            status = "连接中...";
        } else if (new_state == kDeviceStateSpeaking) {
            status = "小智回复中...";
        }
        stage_.SetVoiceState(voice_active, speaking, status);

        // Auto-pop ElectronBot Particle Pet face during active XiaoZhi voice sessions!
        const bool vpet_on = config_.Get().voice_pet_enabled;
        HoloRenderer::PetEmotion target_emo = HoloRenderer::PetEmotion::kNeutral;
        bool should_show_pet = false;
        {
            std::lock_guard<std::mutex> lock(theme_mutex_);
            voice_speaking_ = speaking;
            if (voice_active && vpet_on && stage_.IsVisible()) {
                voice_pet_active_ = true;
                voice_pet_restore_at_ms_ = 0;
                should_show_pet = true;
                if (speaking) {
                    target_emo = (pet_emotion_ == HoloRenderer::PetEmotion::kNeutral)
                                     ? HoloRenderer::PetEmotion::kSpeaking
                                     : pet_emotion_;
                } else {
                    target_emo = HoloRenderer::PetEmotion::kListening;
                }
            } else if (!voice_active) {
                if (voice_pet_active_) {
                    voice_pet_restore_at_ms_ = (esp_timer_get_time() / 1000) + 2200;
                }
                if (active_view_ == ActiveView::kPet) {
                    target_emo = HoloRenderer::PetEmotion::kNeutral;
                    should_show_pet = true;
                }
            }
        }
        if (should_show_pet) {
            Application::GetInstance().Schedule([this, target_emo, speaking]() {
                if (stage_.IsVisible()) {
                    stage_.ApplyPet(target_emo, speaking, true);
                }
            });
        }
    });

    web_server_.RegisterNetworkEvents();
    weather_.Start();

    esp_timer_create_args_t timer_args = {
        .callback = &HoloFestManager::OnCalendarTimer,
        .arg = this,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "holo_cal_timer",
        .skip_unhandled_events = true,
    };
    if (esp_timer_create(&timer_args, &calendar_timer_) == ESP_OK) {
        esp_timer_start_periodic(calendar_timer_, 60ULL * 1000000ULL);
    }

    esp_timer_create_args_t alt_args = {
        .callback = &HoloFestManager::OnAlternateTimer,
        .arg = this,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "holo_alt_timer",
        .skip_unhandled_events = true,
    };
    if (esp_timer_create(&alt_args, &alternate_timer_) == ESP_OK) {
        esp_timer_start_periodic(alternate_timer_, 1000000ULL);  // Lightweight 1s check
    }

    ESP_LOGI(kTag, "HoloFest + Studio + Weather services started (stage_active=%d, disp_mode=%s)",
             stage_.IsVisible() ? 1 : 0, config_.Get().display_mode.c_str());
}

void HoloFestManager::OnCalendarTimer(void* arg) {
    auto* self = static_cast<HoloFestManager*>(arg);
    if (self == nullptr) return;
    Application::GetInstance().Schedule([self]() {
        self->rtc_.SyncFromSystemTime();
        self->RefreshActiveTheme(false);
    });
}

void HoloFestManager::OnAlternateTimer(void* arg) {
    auto* self = static_cast<HoloFestManager*>(arg);
    if (self == nullptr || !self->stage_.IsVisible()) return;

    const int64_t now_ms = esp_timer_get_time() / 1000;
    bool restore_from_vpet = false;
    {
        std::lock_guard<std::mutex> lock(self->theme_mutex_);
        if (self->voice_pet_active_ && self->voice_pet_restore_at_ms_ > 0 &&
            now_ms >= self->voice_pet_restore_at_ms_) {
            self->voice_pet_active_ = false;
            self->voice_pet_restore_at_ms_ = 0;
            restore_from_vpet = true;
        }
    }
    if (restore_from_vpet) {
        Application::GetInstance().Schedule([self]() { self->RestoreActiveViewOnStage(false); });
        return;
    }

    const auto cfg = self->config_.Get();
    const bool is_carousel = (cfg.display_mode == "alternate" || cfg.display_mode == "cycle_all" ||
                              cfg.display_mode == "cycle_full");
    if (!is_carousel) return;

    const auto dev_state = Application::GetInstance().GetDeviceState();
    if (dev_state == kDeviceStateListening || dev_state == kDeviceStateSpeaking ||
        dev_state == kDeviceStateConnecting) {
        return;  // Do not interrupt active voice session
    }

    int64_t last_ms = 0;
    ActiveView cur_view = ActiveView::kFestival;
    {
        std::lock_guard<std::mutex> lock(self->theme_mutex_);
        if (self->voice_pet_active_) return;
        last_ms = self->last_alternate_switch_ms_;
        cur_view = self->active_view_;
    }
    if (now_ms - last_ms < static_cast<int64_t>(cfg.alternate_interval_sec) * 1000LL) {
        return;
    }
    std::string next_view = "weather";
    if (cfg.display_mode == "alternate") {
        next_view = (cur_view == ActiveView::kFestival) ? "weather" : "festival";
    } else if (cfg.display_mode == "cycle_all") {
        if (cur_view == ActiveView::kFestival) next_view = "weather";
        else if (cur_view == ActiveView::kWeather) next_view = "clock";
        else next_view = "festival";
    } else {  // "cycle_full": festival -> weather -> clock -> pet -> festival
        if (cur_view == ActiveView::kFestival) next_view = "weather";
        else if (cur_view == ActiveView::kWeather) next_view = "clock";
        else if (cur_view == ActiveView::kClock) next_view = "pet";
        else next_view = "festival";
    }
    Application::GetInstance().Schedule(
        [self, next_view]() { self->SwitchView(next_view, false); });
}

void HoloFestManager::GetCurrentCalendarDate(int& year, int& month, int& day) const {
    time_t now = std::time(nullptr);
    struct tm tm_now = {};
    localtime_r(&now, &tm_now);
    year = tm_now.tm_year + 1900;
    month = tm_now.tm_mon + 1;
    day = tm_now.tm_mday;
}

void HoloFestManager::RefreshActiveTheme(bool force_apply) {
    const auto cfg = config_.Get();
    int y = 0, m = 0, d = 0;
    GetCurrentCalendarDate(y, m, d);
    const int day_key = y * 10000 + m * 100 + d;

    auto next_recipe = std::make_unique<SceneRecipe>();
    std::string resolved_id;
    std::string resolved_name;

    const int slot_num = SceneSlotStore::ParseSlotId(cfg.theme_mode);
    if (slot_num > 0 && slots_.LoadSlot(slot_num, *next_recipe)) {
        resolved_id = SceneSlotStore::SlotIdString(slot_num);
        resolved_name = next_recipe->name;
    } else if (cfg.theme_mode == "auto") {
        if (!force_apply && day_key == last_auto_day_key_) {
            return;
        }
        last_auto_day_key_ = day_key;
        const auto& spec = FestivalRegistry::ResolveAuto(y, m, d, cfg);
        SceneRecipe::FillFromThemeSpec(spec, cfg.custom_day_name, *next_recipe);
        resolved_id = spec.id;
        resolved_name = next_recipe->name;
    } else {
        const ThemeSpec* spec = FestivalRegistry::Find(cfg.theme_mode);
        if (spec == nullptr) {
            spec = &FestivalRegistry::ResolveAuto(y, m, d, cfg);
        }
        SceneRecipe::FillFromThemeSpec(*spec, cfg.custom_day_name, *next_recipe);
        resolved_id = spec->id;
        resolved_name = next_recipe->name;
    }

    bool changed = force_apply;
    bool in_festival_view = true;
    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        in_festival_view = (active_view_ == ActiveView::kFestival);
        if (active_id_ != resolved_id) {
            changed = true;
        }
        if (changed) {
            active_id_ = resolved_id;
            active_name_ = resolved_name;
            *active_recipe_ = *next_recipe;
        }
    }
    if (changed && in_festival_view) {
        stage_.ApplyRecipe(*next_recipe, force_apply);
        ESP_LOGI(kTag, "Active theme -> %s (%s) [mode=%s]", resolved_name.c_str(),
                 resolved_id.c_str(), cfg.theme_mode.c_str());
    }
}

void HoloFestManager::PushWeatherToStage(bool immediate) {
    const WeatherData data = weather_.GetData();
    bool is_preview = false;
    WeatherCondition prev_cond = WeatherCondition::kSunnyDay;
    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        is_preview = weather_preview_active_;
        prev_cond = weather_preview_cond_;
    }
    stage_.ApplyWeather(data, is_preview, prev_cond, immediate);
}

void HoloFestManager::OnWeatherUpdated(const WeatherData& data, bool coords_resolved) {
    if (coords_resolved) {
        const auto cfg = config_.Get();
        config_.UpdateWeatherLocation(data.city, data.lat, data.lon, cfg.weather_use_manual_coords);
    }
    bool in_weather = false;
    bool is_preview = false;
    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        in_weather = (active_view_ == ActiveView::kWeather);
        is_preview = weather_preview_active_;
    }
    if (in_weather && !is_preview) {
        PushWeatherToStage(false);
    }
}

bool HoloFestManager::SwitchView(const std::string& view_name, bool ensure_stage_visible,
                                 std::string* out_view) {
    ActiveView target;
    bool ok = true;
    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        if (view_name == "weather" || view_name == "天气") {
            target = ActiveView::kWeather;
        } else if (view_name == "festival" || view_name == "term" || view_name == "节气" ||
                   view_name == "节日" || view_name == "节气节日") {
            target = ActiveView::kFestival;
        } else if (view_name == "clock" || view_name == "time" || view_name == "时钟" ||
                   view_name == "全息时钟" || view_name == "表盘") {
            target = ActiveView::kClock;
        } else if (view_name == "pet" || view_name == "robot" || view_name == "桌宠" ||
                   view_name == "粒子桌宠" || view_name == "表情" || view_name == "小智表情") {
            target = ActiveView::kPet;
        } else if (view_name == "toggle" || view_name == "切换") {
            if (active_view_ == ActiveView::kFestival) target = ActiveView::kWeather;
            else if (active_view_ == ActiveView::kWeather) target = ActiveView::kClock;
            else if (active_view_ == ActiveView::kClock) target = ActiveView::kPet;
            else target = ActiveView::kFestival;
        } else {
            ok = false;
            target = active_view_;
        }
        if (ok) {
            active_view_ = target;
            voice_pet_active_ = false;
            voice_pet_restore_at_ms_ = 0;
            last_alternate_switch_ms_ = esp_timer_get_time() / 1000;
        }
    }
    if (!ok) return false;

    if (out_view != nullptr) {
        *out_view = ViewIdString(target);
    }

    Application::GetInstance().Schedule([this, target, ensure_stage_visible]() {
        bool was_hidden = !stage_.IsVisible();
        if (ensure_stage_visible && was_hidden) {
            config_.UpdateStageActive(true);
            stage_.SetVisible(true);
        }
        RestoreActiveViewOnStage(was_hidden);
    });
    ESP_LOGI(kTag, "Switched view -> %s", ViewIdString(target));
    return true;
}

bool HoloFestManager::SetDisplayMode(const std::string& mode, int interval_sec) {
    std::string norm = mode;
    if (mode == "节气" || mode == "节日" || mode == "节气节日" || mode == "only_festival") {
        norm = "festival";
    } else if (mode == "天气" || mode == "仅天气" || mode == "only_weather") {
        norm = "weather";
    } else if (mode == "时钟" || mode == "仅时钟" || mode == "only_clock") {
        norm = "clock";
    } else if (mode == "桌宠" || mode == "仅桌宠" || mode == "粒子表情" || mode == "only_pet") {
        norm = "pet";
    } else if (mode == "交替" || mode == "轮播" || mode == "交替轮播" || mode == "both") {
        norm = "alternate";
    } else if (mode == "三屏轮播" || mode == "节气天气时钟" || mode == "clock_weather_festival") {
        norm = "cycle_all";
    } else if (mode == "四屏轮播" || mode == "全部轮播" || mode == "all") {
        norm = "cycle_full";
    }
    if (norm != "festival" && norm != "weather" && norm != "clock" && norm != "pet" &&
        norm != "alternate" && norm != "cycle_all" && norm != "cycle_full") {
        return false;
    }

    const auto prev = config_.Get();
    const int eff_sec = (interval_sec >= 10) ? interval_sec : prev.alternate_interval_sec;
    const auto updated = config_.UpdateDisplayMode(norm, eff_sec);
    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        last_alternate_switch_ms_ = esp_timer_get_time() / 1000;
    }

    if (updated.display_mode == "weather") {
        SwitchView("weather", true);
    } else if (updated.display_mode == "clock") {
        SwitchView("clock", true);
    } else if (updated.display_mode == "pet") {
        SwitchView("pet", true);
    } else if (updated.display_mode == "festival") {
        SwitchView("festival", true);
    }
    ESP_LOGI(kTag, "Display mode -> %s (interval=%ds)", updated.display_mode.c_str(),
             updated.alternate_interval_sec);
    return true;
}

void HoloFestManager::SetVoicePetEnabled(bool enabled) {
    config_.UpdateVoicePetEnabled(enabled);
}

void HoloFestManager::OnEmotionChanged(const char* emotion) {
    if (emotion == nullptr || emotion[0] == '\0') return;
    const auto parsed = HoloRenderer::ParsePetEmotion(emotion);
    bool live_pet = false;
    bool speaking = false;
    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        pet_emotion_ = parsed;
        live_pet = (active_view_ == ActiveView::kPet || voice_pet_active_);
        speaking = voice_speaking_;
    }
    if (live_pet) {
        Application::GetInstance().Schedule(
            [this, parsed, speaking]() { stage_.UpdatePetEmotion(parsed, speaking); });
    }
}

bool HoloFestManager::SetWeatherCity(const std::string& city, bool use_manual_coords, double lat,
                                     double lon, bool refresh_now) {
    if (city.empty() && !use_manual_coords) return false;
    std::string save_city = city.empty() ? config_.Get().weather_city : city;
    double save_lat = use_manual_coords ? lat : config_.Get().weather_lat;
    double save_lon = use_manual_coords ? lon : config_.Get().weather_lon;

    if (!use_manual_coords) {
        double bl = 0.0, bo = 0.0;
        std::string canonical;
        if (WeatherService::LookupBuiltinChineseCity(save_city, bl, bo, canonical)) {
            save_city = canonical;
            save_lat = bl;
            save_lon = bo;
        }
    }

    const auto cfg =
        config_.UpdateWeatherLocation(save_city, save_lat, save_lon, use_manual_coords);
    weather_.SetLocation(cfg.weather_city, cfg.weather_lat, cfg.weather_lon,
                         cfg.weather_use_manual_coords, refresh_now);

    bool in_weather = false;
    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        weather_preview_active_ = false;
        in_weather = (active_view_ == ActiveView::kWeather);
    }
    if (in_weather) {
        Application::GetInstance().Schedule([this]() { PushWeatherToStage(false); });
    }
    return true;
}

bool HoloFestManager::PreviewWeather(const std::string& condition_or_live, std::string* out_label) {
    if (condition_or_live == "live" || condition_or_live == "auto" ||
        condition_or_live == "real" || condition_or_live.find("实时") != std::string::npos ||
        condition_or_live.find("恢复") != std::string::npos) {
        {
            std::lock_guard<std::mutex> lock(theme_mutex_);
            weather_preview_active_ = false;
            active_view_ = ActiveView::kWeather;
            last_alternate_switch_ms_ = esp_timer_get_time() / 1000;
        }
        weather_.RequestRefresh();
        Application::GetInstance().Schedule([this]() {
            if (!stage_.IsVisible()) {
                config_.UpdateStageActive(true);
                stage_.SetVisible(true);
            }
            PushWeatherToStage(false);
        });
        if (out_label) *out_label = "实时天气";
        return true;
    }

    WeatherCondition cond = WeatherCondition::kSunnyDay;
    if (!WeatherService::ParseCondition(condition_or_live, cond)) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        weather_preview_active_ = true;
        weather_preview_cond_ = cond;
        active_view_ = ActiveView::kWeather;
        last_alternate_switch_ms_ = esp_timer_get_time() / 1000;
    }
    Application::GetInstance().Schedule([this]() {
        if (!stage_.IsVisible()) {
            config_.UpdateStageActive(true);
            stage_.SetVisible(true);
        }
        PushWeatherToStage(false);
    });
    if (out_label) *out_label = WeatherService::ConditionNameZh(cond);
    return true;
}

void HoloFestManager::RequestWeatherRefresh() { weather_.RequestRefresh(); }

void HoloFestManager::HandleHorizontalSwipe(int delta) {
    ActiveView cur_view;
    WeatherCondition cur_cond;
    HoloRenderer::PetEmotion cur_pet;
    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        cur_view = active_view_;
        cur_cond = weather_preview_active_ ? weather_preview_cond_ : weather_.GetData().condition;
        cur_pet = pet_emotion_;
    }
    if (cur_view == ActiveView::kWeather) {
        const WeatherCondition next = WeatherService::NextCondition(cur_cond, delta);
        PreviewWeather(WeatherService::ConditionId(next));
    } else if (cur_view == ActiveView::kPet) {
        const auto next_emo = HoloRenderer::NextPetEmotion(cur_pet, delta);
        {
            std::lock_guard<std::mutex> lock(theme_mutex_);
            pet_emotion_ = next_emo;
        }
        stage_.UpdatePetEmotion(next_emo, next_emo == HoloRenderer::PetEmotion::kSpeaking);
        ShowStatusToast(std::string("桌宠：") + HoloRenderer::PetEmotionNameZh(next_emo), 1400);
    } else if (cur_view == ActiveView::kClock) {
        TriggerEffect(EffectType::kSparkle, false);
    } else {
        CycleTheme(delta);
    }
}

void HoloFestManager::HandleVerticalSwipe(int /*delta*/) {
    // Up/down swipe in ANY mode immediately cycles Festival -> Weather -> Clock -> Pet!
    std::string next_view;
    if (SwitchView("toggle", true, &next_view)) {
        const char* zh = "节气节日";
        if (next_view == "weather") zh = "实时天气";
        else if (next_view == "clock") zh = "全息时钟";
        else if (next_view == "pet") zh = "粒子桌宠";
        ShowStatusToast(std::string("视图：") + zh, 1400);
    }
}

bool HoloFestManager::SwitchTheme(const std::string& theme_id_or_auto,
                                  std::string* out_active_name, std::string* out_atmosphere) {
    const auto cur_cfg = config_.Get();
    auto recipe = std::make_shared<SceneRecipe>();
    std::string mode_to_save;
    std::string resolved_id;
    std::string atmosphere;

    const int slot_num = SceneSlotStore::ParseSlotId(theme_id_or_auto);
    if (slot_num > 0) {
        if (!slots_.LoadSlot(slot_num, *recipe)) {
            return false;
        }
        resolved_id = SceneSlotStore::SlotIdString(slot_num);
        mode_to_save = resolved_id;
        atmosphere = std::string("已切换到你在浮光工坊打造的自定义全息主题「") + recipe->name +
                     "」，三层霓虹辉光与景深粒子正在棱镜中悬浮绽放。";
    } else if (theme_id_or_auto == "auto" || theme_id_or_auto == "AUTO" ||
               theme_id_or_auto == "自动" || theme_id_or_auto == "自动历法") {
        mode_to_save = "auto";
        int y = 0, m = 0, d = 0;
        GetCurrentCalendarDate(y, m, d);
        const auto& spec = FestivalRegistry::ResolveAuto(y, m, d, cur_cfg);
        SceneRecipe::FillFromThemeSpec(spec, cur_cfg.custom_day_name, *recipe);
        resolved_id = spec.id;
        atmosphere = spec.atmosphere;
    } else {
        const ThemeSpec* target = FestivalRegistry::Find(theme_id_or_auto);
        if (target == nullptr) {
            return false;
        }
        SceneRecipe::FillFromThemeSpec(*target, cur_cfg.custom_day_name, *recipe);
        resolved_id = target->id;
        mode_to_save = target->id;
        atmosphere = target->atmosphere;
    }

    auto cfg = config_.UpdateThemeMode(mode_to_save);
    if (!cfg.stage_active) {
        cfg = config_.UpdateStageActive(true);
    }

    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        active_id_ = resolved_id;
        active_name_ = recipe->name;
        *active_recipe_ = *recipe;
        active_view_ = ActiveView::kFestival;
        last_alternate_switch_ms_ = esp_timer_get_time() / 1000;
    }

    Application::GetInstance().Schedule([this, recipe]() {
        if (!stage_.IsVisible()) {
            stage_.SetVisible(true);
            stage_.ApplyRecipe(*recipe, true);
        } else {
            stage_.ApplyRecipe(*recipe, false);
        }
    });

    if (out_active_name != nullptr) {
        *out_active_name = recipe->name;
    }
    if (out_atmosphere != nullptr) {
        *out_atmosphere = atmosphere;
    }
    return true;
}

void HoloFestManager::CycleTheme(int delta) {
    // Build unified cycle list: 29 built-in themes + all saved custom DIY slots.
    std::vector<std::string> ids;
    ids.reserve(FestivalRegistry::Count() + SceneSlotStore::kSlotCount);
    for (size_t i = 0; i < FestivalRegistry::Count(); ++i) {
        ids.emplace_back(FestivalRegistry::At(i).id);
    }
    for (int s = 1; s <= SceneSlotStore::kSlotCount; ++s) {
        if (slots_.GetMeta(s).used) {
            ids.push_back(SceneSlotStore::SlotIdString(s));
        }
    }
    if (ids.empty()) return;

    std::string cur_id;
    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        cur_id = active_id_;
    }

    int idx = 0;
    for (size_t i = 0; i < ids.size(); ++i) {
        if (ids[i] == cur_id) {
            idx = static_cast<int>(i);
            break;
        }
    }
    const int n = static_cast<int>(ids.size());
    int next_idx = (idx + delta) % n;
    if (next_idx < 0) next_idx += n;
    SwitchTheme(ids[next_idx]);
}

void HoloFestManager::PreviewRecipe(std::shared_ptr<SceneRecipe> recipe) {
    if (!recipe) return;
    recipe->Sanitize();
    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        active_id_ = "preview";
        active_name_ = recipe->name;
        *active_recipe_ = *recipe;
    }
    Application::GetInstance().Schedule([this, recipe]() {
        if (!stage_.IsVisible()) {
            stage_.SetVisible(true);
        }
        stage_.ApplyRecipe(*recipe, true);  // Immediate push for live Studio responsiveness!
    });
}

bool HoloFestManager::SaveRecipeToSlot(int slot_1_to_4, std::shared_ptr<SceneRecipe> recipe,
                                       bool activate) {
    if (!recipe || slot_1_to_4 < 1 || slot_1_to_4 > SceneSlotStore::kSlotCount) {
        return false;
    }
    recipe->Sanitize();
    if (!slots_.SaveSlot(slot_1_to_4, *recipe)) {
        return false;
    }
    if (activate) {
        const std::string slot_id = SceneSlotStore::SlotIdString(slot_1_to_4);
        auto cfg = config_.UpdateThemeMode(slot_id);
        if (!cfg.stage_active) {
            config_.UpdateStageActive(true);
        }
        {
            std::lock_guard<std::mutex> lock(theme_mutex_);
            active_id_ = slot_id;
            active_name_ = recipe->name;
            *active_recipe_ = *recipe;
        }
        Application::GetInstance().Schedule([this, recipe]() {
            if (!stage_.IsVisible()) {
                stage_.SetVisible(true);
                stage_.ApplyRecipe(*recipe, true);
            } else {
                stage_.ApplyRecipe(*recipe, false);
            }
        });
    }
    return true;
}

bool HoloFestManager::DeleteSlot(int slot_1_to_4) {
    if (slot_1_to_4 < 1 || slot_1_to_4 > SceneSlotStore::kSlotCount) return false;
    const std::string slot_id = SceneSlotStore::SlotIdString(slot_1_to_4);
    slots_.DeleteSlot(slot_1_to_4);
    if (config_.Get().theme_mode == slot_id) {
        SwitchTheme("auto");
    }
    return true;
}

cJSON* HoloFestManager::BuildRecipeJson(const std::string& target) const {
    auto tmp = std::make_unique<SceneRecipe>();
    int slot = SceneSlotStore::ParseSlotId(target);
    if (slot == 0 && target.size() == 1 && target[0] >= '1' && target[0] <= '4') {
        slot = target[0] - '0';
    }
    if (slot > 0) {
        if (!slots_.LoadSlot(slot, *tmp)) {
            return nullptr;
        }
        return SceneRecipe::ToJson(*tmp);
    }
    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        if (active_recipe_) {
            *tmp = *active_recipe_;
        }
    }
    return SceneRecipe::ToJson(*tmp);
}

void HoloFestManager::TriggerEffect(EffectType effect, bool ensure_stage_visible) {
    if (effect == EffectType::kNone) return;
    Application::GetInstance().Schedule([this, effect, ensure_stage_visible]() {
        if (ensure_stage_visible && !stage_.IsVisible()) {
            config_.UpdateStageActive(true);
            stage_.SetVisible(true);
        }
        stage_.TriggerEffect(effect);
    });
}

void HoloFestManager::HandleTap() {
    HandleTapAt(static_cast<float>(HoloRenderer::kWidth) * 0.5f,
                static_cast<float>(HoloRenderer::kHeight) * 0.36f);
}

void HoloFestManager::HandleTapAt(float fx, float fy) {
    if (!stage_.IsVisible()) return;
    EffectType eff = EffectType::kSparkle;
    bool cycle_pet_emo = false;
    HoloRenderer::PetEmotion next_pet_emo = HoloRenderer::PetEmotion::kNeutral;
    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        if (voice_pet_active_ || active_view_ == ActiveView::kPet) {
            next_pet_emo = HoloRenderer::NextPetEmotion(pet_emotion_, 1);
            pet_emotion_ = next_pet_emo;
            cycle_pet_emo = true;
            eff = EffectType::kSparkle;
        } else if (active_view_ == ActiveView::kClock) {
            eff = EffectType::kSparkle;
        } else if (active_view_ == ActiveView::kWeather) {
            const WeatherCondition c =
                weather_preview_active_ ? weather_preview_cond_ : weather_.GetData().condition;
            eff = (c == WeatherCondition::kThunderstorm) ? EffectType::kThunder
                                                         : EffectType::kSparkle;
        } else if (active_recipe_) {
            eff = active_recipe_->tap_effect;
        }
    }
    if (cycle_pet_emo) {
        stage_.UpdatePetEmotion(next_pet_emo, next_pet_emo == HoloRenderer::PetEmotion::kSpeaking);
        ShowStatusToast(std::string("桌宠：") + HoloRenderer::PetEmotionNameZh(next_pet_emo), 1400);
    }
    stage_.TriggerEffectAt(eff, fx, fy);
}

void HoloFestManager::HandleDoubleTap() {
    HandleDoubleTapAt(static_cast<float>(HoloRenderer::kWidth) * 0.5f,
                      static_cast<float>(HoloRenderer::kHeight) * 0.30f);
}

void HoloFestManager::HandleDoubleTapAt(float fx, float fy) {
    if (!stage_.IsVisible()) return;
    EffectType eff = EffectType::kFireworks;
    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        if (voice_pet_active_ || active_view_ == ActiveView::kPet ||
            active_view_ == ActiveView::kClock) {
            eff = EffectType::kFireworks;
        } else if (active_view_ == ActiveView::kWeather) {
            const WeatherCondition c =
                weather_preview_active_ ? weather_preview_cond_ : weather_.GetData().condition;
            if (c == WeatherCondition::kThunderstorm) eff = EffectType::kThunder;
            else if (c == WeatherCondition::kSnow) eff = EffectType::kSnowStorm;
            else if (c == WeatherCondition::kSunnyDay) eff = EffectType::kFireworks;
            else eff = EffectType::kSparkle;
        } else if (active_recipe_) {
            eff = active_recipe_->double_tap_effect;
        }
    }
    stage_.TriggerEffectAt(eff, fx, fy);
}

void HoloFestManager::HandleBlow() {
    if (!stage_.IsVisible()) return;
    EffectType eff = EffectType::kWindBlow;
    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        if (voice_pet_active_ || active_view_ == ActiveView::kPet ||
            active_view_ == ActiveView::kClock || active_view_ == ActiveView::kWeather) {
            eff = EffectType::kWindBlow;  // Scatter clouds, clock stardust, or startle pet!
        } else if (active_recipe_) {
            eff = active_recipe_->blow_effect;
        }
    }
    stage_.TriggerEffect(eff);
}

void HoloFestManager::SetPrismMode(bool enable) {
    const auto cfg = config_.UpdateMirror(enable, false);
    Application::GetInstance().Schedule([this, cfg]() {
        optical_display_.SetPrismMirror(cfg.mirror_x, cfg.mirror_y);
        ShowStatusToast(cfg.mirror_x ? "棱镜镜像：开" : "棱镜镜像：关");
    });
}

void HoloFestManager::TogglePrismMode() {
    const auto cur = config_.Get();
    const bool enable = !(cur.mirror_x || cur.mirror_y);
    SetPrismMode(enable);
}

void HoloFestManager::CycleHudMode() {
    const auto cur = config_.Get();
    std::string next_mode = "auto_hide";
    const char* label = "文字：3秒淡出";
    if (cur.hud_mode == "always") {
        next_mode = "auto_hide";
        label = "文字：3秒淡出";
    } else if (cur.hud_mode == "auto_hide") {
        next_mode = "off";
        label = "文字：隐藏";
    } else {
        next_mode = "always";
        label = "文字：常驻";
    }
    const auto cfg = config_.UpdateDisplay(cur.mirror_x, cur.mirror_y, cur.brightness,
                                           cur.burn_in_protect, cur.stage_active, next_mode,
                                           cur.screen_rotation);
    std::string toast_msg(label);
    Application::GetInstance().Schedule([this, cfg, toast_msg = std::move(toast_msg)]() {
        stage_.SetHudMode(cfg.hud_mode);
        ShowStatusToast(toast_msg);
    });
}

int HoloFestManager::GetOutputVolume() const {
    auto* codec = Board::GetInstance().GetAudioCodec();
    if (codec == nullptr) return 70;
    return std::clamp(codec->output_volume(), 0, 100);
}

int HoloFestManager::SetOutputVolume(int volume, bool show_osd) {
    const int clamped = std::clamp(volume, 0, 100);
    Application::GetInstance().Schedule([this, clamped, show_osd]() {
        if (auto* codec = Board::GetInstance().GetAudioCodec()) {
            codec->SetOutputVolume(clamped);
        }
        if (show_osd) {
            char buf[32];
            if (clamped == 0) {
                std::snprintf(buf, sizeof(buf), "音量：静音");
            } else {
                std::snprintf(buf, sizeof(buf), "音量 %d%%", clamped);
            }
            ShowStatusToast(buf);
        }
    });
    return clamped;
}

int HoloFestManager::AdjustOutputVolume(int delta) {
    const int cur = GetOutputVolume();
    const int target = std::clamp(cur + delta, 0, 100);
    return SetOutputVolume(target, true);
}

void HoloFestManager::ShowStatusToast(const std::string& text, int64_t duration_ms) {
    if (stage_.IsVisible()) {
        stage_.ShowOsdToast(text, duration_ms);
    } else if (display_ != nullptr) {
        display_->ShowNotification(text, static_cast<int>(duration_ms));
    }
}

void HoloFestManager::ToggleStageVisibility() { SetStageVisible(!stage_.IsVisible()); }

void HoloFestManager::SetStageVisible(bool visible) {
    config_.UpdateStageActive(visible);
    Application::GetInstance().Schedule([this, visible]() { stage_.SetVisible(visible); });
}

void HoloFestManager::OnChatMessage(const char* /*role*/, const char* content) {
    if (content != nullptr && content[0] != '\0' && stage_.IsVisible()) {
        stage_.SetEdgeSubtitle(content);
    }
}

void HoloFestManager::ApplyDisplaySettings(bool mirror_x, bool mirror_y, uint8_t brightness,
                                           bool burn_in_protect, bool stage_active,
                                           const std::string& hud_mode, int screen_rotation) {
    const auto cfg = config_.UpdateDisplay(mirror_x, mirror_y, brightness, burn_in_protect,
                                           stage_active, hud_mode, screen_rotation);
    Application::GetInstance().Schedule([this, cfg]() {
        optical_display_.SetDisplayTransform(cfg.screen_rotation, cfg.mirror_x, cfg.mirror_y);
        optical_display_.SetBrightness(cfg.brightness);
        optical_display_.SetBurnInProtection(cfg.burn_in_protect);
        stage_.SetHudMode(cfg.hud_mode);
        stage_.SetVisible(cfg.stage_active);
    });
}

void HoloFestManager::ApplySensorSettings(bool tap_enabled, int tap_sensitivity, bool blow_enabled,
                                          int blow_sensitivity) {
    const auto cfg =
        config_.UpdateSensors(tap_enabled, tap_sensitivity, blow_enabled, blow_sensitivity);
    motion_.SetEnabled(cfg.tap_enabled);
    motion_.SetSensitivity(cfg.tap_sensitivity);
    blow_.SetEnabled(cfg.blow_enabled);
    blow_.SetSensitivity(cfg.blow_sensitivity);
}

void HoloFestManager::ApplyCustomDaySettings(bool enabled, int month, int day,
                                             const std::string& name) {
    config_.UpdateCustomDay(enabled, month, day, name);
    Application::GetInstance().Schedule([this]() { RefreshActiveTheme(true); });
}

cJSON* HoloFestManager::BuildMcpStatusJson() const {
    const auto cfg = config_.Get();
    const auto wx = weather_.GetData();
    std::string act_id;
    std::string act_name;
    ActiveView cur_view = ActiveView::kFestival;
    bool wx_prev = false;
    WeatherCondition wx_prev_cond = WeatherCondition::kSunnyDay;
    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        act_id = active_id_;
        act_name = active_name_;
        cur_view = active_view_;
        wx_prev = weather_preview_active_;
        wx_prev_cond = weather_preview_cond_;
    }
    int y = 0, m = 0, d = 0;
    GetCurrentCalendarDate(y, m, d);
    const auto next = FestivalRegistry::GetNextMajorFestival(y, m, d, cfg);
    const std::string ip_url = web_server_.IpUrl();

    cJSON* root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "active_view", ViewIdString(cur_view));
    cJSON_AddStringToObject(root, "display_mode", cfg.display_mode.c_str());
    cJSON_AddNumberToObject(root, "alternate_interval_sec", cfg.alternate_interval_sec);
    cJSON_AddBoolToObject(root, "voice_pet_enabled", cfg.voice_pet_enabled);
    cJSON_AddStringToObject(root, "active_theme_id", act_id.c_str());
    cJSON_AddStringToObject(root, "active_theme_name", act_name.c_str());
    cJSON_AddStringToObject(root, "theme_mode", cfg.theme_mode.c_str());
    cJSON_AddStringToObject(root, "weather_city", cfg.weather_city.c_str());
    cJSON_AddBoolToObject(root, "weather_valid", wx.valid);
    cJSON_AddStringToObject(
        root, "weather_condition",
        WeatherService::ConditionId(wx_prev ? wx_prev_cond : wx.condition));
    cJSON_AddStringToObject(
        root, "weather_condition_zh",
        wx_prev ? WeatherService::ConditionNameZh(wx_prev_cond) : wx.condition_zh.c_str());
    if (wx.valid) {
        cJSON_AddNumberToObject(root, "weather_temp_c", wx.temperature_c);
        cJSON_AddNumberToObject(root, "weather_wind_kmh", wx.wind_speed_kmh);
        cJSON_AddBoolToObject(root, "weather_is_day", wx.is_day);
    }
    cJSON_AddBoolToObject(root, "weather_preview", wx_prev);
    cJSON_AddBoolToObject(root, "stage_active", stage_.IsVisible());
    cJSON_AddNumberToObject(root, "volume", GetOutputVolume());
    cJSON_AddStringToObject(root, "hud_mode", cfg.hud_mode.c_str());
    cJSON_AddBoolToObject(root, "prism_mirror_x", cfg.mirror_x);
    cJSON_AddBoolToObject(root, "prism_mirror_y", cfg.mirror_y);
    cJSON_AddStringToObject(root, "next_festival", next.name_zh);
    cJSON_AddNumberToObject(root, "days_to_next_festival", next.days_remaining);
    cJSON_AddStringToObject(root, "web_url_mdns", web_server_.MdnsUrl().c_str());
    cJSON_AddStringToObject(root, "web_url_ip",
                            ip_url.empty() ? "Wi-Fi not connected" : ip_url.c_str());

    cJSON* saved_slots = cJSON_AddArrayToObject(root, "custom_slots");
    for (int s = 1; s <= SceneSlotStore::kSlotCount; ++s) {
        const auto meta = slots_.GetMeta(s);
        if (meta.used) {
            cJSON* it = cJSON_CreateObject();
            cJSON_AddStringToObject(it, "id", SceneSlotStore::SlotIdString(s).c_str());
            cJSON_AddStringToObject(it, "name", meta.name.c_str());
            cJSON_AddItemToArray(saved_slots, it);
        }
    }
    return root;
}

cJSON* HoloFestManager::BuildWebStatusJson() const {
    const auto cfg = config_.Get();
    const auto wx = weather_.GetData();
    std::string act_id;
    std::string act_name;
    ActiveView cur_view = ActiveView::kFestival;
    bool wx_prev = false;
    WeatherCondition wx_prev_cond = WeatherCondition::kSunnyDay;
    {
        std::lock_guard<std::mutex> lock(theme_mutex_);
        act_id = active_id_;
        act_name = active_name_;
        cur_view = active_view_;
        wx_prev = weather_preview_active_;
        wx_prev_cond = weather_preview_cond_;
    }
    int y = 0, m = 0, d = 0;
    GetCurrentCalendarDate(y, m, d);
    const auto next = FestivalRegistry::GetNextMajorFestival(y, m, d, cfg);

    cJSON* root = cJSON_CreateObject();
    if (root == nullptr) return nullptr;

    cJSON_AddStringToObject(root, "active_view", ViewIdString(cur_view));
    cJSON_AddStringToObject(root, "display_mode", cfg.display_mode.c_str());
    cJSON_AddNumberToObject(root, "alternate_interval_sec", cfg.alternate_interval_sec);
    cJSON_AddBoolToObject(root, "voice_pet_enabled", cfg.voice_pet_enabled);
    cJSON_AddStringToObject(root, "weather_city", cfg.weather_city.c_str());
    cJSON_AddNumberToObject(root, "weather_lat", cfg.weather_lat);
    cJSON_AddNumberToObject(root, "weather_lon", cfg.weather_lon);
    cJSON_AddBoolToObject(root, "weather_use_manual_coords", cfg.weather_use_manual_coords);
    cJSON_AddBoolToObject(root, "weather_valid", wx.valid);
    cJSON_AddNumberToObject(root, "weather_temp_c", wx.temperature_c);
    cJSON_AddNumberToObject(root, "weather_wind_kmh", wx.wind_speed_kmh);
    cJSON_AddBoolToObject(root, "weather_is_day", wx.is_day);
    cJSON_AddStringToObject(root, "weather_condition",
                            WeatherService::ConditionId(wx_prev ? wx_prev_cond : wx.condition));
    cJSON_AddStringToObject(
        root, "weather_condition_zh",
        wx_prev ? WeatherService::ConditionNameZh(wx_prev_cond) : wx.condition_zh.c_str());
    cJSON_AddBoolToObject(root, "weather_preview", wx_prev);
    cJSON_AddStringToObject(root, "weather_error", wx.last_error.c_str());

    cJSON_AddStringToObject(root, "active_id", act_id.c_str());
    cJSON_AddStringToObject(root, "active_name", act_name.c_str());
    cJSON_AddStringToObject(root, "theme_mode", cfg.theme_mode.c_str());
    cJSON_AddStringToObject(root, "ip", web_server_.IpAddress().c_str());
    cJSON_AddStringToObject(root, "mdns_url", web_server_.MdnsUrl().c_str());
    cJSON_AddNumberToObject(root, "free_sram",
                            static_cast<double>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
    cJSON_AddNumberToObject(root, "free_psram",
                            static_cast<double>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
    cJSON_AddStringToObject(root, "next_festival", next.name_zh);
    cJSON_AddNumberToObject(root, "next_days", next.days_remaining);

    cJSON_AddNumberToObject(root, "screen_rotation", cfg.screen_rotation);
    cJSON_AddBoolToObject(root, "mirror_x", cfg.mirror_x);
    cJSON_AddBoolToObject(root, "mirror_y", cfg.mirror_y);
    cJSON_AddNumberToObject(root, "brightness", cfg.brightness);
    cJSON_AddNumberToObject(root, "volume", GetOutputVolume());
    cJSON_AddBoolToObject(root, "burn_in_protect", cfg.burn_in_protect);
    cJSON_AddStringToObject(root, "hud_mode", cfg.hud_mode.c_str());
    cJSON_AddBoolToObject(root, "hud_auto_hide", cfg.hud_mode == "auto_hide");
    cJSON_AddBoolToObject(root, "stage_active", stage_.IsVisible());

    cJSON_AddBoolToObject(root, "tap_enabled", cfg.tap_enabled);
    cJSON_AddNumberToObject(root, "tap_sensitivity", cfg.tap_sensitivity);
    cJSON_AddBoolToObject(root, "imu_ready", motion_.IsReady());
    cJSON_AddBoolToObject(root, "blow_enabled", cfg.blow_enabled);
    cJSON_AddNumberToObject(root, "blow_sensitivity", cfg.blow_sensitivity);

    cJSON_AddBoolToObject(root, "custom_day_enabled", cfg.custom_day_enabled);
    cJSON_AddNumberToObject(root, "custom_day_month", cfg.custom_day_month);
    cJSON_AddNumberToObject(root, "custom_day_day", cfg.custom_day_day);
    cJSON_AddStringToObject(root, "custom_day_name", cfg.custom_day_name.c_str());

    cJSON* custom_slots = cJSON_AddArrayToObject(root, "custom_slots");
    for (int s = 1; s <= SceneSlotStore::kSlotCount; ++s) {
        const auto meta = slots_.GetMeta(s);
        cJSON* item = cJSON_CreateObject();
        cJSON_AddNumberToObject(item, "slot", s);
        cJSON_AddStringToObject(item, "id", SceneSlotStore::SlotIdString(s).c_str());
        cJSON_AddBoolToObject(item, "used", meta.used);
        cJSON_AddStringToObject(item, "name",
                                meta.used ? meta.name.c_str() : ("空槽位 " + std::to_string(s)).c_str());
        cJSON_AddStringToObject(item, "mode", SceneRecipe::MotifModeName(meta.motif_mode));
        char hex[8];
        std::snprintf(hex, sizeof(hex), "#%06lX",
                      static_cast<unsigned long>(meta.primary_color & 0xFFFFFFu));
        cJSON_AddStringToObject(item, "primary", hex);
        cJSON_AddItemToArray(custom_slots, item);
    }

    cJSON* themes = cJSON_AddArrayToObject(root, "themes");
    for (size_t i = 0; i < FestivalRegistry::Count(); ++i) {
        const auto& t = FestivalRegistry::At(i);
        cJSON* item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "id", t.id);
        cJSON_AddStringToObject(
            item, "name",
            (t.visual_template == VisualTemplate::kCustomDay && !cfg.custom_day_name.empty())
                ? cfg.custom_day_name.c_str()
                : t.name_zh);
        cJSON_AddStringToObject(
            item, "cat",
            t.category == ThemeCategory::kSolarTerm ? "term" : "major");
        cJSON_AddItemToArray(themes, item);
    }
    return root;
}

}  // namespace holofest
