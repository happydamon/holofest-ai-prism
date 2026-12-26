#include "holofest_mcp.h"

#include <cJSON.h>
#include <esp_log.h>

#include "festival_registry.h"
#include "holofest_manager.h"
#include "mcp_server.h"

namespace holofest {

namespace {
constexpr const char* kTag = "HoloFestMcp";
}  // namespace

void RegisterHoloFestMcpTools(McpServer& mcp_server) {
    // 1. self.holofest.switch_theme(theme_id)
    mcp_server.AddTool(
        "self.holofest.switch_theme",
        "Switch the HoloFest (浮光节令) holographic prism ornament theme. "
        "Supports 4 major festivals (christmas/圣诞节, spring_festival/春节, halloween/万圣节, "
        "mid_autumn/中秋节), all 24 Chinese solar terms (lichun/立春, yushui/雨水, jingzhe/惊蛰, "
        "chunfen/春分, qingming/清明, guyu/谷雨, lixia/立夏, xiaoman/小满, mangzhong/芒种, "
        "xiazhi/夏至, xiaoshu/小暑, dashu/大暑, liqiu/立秋, chushu/处暑, bailu/白露, qiufen/秋分, "
        "hanlu/寒露, shuangjiang/霜降, lidong/立冬, xiaoxue/小雪, daxue/大雪, dongzhi/冬至, "
        "xiaohan/小寒, dahan/大寒), custom anniversary/birthday (custom_day/纪念日/生日), "
        "user DIY Studio slots (custom_1..custom_4 / 自定义1..自定义4), or "
        "'auto' to restore automatic calendar matching. "
        "Use when the user asks to switch to a festival, solar term, DIY custom slot, birthday cake, or auto mode. "
        "Returns the active theme name and festive atmosphere description for natural reply.",
        PropertyList({Property("theme_id", kPropertyTypeString)}),
        [](const PropertyList& properties) -> ToolResult {
            const std::string requested = properties["theme_id"].value<std::string>();
            auto& mgr = HoloFestManager::GetInstance();
            std::string atmosphere;
            std::string active_name;
            if (!mgr.SwitchTheme(requested, &active_name, &atmosphere)) {
                return std::unexpected("Unknown theme_id: " + requested +
                                       ". Use 'auto', 'christmas', 'spring_festival', 'halloween', "
                                       "'mid_autumn', 'custom_day', or a 24 solar term ID.");
            }
            cJSON* obj = cJSON_CreateObject();
            cJSON_AddBoolToObject(obj, "ok", true);
            cJSON_AddStringToObject(obj, "theme_mode", mgr.GetSettings().theme_mode.c_str());
            cJSON_AddStringToObject(obj, "active_theme", active_name.c_str());
            cJSON_AddStringToObject(obj, "atmosphere", atmosphere.c_str());
            ESP_LOGI(kTag, "MCP switch_theme(%s) -> %s", requested.c_str(), active_name.c_str());
            return ReturnValue(obj);
        });

    // 2. self.holofest.trigger_effect(effect)
    mcp_server.AddTool(
        "self.holofest.trigger_effect",
        "Immediately trigger a holographic particle/visual effect on the HoloFest prism display. "
        "Supported effects: 'snow_storm' (8s blizzard/暴风雪), 'fireworks' (赛博烟花/放烟花), "
        "'coin_rain' (恭喜发财/金币雨/福字雨), 'ghost_pop' (幽灵闪现), 'lantern_fly' (放孔明灯), "
        "'thunder' (闪电春雷), 'petals' (花瓣飞舞), 'wind_blow' (吹风/吹动灯笼), "
        "'candle_blow' (吹灭生日蜡烛), 'sparkle' (星芒闪烁). "
        "Use when the user says things like '放个烟花', '恭喜发财', '下暴风雪', '放孔明灯', '吹蜡烛'.",
        PropertyList({Property("effect", kPropertyTypeString)}),
        [](const PropertyList& properties) -> ToolResult {
            const std::string effect_str = properties["effect"].value<std::string>();
            const EffectType effect = FestivalRegistry::ParseEffect(effect_str);
            if (effect == EffectType::kNone) {
                return std::unexpected("Unknown effect: " + effect_str);
            }
            HoloFestManager::GetInstance().TriggerEffect(effect, true);
            cJSON* obj = cJSON_CreateObject();
            cJSON_AddBoolToObject(obj, "ok", true);
            cJSON_AddStringToObject(obj, "effect", FestivalRegistry::EffectName(effect));
            ESP_LOGI(kTag, "MCP trigger_effect(%s)", FestivalRegistry::EffectName(effect));
            return ReturnValue(obj);
        });

    // 3. self.holofest.set_prism_mode(enable)
    mcp_server.AddTool(
        "self.holofest.set_prism_mode",
        "Enable or disable the beam-splitter prism optical mirror mode (棱镜镜像模式) via zero-CPU "
        "hardware display mirroring. Call with enable=true when user says '打开镜像' / '开启棱镜模式', "
        "or enable=false when user says '关闭镜像' / '正常显示'.",
        PropertyList({Property("enable", kPropertyTypeBoolean)}),
        [](const PropertyList& properties) -> ToolResult {
            const bool enable = properties["enable"].value<bool>();
            auto& mgr = HoloFestManager::GetInstance();
            mgr.SetPrismMode(enable);
            const auto cfg = mgr.GetSettings();
            cJSON* obj = cJSON_CreateObject();
            cJSON_AddBoolToObject(obj, "ok", true);
            cJSON_AddBoolToObject(obj, "prism_mode", enable);
            cJSON_AddBoolToObject(obj, "mirror_x", cfg.mirror_x);
            cJSON_AddBoolToObject(obj, "mirror_y", cfg.mirror_y);
            ESP_LOGI(kTag, "MCP set_prism_mode(%d)", enable ? 1 : 0);
            return ReturnValue(obj);
        });

    // 4. self.holofest.get_status()
    mcp_server.AddTool(
        "self.holofest.get_status",
        "Get HoloFest (浮光节令) ornament status: active view (festival or weather), display mode "
        "(festival/weather/alternate and interval), configured weather city and live weather data "
        "(temperature, condition), active festival or solar term, prism mirror state, countdown "
        "days to next festival, and LAN Web URLs (IP and http://holofest.local). "
        "Use when user asks '现在是什么节日', '现在显示什么模式', '今天天气怎么样', '设置网址是多少'.",
        PropertyList(),
        [](const PropertyList& /*properties*/) -> ToolResult {
            cJSON* obj = HoloFestManager::GetInstance().BuildMcpStatusJson();
            ESP_LOGI(kTag, "MCP get_status()");
            return ReturnValue(obj);
        });

    // 5. self.holofest.switch_view(view)
    mcp_server.AddTool(
        "self.holofest.switch_view",
        "Immediately switch the HoloFest holographic prism view between festival/solar-term, live weather, "
        "dedicated 3D holographic clock, and ElectronBot-style particle pet face. "
        "Values for 'view': 'festival' (切回节气/节日), 'weather' (看看天气/切到天气), "
        "'clock' (看看时钟/全息时钟/切到表盘), 'pet' (看看桌宠/粒子表情/小智表情), or 'toggle' (循环切换视图).",
        PropertyList({Property("view", kPropertyTypeString)}),
        [](const PropertyList& properties) -> ToolResult {
            const std::string view = properties["view"].value<std::string>();
            std::string active_view;
            if (!HoloFestManager::GetInstance().SwitchView(view, true, &active_view)) {
                return std::unexpected("Invalid view: " + view + ". Use 'festival', 'weather', 'clock', 'pet', or 'toggle'.");
            }
            cJSON* obj = cJSON_CreateObject();
            cJSON_AddBoolToObject(obj, "ok", true);
            cJSON_AddStringToObject(obj, "active_view", active_view.c_str());
            const auto wx = HoloFestManager::GetInstance().GetWeatherData();
            if (active_view == "weather") {
                cJSON_AddStringToObject(obj, "city", wx.city.c_str());
                cJSON_AddBoolToObject(obj, "weather_valid", wx.valid);
                if (wx.valid) {
                    cJSON_AddNumberToObject(obj, "temperature_c", wx.temperature_c);
                    cJSON_AddStringToObject(obj, "condition_zh", wx.condition_zh.c_str());
                }
            }
            ESP_LOGI(kTag, "MCP switch_view(%s) -> %s", view.c_str(), active_view.c_str());
            return ReturnValue(obj);
        });

    // 6. self.holofest.set_display_mode(mode, interval_sec)
    mcp_server.AddTool(
        "self.holofest.set_display_mode",
        "Set HoloFest persistent display mode and optional carousel interval. "
        "'mode': 'festival' (只显示节气节日), 'weather' (只显示天气), 'clock' (只显示全息时钟), "
        "'pet' (只显示粒子桌宠), 'alternate' (天气和节气交替轮播), 'cycle_all' (节气/天气/时钟三屏轮播), "
        "or 'cycle_full' (节气/天气/时钟/桌宠四屏全轮播). "
        "'interval_sec' (optional integer 10..3600, default 30): seconds per view in carousel mode. "
        "Use when user says '只显示时钟', '时钟天气和节气轮播', '常驻粒子桌宠', '天气和节日每30秒交替显示'.",
        PropertyList({Property("mode", kPropertyTypeString),
                      Property("interval_sec", kPropertyTypeInteger, 30, 10, 3600)}),
        [](const PropertyList& properties) -> ToolResult {
            const std::string mode = properties["mode"].value<std::string>();
            const int interval = properties["interval_sec"].value<int>();
            auto& mgr = HoloFestManager::GetInstance();
            if (!mgr.SetDisplayMode(mode, interval)) {
                return std::unexpected("Invalid display mode: " + mode +
                                       ". Use 'festival', 'weather', 'clock', 'pet', 'alternate', 'cycle_all', or 'cycle_full'.");
            }
            const auto cfg = mgr.GetSettings();
            cJSON* obj = cJSON_CreateObject();
            cJSON_AddBoolToObject(obj, "ok", true);
            cJSON_AddStringToObject(obj, "display_mode", cfg.display_mode.c_str());
            cJSON_AddNumberToObject(obj, "alternate_interval_sec", cfg.alternate_interval_sec);
            ESP_LOGI(kTag, "MCP set_display_mode(%s, %d)", cfg.display_mode.c_str(),
                     cfg.alternate_interval_sec);
            return ReturnValue(obj);
        });

    // 7. self.holofest.set_weather_city(city)
    mcp_server.AddTool(
        "self.holofest.set_weather_city",
        "Set the real-time weather city for HoloFest (supports Chinese or English city names, e.g. "
        "'北京', '郑州', '上海', '杭州', '成都'), save to NVS, and immediately refresh Open-Meteo weather. "
        "Use when user says '把天气改成郑州', '天气城市设为上海', '查询杭州天气并显示'.",
        PropertyList({Property("city", kPropertyTypeString)}),
        [](const PropertyList& properties) -> ToolResult {
            const std::string city = properties["city"].value<std::string>();
            auto& mgr = HoloFestManager::GetInstance();
            if (!mgr.SetWeatherCity(city, false, 0.0, 0.0, true)) {
                return std::unexpected("City name cannot be empty.");
            }
            const auto cfg = mgr.GetSettings();
            cJSON* obj = cJSON_CreateObject();
            cJSON_AddBoolToObject(obj, "ok", true);
            cJSON_AddStringToObject(obj, "city", cfg.weather_city.c_str());
            cJSON_AddNumberToObject(obj, "lat", cfg.weather_lat);
            cJSON_AddNumberToObject(obj, "lon", cfg.weather_lon);
            cJSON_AddBoolToObject(obj, "refreshing", true);
            ESP_LOGI(kTag, "MCP set_weather_city(%s)", cfg.weather_city.c_str());
            return ReturnValue(obj);
        });

    // 8. self.holofest.preview_weather(condition)
    mcp_server.AddTool(
        "self.holofest.preview_weather",
        "Preview a holographic 3D weather animation on the prism, or restore live real-time weather. "
        "Supported 'condition': 'sunny_day' (晴天/太阳), 'clear_night' (晴夜/星月), 'cloudy' (多云), "
        "'rain' (雨天), 'thunderstorm' (雷阵雨), 'snow' (下雪), 'fog_wind' (雾/大风), or "
        "'live' (恢复实时天气). "
        "Use when user says '看看雷阵雨特效', '看看下雪效果', '预览晴天特效', or '恢复实时天气'.",
        PropertyList({Property("condition", kPropertyTypeString)}),
        [](const PropertyList& properties) -> ToolResult {
            const std::string cond = properties["condition"].value<std::string>();
            std::string label;
            if (!HoloFestManager::GetInstance().PreviewWeather(cond, &label)) {
                return std::unexpected(
                    "Unknown weather condition: " + cond +
                    ". Use sunny_day, clear_night, cloudy, rain, thunderstorm, snow, fog_wind, or live.");
            }
            cJSON* obj = cJSON_CreateObject();
            cJSON_AddBoolToObject(obj, "ok", true);
            cJSON_AddStringToObject(obj, "preview_label", label.c_str());
            ESP_LOGI(kTag, "MCP preview_weather(%s) -> %s", cond.c_str(), label.c_str());
            return ReturnValue(obj);
        });
}

}  // namespace holofest
