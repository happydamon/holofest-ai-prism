#include "holofest_stage.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>

#include "display.h"
#include "holofest_art_font.h"
#include "lvgl_font.h"

namespace holofest {

namespace {
constexpr const char* kTag = "HoloFestStage";
constexpr uint32_t kIdlePeriodMs = 20;   // Smooth unlocked pacing in Idle
constexpr uint32_t kVoicePeriodMs = 67;  // Throttle to ~15 fps in Listening/Speaking

// Helper: additive RGB565 pixel plot into the 240x36 top artistic vector clock buffer
inline void ClockAddPx(uint16_t* fb, int w, int h, int x, int y, int r, int g, int b) {
    if (static_cast<unsigned>(x) >= static_cast<unsigned>(w) ||
        static_cast<unsigned>(y) >= static_cast<unsigned>(h)) {
        return;
    }
    const int dr = r >> 3, dg = g >> 2, db = b >> 3;
    if ((dr | dg | db) == 0) return;
    uint16_t& dst = fb[y * w + x];
    const uint16_t cur = dst;
    const int nr = std::min(31, static_cast<int>(cur >> 11) + dr);
    const int ng = std::min(63, static_cast<int>((cur >> 5) & 0x3Fu) + dg);
    const int nb = std::min(31, static_cast<int>(cur & 0x1Fu) + db);
    dst = static_cast<uint16_t>((nr << 11) | (ng << 5) | nb);
}

// Helper: ultra-thin neon vector line (theme halo + crisp pearl-white core!)
void ClockDrawNeonSeg(uint16_t* fb, int w, int h, float x0, float y0, float x1, float y1, int ar,
                      int ag, int ab) {
    const float dx = x1 - x0, dy = y1 - y0;
    const int steps = std::max(1, static_cast<int>(std::max(std::fabs(dx), std::fabs(dy)) * 1.5f));
    const float sx = dx / static_cast<float>(steps);
    const float sy = dy / static_cast<float>(steps);
    const int hr = (ar * 72) >> 8, hg = (ag * 72) >> 8, hb = (ab * 72) >> 8;
    const int cr = std::min(255, 195 + (ar >> 2));
    const int cg = std::min(255, 200 + (ag >> 2));
    const int cb = std::min(255, 212 + (ab >> 2));
    float x = x0, y = y0;
    for (int i = 0; i <= steps; ++i) {
        const int ix = static_cast<int>(x + 0.5f);
        const int iy = static_cast<int>(y + 0.5f);
        ClockAddPx(fb, w, h, ix, iy, cr, cg, cb);
        ClockAddPx(fb, w, h, ix - 1, iy, hr, hg, hb);
        ClockAddPx(fb, w, h, ix + 1, iy, hr, hg, hb);
        ClockAddPx(fb, w, h, ix, iy - 1, hr, hg, hb);
        ClockAddPx(fb, w, h, ix, iy + 1, hr, hg, hb);
        x += sx;
        y += sy;
    }
}

// Architectural ultra-thin beveled geometric digits (14x22 px, Leica/Braun gallery aesthetic)
void ClockDrawDigit(uint16_t* fb, int w, int h, int ox, int oy, int digit, int ar, int ag, int ab) {
    // Beveled 7-segment coordinates inside a 14x22 box (chamfered corners -> sleek art-deco look!)
    // Bitmask: 0:top, 1:top-right, 2:bot-right, 3:bot, 4:bot-left, 5:top-left, 6:mid
    static constexpr uint8_t kSegMask[10] = {
        0x3F,  // 0
        0x06,  // 1
        0x5B,  // 2
        0x4F,  // 3
        0x66,  // 4
        0x6D,  // 5
        0x7D,  // 6
        0x07,  // 7
        0x7F,  // 8
        0x6F,  // 9
    };
    if (digit < 0 || digit > 9) return;
    const float xL = static_cast<float>(ox);
    const float xR = static_cast<float>(ox + 13);
    const float yT = static_cast<float>(oy);
    const float yM = static_cast<float>(oy + 11);
    const float yB = static_cast<float>(oy + 22);

    // Special sleek architectural glyphs for '1' and '7'
    if (digit == 1) {
        ClockDrawNeonSeg(fb, w, h, xL + 4.0f, yT + 3.0f, xL + 8.0f, yT, ar, ag, ab);
        ClockDrawNeonSeg(fb, w, h, xL + 8.0f, yT, xL + 8.0f, yB, ar, ag, ab);
        ClockDrawNeonSeg(fb, w, h, xL + 4.0f, yB, xL + 12.0f, yB, ar, ag, ab);
        return;
    }
    if (digit == 7) {
        ClockDrawNeonSeg(fb, w, h, xL + 1.0f, yT, xR, yT, ar, ag, ab);
        ClockDrawNeonSeg(fb, w, h, xR, yT, xL + 5.0f, yB, ar, ag, ab);
        return;
    }

    const uint8_t m = kSegMask[digit];
    if (m & 0x01) ClockDrawNeonSeg(fb, w, h, xL + 2.0f, yT, xR - 2.0f, yT, ar, ag, ab);
    if (m & 0x02) ClockDrawNeonSeg(fb, w, h, xR, yT + 2.0f, xR, yM - 2.0f, ar, ag, ab);
    if (m & 0x04) ClockDrawNeonSeg(fb, w, h, xR, yM + 2.0f, xR, yB - 2.0f, ar, ag, ab);
    if (m & 0x08) ClockDrawNeonSeg(fb, w, h, xL + 2.0f, yB, xR - 2.0f, yB, ar, ag, ab);
    if (m & 0x10) ClockDrawNeonSeg(fb, w, h, xL, yM + 2.0f, xL, yB - 2.0f, ar, ag, ab);
    if (m & 0x20) ClockDrawNeonSeg(fb, w, h, xL, yT + 2.0f, xL, yM - 2.0f, ar, ag, ab);
    if (m & 0x40) ClockDrawNeonSeg(fb, w, h, xL + 2.0f, yM, xR - 2.0f, yM, ar, ag, ab);
}

// Helper: format UTF-8 Chinese calligraphy vertically (one CJK glyph per line; compact ASCII runs
// like "-5°" or "18°" stay intact on a single line so temperatures remain crisp & legible!).
void AppendVerticalLines(std::string& out, const char* s, int& line_count, int max_lines) {
    if (s == nullptr) return;
    const unsigned char* p = reinterpret_cast<const unsigned char*>(s);
    while (*p != '\0' && line_count < max_lines) {
        if (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
            ++p;
            continue;
        }
        // Keep compact ASCII / degree-sign runs (e.g., "18°", "-5°", "DIY") on one horizontal line
        if (*p < 0x80) {
            std::string run;
            while (*p != '\0' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
                if (*p < 0x80) {
                    run.push_back(static_cast<char>(*p++));
                } else if (p[0] == 0xC2 && p[1] == 0xB0) {  // UTF-8 '°'
                    run.push_back(static_cast<char>(p[0]));
                    run.push_back(static_cast<char>(p[1]));
                    p += 2;
                } else {
                    break;
                }
            }
            if (!run.empty()) {
                if (!out.empty()) out.push_back('\n');
                out += run;
                ++line_count;
            }
            continue;
        }
        // Multi-byte UTF-8 character -> its own vertical line
        int char_len = 1;
        if ((*p & 0xE0) == 0xC0) char_len = 2;
        else if ((*p & 0xF0) == 0xE0) char_len = 3;
        else if ((*p & 0xF8) == 0xF0) char_len = 4;
        if (!out.empty()) out.push_back('\n');
        for (int i = 0; i < char_len && *p != '\0'; ++i) {
            out.push_back(static_cast<char>(*p++));
        }
        ++line_count;
    }
}
}  // namespace

HoloFestStage::~HoloFestStage() {
    if (anim_timer_ != nullptr) {
        lv_timer_delete(anim_timer_);
        anim_timer_ = nullptr;
    }
    if (clock_fb_ != nullptr) {
        heap_caps_free(clock_fb_);
        clock_fb_ = nullptr;
    }
    if (renderer_) {
        renderer_->Shutdown();
    }
}

void HoloFestStage::Initialize(Display* display, HoloFestDisplay* optical_display, lv_obj_t* parent,
                               const lv_font_t* initial_font) {
    display_ = display;
    optical_display_ = optical_display;
    font_ = &lv_font_montserrat_14;
    if (display_ != nullptr) {
        if (Theme* theme = display_->GetTheme()) {
            if (auto tf = theme->GetTextFont(); tf && tf->font() != nullptr) {
                font_holder_ = tf;
                font_ = tf->font();
            }
        }
    }
    if (!font_holder_ && initial_font != nullptr) {
        font_ = initial_font;
    }
    holofest_font_kaiti_26.fallback = font_;
    holofest_font_seal_18.fallback = font_;

    active_recipe_ = std::make_unique<SceneRecipe>();
    pending_recipe_ = std::make_unique<SceneRecipe>();
    SceneRecipe::FillFromThemeSpec(FestivalRegistry::At(0), "", *active_recipe_);

    renderer_ = std::make_unique<HoloRenderer>();
    if (!renderer_->Initialize()) {
        ESP_LOGE(kTag, "HoloRenderer initialization failed!");
        return;
    }

    root_ = lv_obj_create(parent);
    lv_obj_remove_style_all(root_);
    lv_obj_set_size(root_, kScreenSize, kScreenSize);
    lv_obj_set_pos(root_, 0, 0);
    lv_obj_set_style_bg_color(root_, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    lv_obj_clear_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(root_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(root_, OnStageTouchEvent, LV_EVENT_PRESSED, this);
    lv_obj_add_event_cb(root_, OnStageTouchEvent, LV_EVENT_RELEASED, this);
    lv_obj_add_event_cb(root_, OnStageTouchEvent, LV_EVENT_LONG_PRESSED, this);

    // Full-prism tall 1:1 360x440 RGB565 hologram stretching near top & bottom edges (y = 20..460),
    // flanked cleanly on left (clock) and right (Chinese vertical calligraphy) with ZERO overlap!
    std::memset(&img_dsc_, 0, sizeof(img_dsc_));
    img_dsc_.header.magic = LV_IMAGE_HEADER_MAGIC;
    img_dsc_.header.cf = LV_COLOR_FORMAT_RGB565;
    img_dsc_.header.flags = 0;
    img_dsc_.header.w = HoloRenderer::kWidth;
    img_dsc_.header.h = HoloRenderer::kHeight;
    img_dsc_.header.stride = HoloRenderer::kWidth * sizeof(uint16_t);
    img_dsc_.data_size = static_cast<uint32_t>(HoloRenderer::kPixelCount * sizeof(uint16_t));
    img_dsc_.data = reinterpret_cast<const uint8_t*>(renderer_->FrameBuffer());

    stage_img_ = lv_image_create(root_);
    lv_obj_remove_style_all(stage_img_);
    lv_obj_set_size(stage_img_, HoloRenderer::kWidth, HoloRenderer::kHeight);
    lv_obj_align(stage_img_, LV_ALIGN_CENTER, 0, 0);
    lv_image_set_src(stage_img_, &img_dsc_);
    lv_obj_clear_flag(stage_img_, LV_OBJ_FLAG_CLICKABLE);

    // Left flank ultra-thin vertical neon architectural clock (48x124 PSRAM, 11.9KB)
    const size_t clk_bytes = static_cast<size_t>(kClockW * kClockH) * sizeof(uint16_t);
    clock_fb_ = static_cast<uint16_t*>(
        heap_caps_malloc(clk_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (clock_fb_ != nullptr) {
        std::memset(clock_fb_, 0, clk_bytes);
        std::memset(&clock_dsc_, 0, sizeof(clock_dsc_));
        clock_dsc_.header.magic = LV_IMAGE_HEADER_MAGIC;
        clock_dsc_.header.cf = LV_COLOR_FORMAT_RGB565;
        clock_dsc_.header.w = kClockW;
        clock_dsc_.header.h = kClockH;
        clock_dsc_.header.stride = kClockW * sizeof(uint16_t);
        clock_dsc_.data_size = static_cast<uint32_t>(clk_bytes);
        clock_dsc_.data = reinterpret_cast<const uint8_t*>(clock_fb_);

        clock_img_ = lv_image_create(root_);
        lv_obj_remove_style_all(clock_img_);
        lv_obj_set_size(clock_img_, kClockW, kClockH);
        lv_obj_align(clock_img_, LV_ALIGN_LEFT_MID, 2, 0);
        lv_image_set_src(clock_img_, &clock_dsc_);
        lv_obj_clear_flag(clock_img_, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(clock_img_, LV_OBJ_FLAG_HIDDEN);
    }

    // Right flank traditional Chinese cinnabar seal + vertical KaiTi calligraphy scroll colophon
    footer_box_ = lv_obj_create(root_);
    lv_obj_remove_style_all(footer_box_);
    lv_obj_set_size(footer_box_, 44, LV_SIZE_CONTENT);
    lv_obj_align(footer_box_, LV_ALIGN_RIGHT_MID, -2, 0);
    lv_obj_set_flex_flow(footer_box_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(footer_box_, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(footer_box_, 8, 0);
    lv_obj_clear_flag(footer_box_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(footer_box_, LV_OBJ_FLAG_SCROLLABLE);

    // Traditional cinnabar square seal badge (28x28 px with 18px KaiTi seal glyph)
    seal_box_ = lv_obj_create(footer_box_);
    lv_obj_remove_style_all(seal_box_);
    lv_obj_set_size(seal_box_, 28, 28);
    lv_obj_set_style_radius(seal_box_, 5, 0);
    lv_obj_set_style_bg_color(seal_box_, lv_color_hex(0x9F1239), 0);
    lv_obj_set_style_bg_opa(seal_box_, 78, 0);
    lv_obj_set_style_border_width(seal_box_, 1, 0);
    lv_obj_set_style_border_color(seal_box_, lv_color_hex(0xFB7185), 0);
    lv_obj_set_style_border_opa(seal_box_, 210, 0);
    lv_obj_clear_flag(seal_box_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(seal_box_, LV_OBJ_FLAG_SCROLLABLE);

    seal_label_ = lv_label_create(seal_box_);
    lv_obj_set_style_text_font(seal_label_, &holofest_font_seal_18, 0);
    lv_obj_set_style_text_color(seal_label_, lv_color_hex(0xFFE4E6), 0);
    lv_obj_set_style_text_opa(seal_label_, 245, 0);
    lv_obj_center(seal_label_);
    lv_label_set_text(seal_label_, "节");

    // Dual-layer vertical KaiTi calligraphy column: back theme-tinted neon halo + champagne ink
    title_wrap_ = lv_obj_create(footer_box_);
    lv_obj_remove_style_all(title_wrap_);
    lv_obj_set_size(title_wrap_, 42, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_bottom(title_wrap_, 4, 0);
    lv_obj_clear_flag(title_wrap_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(title_wrap_, LV_OBJ_FLAG_SCROLLABLE);

    footer_glow_label_ = lv_label_create(title_wrap_);
    lv_obj_set_width(footer_glow_label_, 40);
    lv_obj_set_style_text_font(footer_glow_label_, &holofest_font_kaiti_26, 0);
    lv_obj_set_style_text_color(footer_glow_label_, lv_color_hex(0x22D3EE), 0);
    lv_obj_set_style_text_opa(footer_glow_label_, 150, 0);
    lv_obj_set_style_text_align(footer_glow_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(footer_glow_label_, 0, 0);
    lv_obj_align(footer_glow_label_, LV_ALIGN_TOP_MID, 1, 2);
    lv_label_set_text(footer_glow_label_, "圣\n诞\n节\n·\n星\n辉\n圣\n树");

    footer_label_ = lv_label_create(title_wrap_);
    lv_obj_set_width(footer_label_, 40);
    lv_obj_set_style_text_font(footer_label_, &holofest_font_kaiti_26, 0);
    lv_obj_set_style_text_color(footer_label_, lv_color_hex(0xFFF8EB), 0);
    lv_obj_set_style_text_opa(footer_label_, 242, 0);
    lv_obj_set_style_text_align(footer_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(footer_label_, 0, 0);
    lv_obj_align(footer_label_, LV_ALIGN_TOP_MID, 0, 0);
    lv_label_set_text(footer_label_, "圣\n诞\n节\n·\n星\n辉\n圣\n树");

    // Transient top pill OSD toast (hardware button volume / prism mirror / HUD feedback)
    osd_box_ = lv_obj_create(root_);
    lv_obj_remove_style_all(osd_box_);
    lv_obj_set_size(osd_box_, LV_SIZE_CONTENT, 30);
    lv_obj_set_style_pad_left(osd_box_, 14, 0);
    lv_obj_set_style_pad_right(osd_box_, 14, 0);
    lv_obj_set_style_radius(osd_box_, 15, 0);
    lv_obj_set_style_bg_color(osd_box_, lv_color_hex(0x07101F), 0);
    lv_obj_set_style_bg_opa(osd_box_, 220, 0);
    lv_obj_set_style_border_width(osd_box_, 1, 0);
    lv_obj_set_style_border_color(osd_box_, lv_color_hex(0x22D3EE), 0);
    lv_obj_set_style_border_opa(osd_box_, 220, 0);
    lv_obj_align(osd_box_, LV_ALIGN_TOP_MID, 0, 12);
    lv_obj_clear_flag(osd_box_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(osd_box_, LV_OBJ_FLAG_SCROLLABLE);

    osd_label_ = lv_label_create(osd_box_);
    lv_obj_set_style_text_font(osd_label_, &holofest_font_seal_18, 0);
    lv_obj_set_style_text_color(osd_label_, lv_color_hex(0xE6F8FF), 0);
    lv_obj_center(osd_label_);
    lv_label_set_text(osd_label_, "");
    lv_obj_add_flag(osd_box_, LV_OBJ_FLAG_HIDDEN);

    // Bottom edge minimalist neon voice indicator ONLY (zero text subtitles during voice!)
    voice_bar_box_ = lv_obj_create(root_);
    lv_obj_remove_style_all(voice_bar_box_);
    lv_obj_set_size(voice_bar_box_, 120, 18);
    lv_obj_align(voice_bar_box_, LV_ALIGN_BOTTOM_MID, 0, -4);
    lv_obj_set_flex_flow(voice_bar_box_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(voice_bar_box_, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(voice_bar_box_, 8, 0);
    lv_obj_clear_flag(voice_bar_box_, LV_OBJ_FLAG_CLICKABLE);
    for (int i = 0; i < 7; ++i) {
        voice_bars_[i] = lv_obj_create(voice_bar_box_);
        lv_obj_remove_style_all(voice_bars_[i]);
        lv_obj_set_size(voice_bars_[i], 4, 5);
        lv_obj_set_style_radius(voice_bars_[i], 2, 0);
        lv_obj_set_style_bg_color(voice_bars_[i], lv_color_hex(0x22D3EE), 0);
        lv_obj_set_style_bg_opa(voice_bars_[i], LV_OPA_COVER, 0);
    }
    lv_obj_add_flag(voice_bar_box_, LV_OBJ_FLAG_HIDDEN);

    anim_timer_ = lv_timer_create(OnAnimTimer, kIdlePeriodMs, this);
    lv_timer_pause(anim_timer_);
    lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
    visible_ = false;

    CommitRecipeLocked(*active_recipe_);
    ESP_LOGI(kTag, "Initialized 1:1 %dx%d tall 3D stage (left/right vertical Chinese scroll HUD)",
             HoloRenderer::kWidth, HoloRenderer::kHeight);
}

void HoloFestStage::RefreshFonts() {
    if (display_ == nullptr || root_ == nullptr) return;
    std::shared_ptr<LvglFont> next_holder;
    if (Theme* theme = display_->GetTheme()) {
        next_holder = theme->GetTextFont();
    }
    const lv_font_t* resolved =
        (next_holder && next_holder->font() != nullptr) ? next_holder->font() : nullptr;
    if (resolved == nullptr || resolved == font_) return;

    DisplayLockGuard lock(display_);
    if (!lock) return;
    font_ = resolved;
    holofest_font_kaiti_26.fallback = font_;
    holofest_font_seal_18.fallback = font_;
    // Release old fallback font ONLY after updating fallback pointers under lock.
    font_holder_ = std::move(next_holder);
}

void HoloFestStage::SetVisible(bool visible) {
    if (display_ == nullptr || root_ == nullptr) return;
    DisplayLockGuard lock(display_);
    if (!lock) return;

    visible_ = visible;
    if (visible_) {
        lv_obj_clear_flag(root_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(root_);
        last_frame_ms_ = esp_timer_get_time() / 1000;
        WakeHudLocked(last_frame_ms_, 3000);
        if (anim_timer_ != nullptr) {
            lv_timer_set_period(anim_timer_, voice_active_ ? kVoicePeriodMs : kIdlePeriodMs);
            lv_timer_resume(anim_timer_);
        }
        UpdateArtisticClock(last_frame_ms_, true);
        UpdateFooterPlaque();
        UpdateHudFade(0.033f, last_frame_ms_, true);
        RenderFrame();
    } else {
        if (anim_timer_ != nullptr) {
            lv_timer_pause(anim_timer_);
        }
        lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
    }
}

uint32_t HoloFestStage::WeatherAccentColor(WeatherCondition cond) const {
    switch (cond) {
        case WeatherCondition::kSunnyDay:     return 0xF59E0B;
        case WeatherCondition::kClearNight:   return 0x93C5FD;
        case WeatherCondition::kCloudy:       return 0x38BDF8;
        case WeatherCondition::kRain:         return 0x38BDF8;
        case WeatherCondition::kThunderstorm: return 0xC084FC;
        case WeatherCondition::kSnow:         return 0x7DD3FC;
        case WeatherCondition::kFogWind:      return 0x2DD4BF;
    }
    return 0x38BDF8;
}

void HoloFestStage::CommitRecipeLocked(const SceneRecipe& recipe) {
    content_mode_ = StageContent::kFestival;
    showing_weather_ = false;
    *active_recipe_ = recipe;
    if (renderer_) {
        renderer_->Configure(*active_recipe_);
    }
    UpdateFooterPlaque();
    UpdateArtisticClock(esp_timer_get_time() / 1000, true);
    UpdateHudFade(0.033f, esp_timer_get_time() / 1000, true);
}

void HoloFestStage::CommitWeatherLocked(const WeatherData& data, bool is_preview,
                                        WeatherCondition preview_cond, bool reset_intro) {
    content_mode_ = StageContent::kWeather;
    showing_weather_ = true;
    active_weather_ = data;
    weather_is_preview_ = is_preview;
    weather_preview_cond_ = preview_cond;
    const WeatherCondition eff_cond = is_preview ? preview_cond : data.condition;
    if (renderer_) {
        renderer_->ConfigureWeather(eff_cond, reset_intro);
    }
    UpdateFooterPlaque();
    UpdateArtisticClock(esp_timer_get_time() / 1000, true);
    UpdateHudFade(0.033f, esp_timer_get_time() / 1000, true);
}

void HoloFestStage::CommitClockLocked(bool reset_intro) {
    content_mode_ = StageContent::kClock;
    showing_weather_ = false;
    if (renderer_) {
        renderer_->ConfigureClock(reset_intro);
    }
    UpdateFooterPlaque();
    UpdateHudFade(0.033f, esp_timer_get_time() / 1000, true);
}

void HoloFestStage::CommitPetLocked(HoloRenderer::PetEmotion emotion, bool speaking,
                                    bool reset_intro) {
    content_mode_ = StageContent::kPet;
    showing_weather_ = false;
    active_pet_emo_ = emotion;
    active_pet_speaking_ = speaking;
    if (renderer_) {
        if (reset_intro || renderer_->ActiveSceneMode() != HoloRenderer::SceneMode::kPet) {
            renderer_->ConfigurePet(emotion, reset_intro);
        }
        renderer_->SetPetEmotion(emotion, speaking);
    }
    UpdateFooterPlaque();
    UpdateArtisticClock(esp_timer_get_time() / 1000, true);
    UpdateHudFade(0.033f, esp_timer_get_time() / 1000, true);
}

void HoloFestStage::ApplyRecipe(const SceneRecipe& recipe, bool immediate) {
    if (display_ == nullptr || root_ == nullptr || !active_recipe_ || !pending_recipe_) return;
    DisplayLockGuard lock(display_);
    if (!lock) return;

    has_pending_weather_ = false;
    has_pending_switch_ = false;
    WakeHudLocked(esp_timer_get_time() / 1000, 3000);
    if (immediate || !visible_) {
        has_pending_recipe_ = false;
        fade_phase_ = FadePhase::kSteady;
        fade_gain_ = 1.0f;
        CommitRecipeLocked(recipe);
        if (visible_) RenderFrame();
        return;
    }

    *pending_recipe_ = recipe;
    has_pending_recipe_ = true;
    fade_phase_ = FadePhase::kFadeOut;
}

void HoloFestStage::ApplyWeather(const WeatherData& data, bool is_preview,
                                 WeatherCondition preview_cond, bool immediate) {
    if (display_ == nullptr || root_ == nullptr) return;
    DisplayLockGuard lock(display_);
    if (!lock) return;

    const WeatherCondition eff_new = is_preview ? preview_cond : data.condition;
    const WeatherCondition eff_old = weather_is_preview_ ? weather_preview_cond_ : active_weather_.condition;
    const bool same_scene = (content_mode_ == StageContent::kWeather) && (eff_new == eff_old);

    has_pending_recipe_ = false;
    has_pending_switch_ = false;
    WakeHudLocked(esp_timer_get_time() / 1000, 3000);
    if (immediate || !visible_ || same_scene) {
        has_pending_weather_ = false;
        if (!same_scene) {
            fade_phase_ = FadePhase::kSteady;
            fade_gain_ = 1.0f;
        }
        CommitWeatherLocked(data, is_preview, preview_cond, !same_scene);
        if (visible_ && !same_scene) RenderFrame();
        return;
    }

    pending_weather_ = data;
    pending_weather_preview_ = is_preview;
    pending_weather_cond_ = preview_cond;
    pending_weather_reset_intro_ = true;
    has_pending_weather_ = true;
    fade_phase_ = FadePhase::kFadeOut;
}

void HoloFestStage::ApplyClock(bool immediate) {
    if (display_ == nullptr || root_ == nullptr) return;
    DisplayLockGuard lock(display_);
    if (!lock) return;

    has_pending_recipe_ = false;
    has_pending_weather_ = false;
    WakeHudLocked(esp_timer_get_time() / 1000, 3000);
    if (immediate || !visible_ || content_mode_ == StageContent::kClock) {
        has_pending_switch_ = false;
        fade_phase_ = FadePhase::kSteady;
        fade_gain_ = 1.0f;
        CommitClockLocked(content_mode_ != StageContent::kClock);
        if (visible_) RenderFrame();
        return;
    }
    pending_content_mode_ = StageContent::kClock;
    has_pending_switch_ = true;
    fade_phase_ = FadePhase::kFadeOut;
}

void HoloFestStage::ApplyPet(HoloRenderer::PetEmotion emotion, bool speaking, bool immediate) {
    if (display_ == nullptr || root_ == nullptr) return;
    DisplayLockGuard lock(display_);
    if (!lock) return;

    has_pending_recipe_ = false;
    has_pending_weather_ = false;
    WakeHudLocked(esp_timer_get_time() / 1000, 3000);
    if (immediate || !visible_ || content_mode_ == StageContent::kPet) {
        has_pending_switch_ = false;
        fade_phase_ = FadePhase::kSteady;
        fade_gain_ = 1.0f;
        CommitPetLocked(emotion, speaking, content_mode_ != StageContent::kPet);
        if (visible_) RenderFrame();
        return;
    }
    pending_content_mode_ = StageContent::kPet;
    pending_pet_emo_ = emotion;
    pending_pet_speaking_ = speaking;
    has_pending_switch_ = true;
    fade_phase_ = FadePhase::kFadeOut;
}

void HoloFestStage::UpdatePetEmotion(HoloRenderer::PetEmotion emotion, bool speaking) {
    if (display_ == nullptr || root_ == nullptr) return;
    DisplayLockGuard lock(display_);
    if (!lock) return;
    active_pet_emo_ = emotion;
    active_pet_speaking_ = speaking;
    if (content_mode_ == StageContent::kPet && renderer_) {
        renderer_->SetPetEmotion(emotion, speaking);
        UpdateFooterPlaque();
    }
}

void HoloFestStage::TriggerEffect(EffectType effect) {
    if (display_ == nullptr || root_ == nullptr || !renderer_ || effect == EffectType::kNone) {
        return;
    }
    DisplayLockGuard lock(display_);
    if (!lock) return;
    const int64_t now_ms = esp_timer_get_time() / 1000;
    WakeHudLocked(now_ms, 3000);
    renderer_->TriggerEffect(effect, now_ms);
}

void HoloFestStage::TriggerEffectAt(EffectType effect, float fx, float fy) {
    if (display_ == nullptr || root_ == nullptr || !renderer_ || effect == EffectType::kNone) {
        return;
    }
    DisplayLockGuard lock(display_);
    if (!lock) return;
    const int64_t now_ms = esp_timer_get_time() / 1000;
    WakeHudLocked(now_ms, 3000);
    renderer_->TriggerEffectAt(effect, now_ms, fx, fy, true);
}

void HoloFestStage::SetHudMode(const std::string& mode) {
    HudMode parsed = HudMode::kAlways;
    if (mode == "auto_hide") parsed = HudMode::kAutoHide;
    else if (mode == "off") parsed = HudMode::kOff;

    if (display_ == nullptr || root_ == nullptr) {
        hud_mode_ = parsed;
        return;
    }
    DisplayLockGuard lock(display_);
    if (!lock) return;
    hud_mode_ = parsed;
    const int64_t now_ms = esp_timer_get_time() / 1000;
    if (hud_mode_ == HudMode::kAlways) {
        hud_alpha_ = 1.0f;
    } else if (hud_mode_ == HudMode::kOff) {
        hud_alpha_ = 0.0f;
        hud_wake_until_ms_ = 0;
    } else {
        WakeHudLocked(now_ms, 3000);
    }
    UpdateHudFade(0.033f, now_ms, true);
}

void HoloFestStage::WakeHud(int64_t duration_ms) {
    if (display_ == nullptr || root_ == nullptr) return;
    DisplayLockGuard lock(display_);
    if (!lock) return;
    const int64_t now_ms = esp_timer_get_time() / 1000;
    WakeHudLocked(now_ms, duration_ms);
    UpdateHudFade(0.033f, now_ms, true);
}

void HoloFestStage::ShowOsdToast(const std::string& text, int64_t duration_ms) {
    if (display_ == nullptr || root_ == nullptr || osd_box_ == nullptr || osd_label_ == nullptr) {
        return;
    }
    DisplayLockGuard lock(display_);
    if (!lock) return;
    lv_label_set_text(osd_label_, text.c_str());
    lv_obj_clear_flag(osd_box_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(osd_box_);
    osd_until_ms_ = (esp_timer_get_time() / 1000) + duration_ms;
}

void HoloFestStage::UpdateOsdToast(int64_t now_ms) {
    if (osd_box_ == nullptr || osd_until_ms_ == 0) return;
    if (now_ms >= osd_until_ms_) {
        osd_until_ms_ = 0;
        lv_obj_add_flag(osd_box_, LV_OBJ_FLAG_HIDDEN);
    }
}

void HoloFestStage::WakeHudLocked(int64_t now_ms, int64_t duration_ms) {
    if (hud_mode_ == HudMode::kOff) return;
    hud_wake_until_ms_ = std::max(hud_wake_until_ms_, now_ms + duration_ms);
}

void HoloFestStage::UpdateHudFade(float dt_sec, int64_t now_ms, bool force) {
    bool want_visible = false;
    if (hud_mode_ == HudMode::kAlways) {
        want_visible = true;
    } else if (hud_mode_ == HudMode::kAutoHide) {
        want_visible = voice_active_ || (now_ms < hud_wake_until_ms_);
    } else {
        // HudMode::kOff -> keep clock & plaque 100% hidden at all times!
        want_visible = false;
    }
    const float target = want_visible ? 1.0f : 0.0f;
    if (hud_mode_ == HudMode::kOff) {
        hud_alpha_ = 0.0f;
    } else if (hud_alpha_ < target) {
        hud_alpha_ = std::min(target, hud_alpha_ + dt_sec * 3.8f);
    } else if (hud_alpha_ > target) {
        hud_alpha_ = std::max(target, hud_alpha_ - dt_sec * 1.55f);
    }
    const uint8_t opa = static_cast<uint8_t>(std::clamp(static_cast<int>(hud_alpha_ * 255.0f + 0.5f),
                                                        0, 255));
    if (!force && opa == last_hud_opa_) return;
    last_hud_opa_ = opa;

    if (clock_img_ != nullptr) {
        // Hide the small side mini-clock when showing the dedicated full-size 3D Clock view!
        if (hud_mode_ != HudMode::kOff && content_mode_ != StageContent::kClock &&
            clock_time_valid_ && opa > 0) {
            lv_obj_clear_flag(clock_img_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_opa(clock_img_, opa, 0);
        } else {
            lv_obj_add_flag(clock_img_, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (footer_box_ != nullptr) {
        if (hud_mode_ != HudMode::kOff && opa > 0) {
            lv_obj_clear_flag(footer_box_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_opa(footer_box_, opa, 0);
        } else {
            lv_obj_add_flag(footer_box_, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void HoloFestStage::SetVoiceState(bool active, bool speaking, const char* /*status_text*/) {
    if (display_ == nullptr || root_ == nullptr) return;
    DisplayLockGuard lock(display_);
    if (!lock) return;

    voice_active_ = active;
    voice_speaking_ = speaking;

    if (anim_timer_ != nullptr) {
        lv_timer_set_period(anim_timer_, voice_active_ ? kVoicePeriodMs : kIdlePeriodMs);
    }

    // Sleek neon voice wave along the bottom edge (never collides with left/right vertical HUDs!)
    const int64_t now_ms = esp_timer_get_time() / 1000;
    WakeHudLocked(now_ms, 3000);
    if (voice_active_) {
        if (voice_bar_box_ != nullptr) {
            lv_obj_clear_flag(voice_bar_box_, LV_OBJ_FLAG_HIDDEN);
            const lv_color_t bar_col =
                speaking ? lv_color_hex(0xF472B6) : lv_color_hex(0x22D3EE);
            for (int i = 0; i < 7; ++i) {
                if (voice_bars_[i] != nullptr) {
                    lv_obj_set_style_bg_color(voice_bars_[i], bar_col, 0);
                }
            }
        }
    } else {
        if (voice_bar_box_ != nullptr) lv_obj_add_flag(voice_bar_box_, LV_OBJ_FLAG_HIDDEN);
    }
    UpdateHudFade(0.033f, now_ms, true);
}

void HoloFestStage::SetEdgeSubtitle(const std::string& /*text*/) {
    // Intentionally disabled: keep the holographic prism pure and distraction-free during voice!
}

void HoloFestStage::SetEdgeCallbacks(EdgeTapCallback on_tap, EdgeSwipeCallback on_swipe,
                                     EdgeLongPressCallback on_long_press,
                                     EdgeVerticalSwipeCallback on_vswipe) {
    on_edge_tap_ = std::move(on_tap);
    on_edge_swipe_ = std::move(on_swipe);
    on_edge_long_press_ = std::move(on_long_press);
    on_edge_vswipe_ = std::move(on_vswipe);
}

void HoloFestStage::OnAnimTimer(lv_timer_t* timer) {
    auto* self = static_cast<HoloFestStage*>(lv_timer_get_user_data(timer));
    if (self == nullptr || !self->visible_) return;
    self->RenderFrame();
}

void HoloFestStage::OnStageTouchEvent(lv_event_t* e) {
    auto* self = static_cast<HoloFestStage*>(lv_event_get_user_data(e));
    if (self == nullptr) return;
    lv_indev_t* indev = lv_indev_active();
    if (indev == nullptr) return;

    lv_point_t pt = {0, 0};
    lv_indev_get_point(indev, &pt);
    const lv_event_code_t code = lv_event_get_code(e);
    const int64_t now_ms = esp_timer_get_time() / 1000;

    if (code == LV_EVENT_PRESSED) {
        self->press_pt_ = pt;
        self->press_start_ms_ = now_ms;
        self->long_press_fired_ = false;
    } else if (code == LV_EVENT_LONG_PRESSED) {
        self->long_press_fired_ = true;
        if (self->on_edge_long_press_) self->on_edge_long_press_();
    } else if (code == LV_EVENT_RELEASED) {
        if (self->long_press_fired_) return;
        const int dx = pt.x - self->press_pt_.x;
        const int dy = pt.y - self->press_pt_.y;
        const int64_t dur = now_ms - self->press_start_ms_;
        if (std::abs(dx) >= 48 && std::abs(dx) > std::abs(dy) * 2) {
            if (self->on_edge_swipe_) self->on_edge_swipe_(dx > 0 ? -1 : 1);
        } else if (std::abs(dy) >= 48 && std::abs(dy) > std::abs(dx) * 2) {
            if (self->on_edge_vswipe_) self->on_edge_vswipe_(dy > 0 ? 1 : -1);
        } else if (dur < 650 && std::abs(dx) < 30 && std::abs(dy) < 30) {
            if (self->on_edge_tap_) {
                // Convert 480x480 screen touch coords into centered 360x440 hologram coords!
                constexpr int kOffX = (kScreenSize - HoloRenderer::kWidth) / 2;
                constexpr int kOffY = (kScreenSize - HoloRenderer::kHeight) / 2;
                const int rx =
                    std::clamp(static_cast<int>(pt.x) - kOffX, 40, HoloRenderer::kWidth - 40);
                const int ry =
                    std::clamp(static_cast<int>(pt.y) - kOffY, 40, HoloRenderer::kHeight - 40);
                self->on_edge_tap_(rx, ry);
            }
        }
    }
}

void HoloFestStage::RenderClockVector(int hour, int minute, bool colon_bright,
                                      uint32_t accent_hex) {
    if (clock_fb_ == nullptr) return;
    std::memset(clock_fb_, 0, static_cast<size_t>(kClockW * kClockH) * sizeof(uint16_t));

    const int ar = static_cast<int>((accent_hex >> 16) & 0xFFu);
    const int ag = static_cast<int>((accent_hex >> 8) & 0xFFu);
    const int ab = static_cast<int>(accent_hex & 0xFFu);

    // Vertical fading light needles above & below the stacked HH / MM digits (Chinese scroll balance!)
    constexpr int kMidX = kClockW / 2;
    for (int i = 0; i < 20; ++i) {
        const float u = static_cast<float>(i) / 19.0f;
        const float fade = u * u * 0.60f;
        const int r = static_cast<int>(ar * fade), g = static_cast<int>(ag * fade),
                  b = static_cast<int>(ab * fade);
        ClockAddPx(clock_fb_, kClockW, kClockH, kMidX, 4 + i, r, g, b);
        ClockAddPx(clock_fb_, kClockW, kClockH, kMidX, kClockH - 5 - i, r, g, b);
    }
    const int dr = (ar * 155) >> 8, dg = (ag * 155) >> 8, db = (ab * 155) >> 8;
    for (const int dy : {27, kClockH - 28}) {
        ClockAddPx(clock_fb_, kClockW, kClockH, kMidX, dy, 220, 232, 245);
        ClockAddPx(clock_fb_, kClockW, kClockH, kMidX - 1, dy, dr, dg, db);
        ClockAddPx(clock_fb_, kClockW, kClockH, kMidX + 1, dy, dr, dg, db);
        ClockAddPx(clock_fb_, kClockW, kClockH, kMidX, dy - 1, dr, dg, db);
        ClockAddPx(clock_fb_, kClockW, kClockH, kMidX, dy + 1, dr, dg, db);
    }

    // Stacked architectural geometric digits: HH on top, MM below (fits cleanly in 44px margin)
    ClockDrawDigit(clock_fb_, kClockW, kClockH, 5, 33, (hour / 10) % 10, ar, ag, ab);
    ClockDrawDigit(clock_fb_, kClockW, kClockH, 25, 33, hour % 10, ar, ag, ab);
    ClockDrawDigit(clock_fb_, kClockW, kClockH, 5, 69, (minute / 10) % 10, ar, ag, ab);
    ClockDrawDigit(clock_fb_, kClockW, kClockH, 25, 69, minute % 10, ar, ag, ab);

    // Breathing horizontal twin diamond divider between HH and MM
    const float cp = colon_bright ? 1.0f : 0.36f;
    const int cr = static_cast<int>(220 * cp), cg = static_cast<int>(232 * cp),
              cb = static_cast<int>(245 * cp);
    const int hr = static_cast<int>(ar * 0.55f * cp), hg = static_cast<int>(ag * 0.55f * cp),
              hb = static_cast<int>(ab * 0.55f * cp);
    for (const int cx : {17, 27}) {
        ClockAddPx(clock_fb_, kClockW, kClockH, cx, 62, cr, cg, cb);
        ClockAddPx(clock_fb_, kClockW, kClockH, cx - 1, 62, hr, hg, hb);
        ClockAddPx(clock_fb_, kClockW, kClockH, cx + 1, 62, hr, hg, hb);
        ClockAddPx(clock_fb_, kClockW, kClockH, cx, 61, hr, hg, hb);
        ClockAddPx(clock_fb_, kClockW, kClockH, cx, 63, hr, hg, hb);
    }
}

void HoloFestStage::UpdateArtisticClock(int64_t now_ms, bool force) {
    if (clock_img_ == nullptr || clock_fb_ == nullptr || !active_recipe_) return;
    if (!force && now_ms - last_clock_ms_ < 1000) return;
    last_clock_ms_ = now_ms;

    time_t now = std::time(nullptr);
    struct tm tm_now = {};
    localtime_r(&now, &tm_now);
    if (tm_now.tm_year + 1900 < 2024) {
        clock_time_valid_ = false;
        lv_obj_add_flag(clock_img_, LV_OBJ_FLAG_HIDDEN);
        last_clock_key_ = -1;
        return;
    }
    clock_time_valid_ = true;

    const int colon_phase = tm_now.tm_sec & 1;
    const int key = (tm_now.tm_hour * 60 + tm_now.tm_min) * 2 + colon_phase;
    if (!force && key == last_clock_key_) return;
    last_clock_key_ = key;

    const uint32_t accent = showing_weather_
                                ? WeatherAccentColor(weather_is_preview_ ? weather_preview_cond_
                                                                         : active_weather_.condition)
                                : active_recipe_->primary_color;
    RenderClockVector(tm_now.tm_hour, tm_now.tm_min, colon_phase == 0, accent);
    if (hud_mode_ != HudMode::kOff && content_mode_ != StageContent::kClock && last_hud_opa_ > 0) {
        lv_obj_clear_flag(clock_img_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_invalidate(clock_img_);
    } else {
        lv_obj_add_flag(clock_img_, LV_OBJ_FLAG_HIDDEN);
    }
}

void HoloFestStage::UpdateFooterPlaque() {
    if (footer_label_ == nullptr || !active_recipe_) return;

    std::string vert;
    int lines = 0;

    if (content_mode_ == StageContent::kClock) {
        static constexpr const char* kWeekZh[7] = {
            "星期日", "星期一", "星期二", "星期三", "星期四", "星期五", "星期六",
        };
        time_t now = std::time(nullptr);
        struct tm tm_now = {};
        localtime_r(&now, &tm_now);
        const char* wk = (tm_now.tm_wday >= 0 && tm_now.tm_wday < 7) ? kWeekZh[tm_now.tm_wday] : "星辰";
        if (seal_label_ != nullptr) {
            lv_label_set_text(seal_label_, "时");
        }
        AppendVerticalLines(vert, wk, lines, 4);
        AppendVerticalLines(vert, "·", lines, 9);
        AppendVerticalLines(vert, "浮光星仪", lines, 9);
        if (footer_glow_label_ != nullptr) {
            lv_obj_set_style_text_color(footer_glow_label_, lv_color_hex(0x22D3EE), 0);
            lv_label_set_text(footer_glow_label_, vert.c_str());
        }
        lv_label_set_text(footer_label_, vert.c_str());
        return;
    }

    if (content_mode_ == StageContent::kPet) {
        if (seal_label_ != nullptr) {
            lv_label_set_text(seal_label_, "智");
        }
        AppendVerticalLines(vert, "小智", lines, 3);
        AppendVerticalLines(vert, "·", lines, 9);
        AppendVerticalLines(vert, HoloRenderer::PetEmotionNameZh(active_pet_emo_), lines, 9);
        if (footer_glow_label_ != nullptr) {
            lv_obj_set_style_text_color(footer_glow_label_, lv_color_hex(0x38BDF8), 0);
            lv_label_set_text(footer_glow_label_, vert.c_str());
        }
        lv_label_set_text(footer_label_, vert.c_str());
        return;
    }

    if (showing_weather_) {
        const WeatherCondition eff =
            weather_is_preview_ ? weather_preview_cond_ : active_weather_.condition;
        if (seal_label_ != nullptr) {
            lv_label_set_text(seal_label_, WeatherService::ConditionSealChar(eff));
        }
        if (weather_is_preview_) {
            AppendVerticalLines(vert, "预览", lines, 9);
            AppendVerticalLines(vert, "·", lines, 9);
            AppendVerticalLines(vert, WeatherService::ConditionNameZh(eff), lines, 9);
        } else if (active_weather_.valid) {
            const int temp_i = static_cast<int>(std::lround(active_weather_.temperature_c));
            char temp_buf[16];
            std::snprintf(temp_buf, sizeof(temp_buf), "%d°", temp_i);
            AppendVerticalLines(vert, active_weather_.city.c_str(), lines, 3);
            AppendVerticalLines(vert, temp_buf, lines, 9);
            AppendVerticalLines(vert, active_weather_.condition_zh.c_str(), lines, 9);
        } else {
            AppendVerticalLines(vert, active_weather_.city.c_str(), lines, 3);
            AppendVerticalLines(vert, "·", lines, 9);
            AppendVerticalLines(vert, "同步", lines, 9);
        }
        if (footer_glow_label_ != nullptr) {
            lv_obj_set_style_text_color(footer_glow_label_, lv_color_hex(WeatherAccentColor(eff)), 0);
            lv_label_set_text(footer_glow_label_, vert.c_str());
        }
        lv_label_set_text(footer_label_, vert.c_str());
        return;
    }

    const bool is_builtin = (active_recipe_->motif_mode == MotifMode::kBuiltinTemplate);
    const char* seal_ch =
        is_builtin ? FestivalRegistry::GetSealChar(active_recipe_->builtin_template,
                                                   active_recipe_->template_variant)
                   : "艺";
    if (seal_label_ != nullptr) {
        lv_label_set_text(seal_label_, seal_ch);
    }

    const char* title =
        (active_recipe_->greeting[0] != '\0') ? active_recipe_->greeting : active_recipe_->name;

    if (is_builtin) {
        const char* motif = FestivalRegistry::GetPoeticMotif(active_recipe_->builtin_template,
                                                             active_recipe_->template_variant);
        AppendVerticalLines(vert, title, lines, 4);
        AppendVerticalLines(vert, "·", lines, 9);
        AppendVerticalLines(vert, motif, lines, 9);
    } else if (active_recipe_->greeting[0] != '\0' &&
               std::strcmp(active_recipe_->greeting, active_recipe_->name) != 0) {
        AppendVerticalLines(vert, active_recipe_->name, lines, 4);
        AppendVerticalLines(vert, "·", lines, 9);
        AppendVerticalLines(vert, active_recipe_->greeting, lines, 9);
    } else {
        AppendVerticalLines(vert, title, lines, 8);
    }
    if (footer_glow_label_ != nullptr) {
        lv_obj_set_style_text_color(footer_glow_label_,
                                    lv_color_hex(active_recipe_->primary_color), 0);
        lv_label_set_text(footer_glow_label_, vert.c_str());
    }
    lv_label_set_text(footer_label_, vert.c_str());
}

void HoloFestStage::UpdateVoiceWave(float t_sec) {
    if (!voice_active_) return;
    const float speed = voice_speaking_ ? 11.0f : 6.0f;
    for (int i = 0; i < 7; ++i) {
        if (voice_bars_[i] == nullptr) continue;
        const float wave = 0.5f + 0.5f * std::sin(t_sec * speed + static_cast<float>(i) * 0.9f);
        const int h = 4 + static_cast<int>(wave * (voice_speaking_ ? 12.0f : 8.0f));
        lv_obj_set_height(voice_bars_[i], h);
    }
}

void HoloFestStage::RenderFrame() {
    if (!renderer_ || !renderer_->IsReady() || stage_img_ == nullptr) return;

    const int64_t now_ms = esp_timer_get_time() / 1000;
    const float dt =
        (last_frame_ms_ > 0) ? std::clamp((now_ms - last_frame_ms_) * 0.001f, 0.015f, 0.085f)
                             : 0.033f;
    last_frame_ms_ = now_ms;
    const float t_sec = static_cast<float>(now_ms % 3600000LL) * 0.001f;

    if (fade_phase_ == FadePhase::kFadeOut) {
        fade_gain_ = std::max(0.0f, fade_gain_ - dt * 5.8f);
        if (fade_gain_ <= 0.02f) {
            if (has_pending_switch_) {
                if (pending_content_mode_ == StageContent::kClock) {
                    CommitClockLocked(true);
                } else if (pending_content_mode_ == StageContent::kPet) {
                    CommitPetLocked(pending_pet_emo_, pending_pet_speaking_, true);
                }
                has_pending_switch_ = false;
            } else if (has_pending_weather_) {
                CommitWeatherLocked(pending_weather_, pending_weather_preview_,
                                    pending_weather_cond_, pending_weather_reset_intro_);
                has_pending_weather_ = false;
            } else if (has_pending_recipe_) {
                CommitRecipeLocked(*pending_recipe_);
                has_pending_recipe_ = false;
            }
            fade_phase_ = FadePhase::kFadeIn;
        }
    } else if (fade_phase_ == FadePhase::kFadeIn) {
        fade_gain_ = std::min(1.0f, fade_gain_ + dt * 4.5f);
        if (fade_gain_ >= 0.99f) {
            fade_gain_ = 1.0f;
            fade_phase_ = FadePhase::kSteady;
        }
    }

    int burn_dx = 0;
    int burn_dy = 0;
    if (optical_display_ != nullptr) {
        optical_display_->GetBurnInOffset(now_ms, burn_dx, burn_dy);
    }

    const int64_t t0_us = esp_timer_get_time();
    renderer_->RenderFrame(dt, t_sec, now_ms, burn_dx, burn_dy, fade_gain_);
    const int64_t render_us = esp_timer_get_time() - t0_us;
    lv_obj_invalidate(stage_img_);
    if (lv_display_t* disp = lv_display_get_default()) {
        if (lv_timer_t* refr = lv_display_get_refr_timer(disp)) {
            lv_timer_ready(refr);
        }
    }

    static int fps_frames = 0;
    static int64_t fps_window_ms = 0;
    static int64_t render_us_acc = 0;
    ++fps_frames;
    render_us_acc += render_us;
    if (fps_window_ms == 0) {
        fps_window_ms = now_ms;
    } else if (now_ms - fps_window_ms >= 3000) {
        const float fps =
            static_cast<float>(fps_frames) * 1000.0f / static_cast<float>(now_ms - fps_window_ms);
        const float avg_ms = static_cast<float>(render_us_acc) /
                             (static_cast<float>(fps_frames) * 1000.0f);
        ESP_LOGI(kTag, "3D Stage perf: %.1f fps (render=%.2f ms, 1:1 %dx%d)", fps, avg_ms,
                 HoloRenderer::kWidth, HoloRenderer::kHeight);
        fps_frames = 0;
        render_us_acc = 0;
        fps_window_ms = now_ms;
    }

    UpdateArtisticClock(now_ms, false);
    UpdateHudFade(dt, now_ms, false);
    UpdateOsdToast(now_ms);
    UpdateVoiceWave(t_sec);
}

}  // namespace holofest
