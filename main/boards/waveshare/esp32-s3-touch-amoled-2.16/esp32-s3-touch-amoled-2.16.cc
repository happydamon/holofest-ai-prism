#include "wifi_board.h"
#include "display/lcd_display.h"
#include "esp_lcd_co5300.h"

#include "codecs/box_audio_codec.h"
#include "application.h"
#include "button.h"
#include "led/single_led.h"
#include "mcp_server.h"
#include "config.h"
#include "power_save_timer.h"
#include "axp2101.h"
#include "i2c_device.h"
#include "holofest/holofest_manager.h"
#include "holofest/holofest_mcp.h"

#include <atomic>
#include <cstring>
#include <esp_log.h>
#include <esp_timer.h>
#include <esp_lcd_panel_vendor.h>
#include <driver/i2c_master.h>
#include <driver/spi_master.h>
#include "esp_io_expander_tca9554.h"
#include "settings.h"

#include <esp_lcd_touch_cst9217.h>
#include <esp_lvgl_port.h>
#include <lvgl.h>

#define TAG "WaveshareEsp32s3TouchAMOLED2inch16"

class Pmic : public Axp2101 {
public:
    Pmic(i2c_master_bus_handle_t i2c_bus, uint8_t addr) : Axp2101(i2c_bus, addr) {
        WriteReg(0x22, 0b110); // PWRON > OFFLEVEL as POWEROFF Source enable
        WriteReg(0x27, 0x10);  // hold 6s to power off, IRQLEVEL = 1.0s

        // Enable PKEY long press (bit 2 = 0x04) & short press (bit 3 = 0x08) IRQ latches for PWR button
        WriteReg(0x41, ReadReg(0x41) | 0x0C);
        WriteReg(0x49, 0x0F);  // Clear any stale boot-time PKEY flags

        // Disable All DCs but DC1
        WriteReg(0x80, 0x01);
        // Disable All LDOs
        WriteReg(0x90, 0x00);
        WriteReg(0x91, 0x00);

        // Set DC1 to 3.3V
        WriteReg(0x82, (3300 - 1500) / 100);

        // Set ALDO1 to 3.3V
        WriteReg(0x92, (3300 - 500) / 100);

        // Enable ALDO1(MIC)
        WriteReg(0x90, 0x01);

        WriteReg(0x64, 0x02); // CV charger voltage setting to 4.1V

        WriteReg(0x61, 0x02); // set Main battery precharge current to 50mA
        WriteReg(0x62, 0x08); // set Main battery charger current to 400mA ( 0x08-200mA, 0x09-300mA, 0x0A-400mA )
        WriteReg(0x63, 0x01); // set Main battery term charge current to 25mA
    }

    // Read & clear latched AXP2101 PWR key IRQ flags (bit 2 = 0x04 PKEY_LONG, bit 3 = 0x08 PKEY_SHORT)
    uint8_t PollPowerKeyEvents() {
        uint8_t st = ReadReg(0x49);
        uint8_t pkey = st & 0x0C;
        if (pkey != 0) {
            WriteReg(0x49, pkey);
        }
        return pkey;
    }
};

#define LCD_OPCODE_WRITE_CMD (0x02ULL)
#define LCD_OPCODE_READ_CMD (0x03ULL)
#define LCD_OPCODE_WRITE_COLOR (0x32ULL)

static const co5300_lcd_init_cmd_t vendor_specific_init[] = {
    {0x11, (uint8_t[]){0x00}, 0, 600}, // Sleep out

    {0xFE, (uint8_t[]){0x20}, 1, 0},
    {0x19, (uint8_t[]){0x10}, 1, 0},
    {0x1C, (uint8_t[]){0xA0}, 1, 0},

    {0xFE, (uint8_t[]){0x00}, 1, 0},
    {0xC4, (uint8_t[]){0x80}, 1, 0},
    {0x3A, (uint8_t[]){0x55}, 1, 0},
    {0x35, (uint8_t[]){0x00}, 1, 0},
    {0x53, (uint8_t[]){0x20}, 1, 0},
    {0x51, (uint8_t[]){0xFF}, 1, 0},
    {0x63, (uint8_t[]){0xFF}, 1, 0},
    {0x2A, (uint8_t[]){0x00, 0x00, 0x01, 0xDF}, 4, 0},
    {0x2B, (uint8_t[]){0x00, 0x00, 0x01, 0xDF}, 4, 0},
    {0x36, (uint8_t[]){0xA0}, 1, 0},
    {0x29, (uint8_t[]){0x00}, 0, 600},
};

// 在waveshare_amoled_1_75类之前添加新的显示类
class CustomLcdDisplay : public SpiLcdDisplay {
public:
    static void rounder_event_cb(lv_event_t* e) {
        lv_area_t* area = (lv_area_t* )lv_event_get_param(e);
        uint16_t x1 = area->x1;
        uint16_t x2 = area->x2;

        uint16_t y1 = area->y1;
        uint16_t y2 = area->y2;

        // round the start of coordinate down to the nearest 2M number
        area->x1 = (x1 >> 1) << 1;
        area->y1 = (y1 >> 1) << 1;
        // round the end of coordinate up to the nearest 2N+1 number
        area->x2 = ((x2 >> 1) << 1) + 1;
        area->y2 = ((y2 >> 1) << 1) + 1;
    }

    CustomLcdDisplay(esp_lcd_panel_io_handle_t io_handle,
                     esp_lcd_panel_handle_t panel_handle,
                     int width,
                     int height,
                     int offset_x,
                     int offset_y,
                     bool mirror_x,
                     bool mirror_y,
                     bool swap_xy)
        : SpiLcdDisplay(io_handle, panel_handle,
                        width, height, offset_x, offset_y, mirror_x, mirror_y, swap_xy) {
        // Note: UI customization should be done in SetupUI(), not in constructor
        // to ensure lvgl objects are created before accessing them
    }

    void SetTouchHandle(esp_lcd_touch_handle_t touch_handle) { touch_handle_ = touch_handle; }

    // Hardware zero-CPU rotation (0/90/180/270) + beam-splitter mirror via CO5300 MADCTL & CST9217 sync.
    // Verified against esp_lvgl_port_disp.c & Waveshare factory MADCTL=0xA0 (MV=1,MX=0,MY=1):
    //   Native panel & touch axes (MADCTL=0x00): u=0(Buttons)->479(Type-C), v=0(Speaker)->479(TF).
    //   Default 0 deg = Buttons on TOP, Type-C on BOTTOM, TF slot on LEFT, Speaker on RIGHT.
    //   Because CO5300 MADCTL and esp_lcd_touch apply mirror_x(u), mirror_y(v), then swap_xy,
    //   touch always uses the exact same (swap, mx, my) flags as the CO5300 panel!
    void SetPrismTransform(int rotation_deg, bool mirror_x, bool mirror_y) {
        DisplayLockGuard lock(this);
        bool swap = true, mx = false, my = true;
        switch (rotation_deg) {
            case 90:   // Top=TF slot, Bottom=Speaker, Left=Type-C, Right=Buttons
                swap = false; mx = !mirror_x; my = !mirror_y;
                break;
            case 180:  // Top=Type-C, Bottom=Buttons, Left=Speaker, Right=TF slot
                swap = true;  mx = !mirror_y; my = mirror_x;
                break;
            case 270:  // Top=Speaker, Bottom=TF slot, Left=Buttons, Right=Type-C (legacy MADCTL=0x00)
                swap = false; mx = mirror_x;  my = mirror_y;
                break;
            case 0:    // Top=Buttons, Bottom=Type-C, Left=TF slot, Right=Speaker (NEW DEFAULT 0xA0!)
            default:
                swap = true;  mx = mirror_y;  my = !mirror_x;
                break;
        }
        if (panel_ != nullptr) {
            esp_lcd_panel_swap_xy(panel_, swap);
            esp_lcd_panel_mirror(panel_, mx, my);
        }
        if (touch_handle_ != nullptr) {
            esp_lcd_touch_set_swap_xy(touch_handle_, swap);
            esp_lcd_touch_set_mirror_x(touch_handle_, mx);
            esp_lcd_touch_set_mirror_y(touch_handle_, my);
        }
        if (lv_screen_active() != nullptr) {
            lv_obj_invalidate(lv_screen_active());
        }
    }

    virtual bool SetEmotion(const char* emotion) override {
        bool ok = SpiLcdDisplay::SetEmotion(emotion);
        holofest::HoloFestManager::GetInstance().OnEmotionChanged(emotion);
        return ok;
    }

    virtual void SetChatMessage(const char* role, const char* content) override {
        SpiLcdDisplay::SetChatMessage(role, content);
        AppendNativeChatBubble(role, content);
        holofest::HoloFestManager::GetInstance().OnChatMessage(role, content);
    }

    virtual void ClearChatMessages() override {
        SpiLcdDisplay::ClearChatMessages();
        DisplayLockGuard lock(this);
        if (chat_history_box_ != nullptr) {
            lv_obj_clean(chat_history_box_);
        }
    }

    virtual void SetTheme(Theme* theme) override {
        SpiLcdDisplay::SetTheme(theme);
        holofest::HoloFestManager::GetInstance().RefreshStageFonts();
    }

    virtual void SetupUI() override {
        // Call parent SetupUI() first to create all lvgl objects
        SpiLcdDisplay::SetupUI();

        DisplayLockGuard lock(this);
        if (top_bar_ != nullptr) {
            lv_obj_set_style_pad_left(top_bar_, DISPLAY_CORNER_INSET, 0);
            lv_obj_set_style_pad_right(top_bar_, DISPLAY_CORNER_INSET, 0);
        }
        lv_obj_set_style_pad_left(status_bar_, DISPLAY_CORNER_INSET, 0);
        lv_obj_set_style_pad_right(status_bar_, DISPLAY_CORNER_INSET, 0);

        // Keep the centered labels clear of the side icons inside the inset:
        // the left slot fits the network icon (30 px + gap), the right slot
        // also fits the mute icon next to the battery icon.
        constexpr int kIconSlot = DISPLAY_CORNER_INSET + 38;
        constexpr int kRightSlot = DISPLAY_CORNER_INSET + 72;
        constexpr int kLabelWidth = DISPLAY_WIDTH - kIconSlot - kRightSlot;
        constexpr int kLabelOffset = (kIconSlot - kRightSlot) / 2;
        lv_obj_set_width(status_label_, kLabelWidth);
        lv_obj_set_width(notification_label_, kLabelWidth);
        lv_obj_align(status_label_, LV_ALIGN_CENTER, kLabelOffset, 0);
        lv_obj_align(notification_label_, LV_ALIGN_CENTER, kLabelOffset, 0);

        // Enhance XiaoZhi native screen with a comfortable scrollable multi-turn chat log
        // (strictly hidden behind pure-black HoloFest stage so themes remain 100% minimalist!).
        if (emoji_box_ != nullptr) {
            lv_obj_align(emoji_box_, LV_ALIGN_TOP_MID, 0, 56);
        }
        if (bottom_bar_ != nullptr) {
            lv_obj_add_flag(bottom_bar_, LV_OBJ_FLAG_HIDDEN);
        }
        chat_history_box_ = lv_obj_create(lv_screen_active());
        lv_obj_set_size(chat_history_box_, 428, 250);
        lv_obj_align(chat_history_box_, LV_ALIGN_BOTTOM_MID, 0, -24);
        lv_obj_set_style_radius(chat_history_box_, 18, 0);
        lv_obj_set_style_bg_color(chat_history_box_, lv_color_hex(0x070D19), 0);
        lv_obj_set_style_bg_opa(chat_history_box_, 225, 0);
        lv_obj_set_style_border_width(chat_history_box_, 1, 0);
        lv_obj_set_style_border_color(chat_history_box_, lv_color_hex(0x1E293B), 0);
        lv_obj_set_style_pad_all(chat_history_box_, 12, 0);
        lv_obj_set_style_pad_row(chat_history_box_, 10, 0);
        lv_obj_set_flex_flow(chat_history_box_, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(chat_history_box_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START,
                              LV_FLEX_ALIGN_START);
        lv_obj_set_scroll_dir(chat_history_box_, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(chat_history_box_, LV_SCROLLBAR_MODE_AUTO);

        lv_display_add_event_cb(display_, rounder_event_cb, LV_EVENT_INVALIDATE_AREA, NULL);
        const lv_font_t* page_font = status_label_ != nullptr
                                         ? lv_obj_get_style_text_font(status_label_, LV_PART_MAIN)
                                         : nullptr;
        holofest::HoloFestManager::GetInstance().InitializeStageUi(lv_screen_active(), page_font);
    }

private:
    void AppendNativeChatBubble(const char* role, const char* content) {
        if (chat_history_box_ == nullptr || role == nullptr || content == nullptr ||
            content[0] == '\0') {
            return;
        }
        DisplayLockGuard lock(this);
        if (!lock) return;

        // Cap at 12 bubbles so internal SRAM & LVGL object tree stay tightly bounded
        constexpr uint32_t kMaxBubbles = 12;
        while (lv_obj_get_child_cnt(chat_history_box_) >= kMaxBubbles) {
            lv_obj_t* oldest = lv_obj_get_child(chat_history_box_, 0);
            if (oldest != nullptr) {
                lv_obj_del(oldest);
            } else {
                break;
            }
        }

        const bool is_user = (std::strcmp(role, "user") == 0);
        const bool is_sys = (std::strcmp(role, "system") == 0);

        lv_obj_t* row = lv_obj_create(chat_history_box_);
        lv_obj_remove_style_all(row);
        lv_obj_set_width(row, lv_pct(100));
        lv_obj_set_height(row, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row,
                              is_user ? LV_FLEX_ALIGN_END
                                      : (is_sys ? LV_FLEX_ALIGN_CENTER : LV_FLEX_ALIGN_START),
                              LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t* bubble = lv_obj_create(row);
        lv_obj_remove_style_all(bubble);
        lv_obj_set_size(bubble, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_max_width(bubble, 348, 0);
        lv_obj_set_style_radius(bubble, 12, 0);
        lv_obj_set_style_pad_top(bubble, 7, 0);
        lv_obj_set_style_pad_bottom(bubble, 7, 0);
        lv_obj_set_style_pad_left(bubble, 12, 0);
        lv_obj_set_style_pad_right(bubble, 12, 0);
        lv_obj_set_style_bg_color(
            bubble, lv_color_hex(is_user ? 0x0C3547 : (is_sys ? 0x111827 : 0x131F36)), 0);
        lv_obj_set_style_bg_opa(bubble, 235, 0);
        lv_obj_set_style_border_width(bubble, 1, 0);
        lv_obj_set_style_border_color(
            bubble, lv_color_hex(is_user ? 0x22D3EE : (is_sys ? 0x334155 : 0x3B5380)), 0);
        lv_obj_set_style_border_opa(bubble, 180, 0);
        lv_obj_clear_flag(bubble, LV_OBJ_FLAG_SCROLLABLE);

        // Do NOT pin a raw lv_font_t* on lbl: LVGL inherits screen's active text_font automatically,
        // keeping bubble fonts valid across SetTheme() / assets.bin font reloads!
        lv_obj_t* lbl = lv_label_create(bubble);
        lv_obj_set_style_text_color(
            lbl, lv_color_hex(is_user ? 0xE0F9FF : (is_sys ? 0x94A3B8 : 0xF8FAFC)), 0);
        lv_obj_set_style_text_line_space(lbl, 4, 0);
        lv_obj_set_width(lbl, LV_SIZE_CONTENT);
        lv_obj_set_style_max_width(lbl, 322, 0);
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_WRAP);
        lv_label_set_text(lbl, content);

        lv_obj_scroll_to_view_recursive(row, LV_ANIM_OFF);
    }

    esp_lcd_touch_handle_t touch_handle_ = nullptr;
    lv_obj_t* chat_history_box_ = nullptr;
};

class CustomBacklight : public Backlight {
public:
    CustomBacklight(esp_lcd_panel_io_handle_t panel_io) : Backlight(), panel_io_(panel_io) {}

protected:
    esp_lcd_panel_io_handle_t panel_io_;

    virtual void SetBrightnessImpl(uint8_t brightness) override {
        auto display = Board::GetInstance().GetDisplay();
        DisplayLockGuard lock(display);
        uint8_t data[1] = {((uint8_t)((255*  brightness) / 100))};
        int lcd_cmd = 0x51;
        lcd_cmd &= 0xff;
        lcd_cmd <<= 8;
        lcd_cmd |= LCD_OPCODE_WRITE_CMD << 24;
        esp_lcd_panel_io_tx_param(panel_io_, lcd_cmd, &data, sizeof(data));
    }
};

class WaveshareEsp32s3TouchAMOLED2inch16 : public WifiBoard {
private:
    i2c_master_bus_handle_t i2c_bus_;
    Pmic* pmic_ = nullptr;
    Button boot_button_;
    Button user_button_;
    CustomLcdDisplay* display_;
    CustomBacklight* backlight_;
    esp_io_expander_handle_t io_expander = NULL;
    PowerSaveTimer* power_save_timer_;
    esp_timer_handle_t pwr_poll_timer_ = nullptr;
    std::atomic<bool> pwr_poll_pending_{false};
    int pwr_pending_clicks_ = 0;
    int64_t pwr_last_short_ms_ = 0;

    void InitializePowerSaveTimer() {
        power_save_timer_ = new PowerSaveTimer(-1, 60, 300);
        power_save_timer_->OnEnterSleepMode([this]() {
            if (holofest::HoloFestManager::GetInstance().IsStageVisible()) {
                power_save_timer_->WakeUp();
                return;
            }
            GetDisplay()->SetPowerSaveMode(true);
            GetBacklight()->SetBrightness(20); });
        power_save_timer_->OnExitSleepMode([this]() {
            GetDisplay()->SetPowerSaveMode(false);
            GetBacklight()->RestoreBrightness(); });
        power_save_timer_->OnShutdownRequest([this](){
            if (holofest::HoloFestManager::GetInstance().IsStageVisible()) {
                return;
            }
            pmic_->PowerOff(); });
        power_save_timer_->SetEnabled(true);
    }

    void InitializeCodecI2c() {
        // Initialize I2C peripheral
        i2c_master_bus_config_t i2c_bus_cfg = {
            .i2c_port = I2C_NUM_0,
            .sda_io_num = AUDIO_CODEC_I2C_SDA_PIN,
            .scl_io_num = AUDIO_CODEC_I2C_SCL_PIN,
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .flags = {
                .enable_internal_pullup = 1,
            },
        };
        ESP_ERROR_CHECK(i2c_new_master_bus(&i2c_bus_cfg, &i2c_bus_));
    }

    void InitializeTca9554(void) {
        esp_err_t ret = esp_io_expander_new_i2c_tca9554(i2c_bus_, I2C_ADDRESS, &io_expander);
        if (ret != ESP_OK)
            ESP_LOGE(TAG, "TCA9554 create returned error");
        ret = esp_io_expander_set_dir(io_expander, IO_EXPANDER_PIN_NUM_4, IO_EXPANDER_INPUT);
        ESP_ERROR_CHECK(ret);
    }

    void InitializeAxp2101() {
        ESP_LOGI(TAG, "Init AXP2101");
        pmic_ = new Pmic(i2c_bus_, 0x34);
    }

    void InitializeSpi() {
        spi_bus_config_t buscfg = {};
        buscfg.sclk_io_num = EXAMPLE_PIN_NUM_LCD_PCLK;
        buscfg.data0_io_num = EXAMPLE_PIN_NUM_LCD_DATA0;
        buscfg.data1_io_num = EXAMPLE_PIN_NUM_LCD_DATA1;
        buscfg.data2_io_num = EXAMPLE_PIN_NUM_LCD_DATA2;
        buscfg.data3_io_num = EXAMPLE_PIN_NUM_LCD_DATA3;
        buscfg.max_transfer_sz = DISPLAY_WIDTH*  DISPLAY_HEIGHT*  sizeof(uint16_t);
        buscfg.flags = SPICOMMON_BUSFLAG_QUAD;
        ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO));
    }

    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting) {
                EnterWifiConfigMode();
                return;
            }
            app.ToggleChatState();
        });

        boot_button_.OnDoubleClick([this]() {
            if (power_save_timer_ != nullptr) {
                power_save_timer_->WakeUp();
            }
            auto& holo = holofest::HoloFestManager::GetInstance();
            if (holo.IsStageVisible()) {
                holo.CycleTheme(1);
                return;
            }
#if CONFIG_USE_DEVICE_AEC
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateIdle) {
                app.SetAecMode(app.GetAecMode() == kAecOff ? kAecOnDeviceSide : kAecOff);
                return;
            }
#endif
            holo.CycleTheme(1);
        });

        boot_button_.OnLongPress([this]() {
            if (power_save_timer_ != nullptr) {
                power_save_timer_->WakeUp();
            }
            holofest::HoloFestManager::GetInstance().ToggleStageVisibility();
        });

        boot_button_.OnMultipleClick(
            [this]() {
                if (power_save_timer_ != nullptr) {
                    power_save_timer_->WakeUp();
                }
                holofest::HoloFestManager::GetInstance().HandleDoubleTap();
            },
            3);

        // Physical KEY button (GPIO18): Volume Up / Prism Mirror Toggle / HUD Cycle / View Switch
        user_button_.OnClick([this]() {
            if (power_save_timer_ != nullptr) {
                power_save_timer_->WakeUp();
            }
            holofest::HoloFestManager::GetInstance().AdjustOutputVolume(10);
        });

        user_button_.OnDoubleClick([this]() {
            if (power_save_timer_ != nullptr) {
                power_save_timer_->WakeUp();
            }
            holofest::HoloFestManager::GetInstance().TogglePrismMode();
        });

        user_button_.OnLongPress([this]() {
            if (power_save_timer_ != nullptr) {
                power_save_timer_->WakeUp();
            }
            holofest::HoloFestManager::GetInstance().CycleHudMode();
        });

        user_button_.OnMultipleClick(
            [this]() {
                if (power_save_timer_ != nullptr) {
                    power_save_timer_->WakeUp();
                }
                holofest::HoloFestManager::GetInstance().SwitchView("toggle", true);
            },
            3);

        // Physical PWR button (AXP2101 PEK via I2C 0x49):
        // Single click = Volume Down (-10%), Double click = Cycle HUD Mode,
        // ~1.2s Long press = Toggle Prism Mirror (holding 6s retains HW power-off!).
        esp_timer_create_args_t pwr_timer_args = {
            .callback = &WaveshareEsp32s3TouchAMOLED2inch16::OnPwrPollTimer,
            .arg = this,
            .dispatch_method = ESP_TIMER_TASK,
            .name = "pwr_key_poll",
            .skip_unhandled_events = true,
        };
        if (esp_timer_create(&pwr_timer_args, &pwr_poll_timer_) == ESP_OK) {
            esp_timer_start_periodic(pwr_poll_timer_, 75000ULL);  // 75ms lightweight poll
        }
    }

    static void OnPwrPollTimer(void* arg) {
        auto* self = static_cast<WaveshareEsp32s3TouchAMOLED2inch16*>(arg);
        if (self == nullptr || self->pmic_ == nullptr) return;
        if (self->pwr_poll_pending_.exchange(true)) return;
        Application::GetInstance().Schedule([self]() {
            self->PollPwrButton();
            self->pwr_poll_pending_.store(false);
        });
    }

    void PollPwrButton() {
        if (pmic_ == nullptr) return;
        const uint8_t ev = pmic_->PollPowerKeyEvents();
        const int64_t now_ms = esp_timer_get_time() / 1000;

        // AXP2101 INTSTS1 (0x49): Bit 2 (0x04) = PKEY_LONG (~1.0-1.5s), Bit 3 (0x08) = PKEY_SHORT!
        if (ev & 0x04) {  // AXP2101 PKEY_LONG (~1.0-1.5s hold) -> Toggle Prism Mirror Mode
            pwr_pending_clicks_ = 0;
            if (power_save_timer_ != nullptr) power_save_timer_->WakeUp();
            ESP_LOGI(TAG, "PWR long press (0x%02x) -> TogglePrismMode", ev);
            holofest::HoloFestManager::GetInstance().TogglePrismMode();
            return;
        }
        if (ev & 0x08) {  // AXP2101 PKEY_SHORT -> Single click Vol -10%, Double click Cycle HUD
            if (power_save_timer_ != nullptr) power_save_timer_->WakeUp();
            ++pwr_pending_clicks_;
            pwr_last_short_ms_ = now_ms;
            if (pwr_pending_clicks_ >= 2) {
                pwr_pending_clicks_ = 0;
                ESP_LOGI(TAG, "PWR double click -> CycleHudMode");
                holofest::HoloFestManager::GetInstance().CycleHudMode();
                return;
            }
        }
        if (pwr_pending_clicks_ == 1 && (now_ms - pwr_last_short_ms_) >= 380) {
            pwr_pending_clicks_ = 0;
            ESP_LOGI(TAG, "PWR single click -> Volume -10%%");
            holofest::HoloFestManager::GetInstance().AdjustOutputVolume(-10);
        }
    }

    void InitializeDisplay() {
        esp_lcd_panel_io_handle_t panel_io = nullptr;
        esp_lcd_panel_handle_t panel = nullptr;

        // 液晶屏控制IO初始化
        ESP_LOGD(TAG, "Install panel IO");
        esp_lcd_panel_io_spi_config_t io_config = {};
        io_config.cs_gpio_num = EXAMPLE_PIN_NUM_LCD_CS;
        io_config.dc_gpio_num = GPIO_NUM_NC;
        io_config.spi_mode = 0;
        io_config.pclk_hz = 40 * 1000 * 1000;
        io_config.trans_queue_depth = 10;
        io_config.lcd_cmd_bits = 32;
        io_config.lcd_param_bits = 8;
        io_config.flags.quad_mode = true;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI2_HOST, &io_config, &panel_io));

        // 初始化液晶屏驱动芯片
        ESP_LOGD(TAG, "Install LCD driver");
        const co5300_vendor_config_t vendor_config = {
            .init_cmds = &vendor_specific_init[0],
            .init_cmds_size = sizeof(vendor_specific_init) / sizeof(co5300_lcd_init_cmd_t),
            .flags = {
                .use_qspi_interface = 1,
            }};

        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = EXAMPLE_PIN_NUM_LCD_RST;
        panel_config.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
        panel_config.bits_per_pixel = 16;
        panel_config.vendor_config = (void* )&vendor_config;
        ESP_ERROR_CHECK(esp_lcd_new_panel_co5300(panel_io, &panel_config, &panel));
        esp_lcd_panel_reset(panel);
        esp_lcd_panel_init(panel);
        esp_lcd_panel_invert_color(panel, false);
        // Default ergonomic orientation: Buttons on TOP, Type-C on BOTTOM (MADCTL=0xA0: MV=1, MX=0, MY=1).
        esp_lcd_panel_swap_xy(panel, true);
        esp_lcd_panel_mirror(panel, false, true);
        esp_lcd_panel_disp_on_off(panel, true);
        display_ = new CustomLcdDisplay(panel_io, panel,
                                        DISPLAY_WIDTH, DISPLAY_HEIGHT, DISPLAY_OFFSET_X, DISPLAY_OFFSET_Y,
                                        /*mirror_x=*/false, /*mirror_y=*/true, /*swap_xy=*/true);
        backlight_ = new CustomBacklight(panel_io);
        backlight_->RestoreBrightness();
    }

    void InitializeTouch() {
        esp_lcd_touch_handle_t tp;
        esp_lcd_touch_config_t tp_cfg = {
            .x_max = DISPLAY_WIDTH - 1,
            .y_max = DISPLAY_HEIGHT - 1,
            .rst_gpio_num = PIN_NUM_TOUCH_RST,
            .int_gpio_num = PIN_NUM_TOUCH_INT,
            .levels = {
                .reset = 0,
                .interrupt = 0,
            },
            .flags = {
                .swap_xy = 1,
                .mirror_x = 0,
                .mirror_y = 1,
            },
        };
        esp_lcd_panel_io_handle_t tp_io_handle = NULL;
        esp_lcd_panel_io_i2c_config_t tp_io_config = ESP_LCD_TOUCH_IO_I2C_CST9217_CONFIG();
        tp_io_config.scl_speed_hz = 400*  1000;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c(i2c_bus_, &tp_io_config, &tp_io_handle));
        ESP_LOGI(TAG, "Initialize touch controller");
        ESP_ERROR_CHECK(esp_lcd_touch_new_i2c_cst9217(tp_io_handle, &tp_cfg, &tp));
        if (display_ != nullptr) {
            display_->SetTouchHandle(tp);
        }
        const lvgl_port_touch_cfg_t touch_cfg = {
            .disp = lv_display_get_default(),
            .handle = tp,
        };
        lvgl_port_add_touch(&touch_cfg);
        ESP_LOGI(TAG, "Touch panel initialized successfully");
    }

    // 初始化工具
    void InitializeTools() {
        auto &mcp_server = McpServer::GetInstance();
        mcp_server.AddTool("self.system.reconfigure_wifi",
            "End this conversation and enter WiFi configuration mode.\n"
            "**CAUTION** You must ask the user to confirm this action.",
            PropertyList(), [this](const PropertyList& properties) {
                EnterWifiConfigMode();
                return true;
            });
        holofest::RegisterHoloFestMcpTools(mcp_server);
    }

public:
    WaveshareEsp32s3TouchAMOLED2inch16()
        : boot_button_(BOOT_BUTTON_GPIO), user_button_(USER_BUTTON_GPIO) {
        InitializePowerSaveTimer();
        InitializeCodecI2c();
#if CONFIG_BOARD_TYPE_WAVESHARE_ESP32_S3_TOUCH_AMOLED_1_75
        InitializeTca9554();
#endif
        InitializeAxp2101();
        InitializeSpi();
        InitializeDisplay();
        InitializeTouch();
        holofest::HoloFestManager::GetInstance().InitializeHardware(
            i2c_bus_, display_, backlight_,
            [this](int rot, bool mx, bool my) {
                if (display_ != nullptr) {
                    display_->SetPrismTransform(rot, mx, my);
                }
            });
        InitializeButtons();
        InitializeTools();
    }

    virtual AudioCodec* GetAudioCodec() override {
        static BoxAudioCodec audio_codec(
            i2c_bus_, 
            AUDIO_INPUT_SAMPLE_RATE, 
            AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_GPIO_MCLK, 
            AUDIO_I2S_GPIO_BCLK, 
            AUDIO_I2S_GPIO_WS, 
            AUDIO_I2S_GPIO_DOUT, 
            AUDIO_I2S_GPIO_DIN,
            AUDIO_CODEC_PA_PIN, 
            AUDIO_CODEC_ES8311_ADDR, 
            AUDIO_CODEC_ES7210_ADDR, 
            AUDIO_INPUT_REFERENCE,
            30.0f, -1, 0.0f, AUDIO_CODEC_PA_VOLTAGE);
        return &audio_codec;
    }

    virtual Display* GetDisplay() override {
        return display_;
    }

    virtual Backlight* GetBacklight() override {
        return backlight_;
    }

    virtual bool GetBatteryLevel(int &level, bool &charging, bool &discharging) override {
        static bool last_discharging = false;
        charging = pmic_->IsCharging();
        discharging = pmic_->IsDischarging();
        if (discharging != last_discharging)
        {
            power_save_timer_->SetEnabled(discharging);
            last_discharging = discharging;
        }

        level = pmic_->GetBatteryLevel();
        return true;
    }

    virtual void StartNetwork() override {
        WifiBoard::StartNetwork();
        holofest::HoloFestManager::GetInstance().StartServices();
    }

    virtual void SetPowerSaveLevel(PowerSaveLevel level) override {
        if (level != PowerSaveLevel::LOW_POWER) {
            power_save_timer_->WakeUp();
        }
        WifiBoard::SetPowerSaveLevel(level);
    }
};

DECLARE_BOARD(WaveshareEsp32s3TouchAMOLED2inch16);
