#include "festival_registry.h"

#include <algorithm>
#include <cctype>
#include <cstring>

namespace holofest {

namespace {

// All 29 themes: 4 Hero Major Festivals + 24 Individualized 3D Solar Terms + 1 Custom Anniversary.
// Every entry carries a curated 3-color holographic palette (primary / secondary / core-sprite),
// dedicated sub-variant (0..2), custom 3D Y-axis rotation speed, and point-cloud density.
constexpr ThemeSpec kThemes[] = {
    // ================= 4 Hero Major Festivals =================
    {"christmas", "圣诞节", "Christmas",
     "700余颗冰青与翠绿闪烁粒子织就3D旋转圣诞树与缠绕螺旋星带，双层全息底座光环悬浮于纯黑虚空，六角晶体雪花飘落伴右上角细腻星爆烟花。",
     ThemeCategory::kMajorFestival, VisualTemplate::kChristmas,
     0x22D3EE, 0x10E8B8, 0xE6FCFF, 12, 25,
     EffectType::kFireworks, EffectType::kSnowStorm, EffectType::kWindBlow,
     0, 44, 100},

    {"spring_festival", "春节", "Spring Festival",
     "朱砂红与鎏金粒子构筑3D旋转宫廷华灯与摇曳金色流苏，底部金色祥云光环流转，升空绽放金红双层细密星爆烟花，双击洒下漫天元宝星芒雨。",
     ThemeCategory::kMajorFestival, VisualTemplate::kSpringFestival,
     0xFF2442, 0xFFBD4A, 0xFFF2C6, 1, 29,
     EffectType::kFireworks, EffectType::kCoinRain, EffectType::kWindBlow,
     0, 38, 100},

    {"halloween", "万圣节", "Halloween",
     "赛博南瓜橙渐变幻紫3D立体瓜棱南瓜灯在紫光魔法阵上旋转，镂空邪魅笑眼闪耀，两只拖曳柔光尾迹的3D小幽灵环绕飞行，轻拍触发迎面闪现。",
     ThemeCategory::kMajorFestival, VisualTemplate::kHalloween,
     0xFF6B1A, 0xA855F7, 0xC4F1FF, 10, 31,
     EffectType::kGhostPop, EffectType::kGhostPop, EffectType::kWindBlow,
     0, 42, 96},

    {"mid_autumn", "中秋节", "Mid-Autumn",
     "银白暖金3D满月中跃现灵动玉兔剪影与倾斜星尘光环，水波金环映照暖橙孔明灯徐徐升空。",
     ThemeCategory::kMajorFestival, VisualTemplate::kMidAutumn,
     0xFDE68A, 0xFB923C, 0xF8FAFC, 9, 17,
     EffectType::kLanternFly, EffectType::kFireworks, EffectType::kLanternFly,
     0, 32, 98},

    // ================= 24 Solar Terms: 24 Unique Traditional Chinese Cultural 3D Emblems =================
    {"lichun", "立春", "Start of Spring",
     "立春启新岁，3D展翅剪尾春燕掠过破土嫩芽，青碧生机星尘在棱镜中盘旋苏醒。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermSpringRain,
     0x34D399, 0x22D3EE, 0xD1FAE5, 2, 4,
     EffectType::kSparkle, EffectType::kPetals, EffectType::kWindBlow,
     0, 44, 96},

    {"yushui", "雨水", "Rain Water",
     "雨水润江南，一柄3D古风油纸伞斜悬水面光环之上，青碧春雨敲落伞面激起层层荧光涟漪。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermSpringRain,
     0x38BDF8, 0x2DD4BF, 0xE0F2FE, 2, 19,
     EffectType::kThunder, EffectType::kSparkle, EffectType::kWindBlow,
     1, 36, 98},

    {"jingzhe", "惊蛰", "Awakening of Insects",
     "惊蛰春雷动，传统雷公连鼓电纹闪耀，分叉锯齿紫白春雷撕裂暗空唤醒万物。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermSpringRain,
     0x60A5FA, 0xC084FC, 0xFEF08A, 3, 5,
     EffectType::kThunder, EffectType::kThunder, EffectType::kWindBlow,
     2, 52, 98},

    {"chunfen", "春分", "Spring Equinox",
     "春分昼夜平分，3D中华太极阴阳双鱼以青粉流光平衡流转，五瓣春花在四周轻柔飘落。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermSpringBlossom,
     0xF472B6, 0x38BDF8, 0xFCE7F3, 3, 20,
     EffectType::kPetals, EffectType::kFireworks, EffectType::kWindBlow,
     0, 38, 98},

    {"qingming", "清明", "Pure Brightness",
     "清明风清景明，一只传统沙燕纸鸢拖曳长尾飘带乘风轻摇，翠柳细丝伴花影漫舞。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermSpringBlossom,
     0x2DD4BF, 0xE2E8F0, 0xCCFBF1, 4, 4,
     EffectType::kPetals, EffectType::kLanternFly, EffectType::kWindBlow,
     1, 34, 94},

    {"guyu", "谷雨", "Grain Rain",
     "谷雨三朝看牡丹，3D多层国色牡丹花雍容盛放，鎏金花蕊闪烁，轻吹卷起漫天五瓣花雨。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermSpringBlossom,
     0xC084FC, 0xFB7185, 0xFDE68A, 4, 20,
     EffectType::kPetals, EffectType::kPetals, EffectType::kWindBlow,
     2, 42, 100},

    {"lixia", "立夏", "Start of Summer",
     "立夏万物长，3D东方翠竹三节凌空、竹叶清影摇曳，初夏流萤在竹林深处呼吸明灭。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermSummerLotus,
     0x34D399, 0x2DD4BF, 0xBEF264, 5, 5,
     EffectType::kSparkle, EffectType::kFireworks, EffectType::kWindBlow,
     0, 30, 96},

    {"xiaoman", "小满", "Grain Buds",
     "小满穗初盈，三株饱满低垂的3D鎏金麦穗随夏风轻摇，金色星辉与麦芒缓缓升腾。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermSummerLotus,
     0xFBBF24, 0x34D399, 0xFEF08A, 5, 21,
     EffectType::kSparkle, EffectType::kPetals, EffectType::kWindBlow,
     1, 34, 98},

    {"mangzhong", "芒种", "Grain in Ear",
     "小荷才露尖尖角，早有蜻蜓立上头——3D四翼发光蜻蜓轻栖荷苞之上，仲夏流萤成海。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermSummerLotus,
     0x2DD4BF, 0xFB7185, 0xFDE047, 6, 5,
     EffectType::kSparkle, EffectType::kThunder, EffectType::kWindBlow,
     2, 32, 100},

    {"xiazhi", "夏至", "Summer Solstice",
     "夏至极昼最盛，中国古代天文瑰宝3D浑天星仪环抱十二芒鎏金曜阳，星轨交错流转。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermSummerSun,
     0xF59E0B, 0xFB7185, 0xFFFBEB, 6, 21,
     EffectType::kFireworks, EffectType::kSparkle, EffectType::kWindBlow,
     0, 48, 100},

    {"xiaoshu", "小暑", "Minor Heat",
     "小暑清风徐来，一柄3D江南宫廷圆形团扇缀以流苏轻摇纳凉，琥珀微光点点浮游。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermSummerSun,
     0xFB923C, 0xFCD34D, 0xFFEDD5, 7, 7,
     EffectType::kSparkle, EffectType::kThunder, EffectType::kWindBlow,
     1, 40, 96},

    {"dashu", "大暑", "Major Heat",
     "大暑骄阳映莲塘，3D九瓣盛放夏荷亭亭玉立于翡翠荷叶之上，热夜叠加电蓝雷暴星爆。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermSummerSun,
     0xF43F5E, 0x34D399, 0xFDE047, 7, 22,
     EffectType::kThunder, EffectType::kFireworks, EffectType::kWindBlow,
     2, 46, 100},

    {"liqiu", "立秋", "Start of Autumn",
     "一叶知秋意，一片3D三裂中国梧桐叶悬于凉风星尘之中，宣告清秋初至。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermAutumnMoon,
     0xFBBF24, 0xFB923C, 0xFEF3C7, 8, 7,
     EffectType::kPetals, EffectType::kLanternFly, EffectType::kWindBlow,
     0, 34, 96},

    {"chushu", "处暑", "End of Heat",
     "处暑暑气清，一叶3D江南乌篷小舟泛舟于秋水光环之上，璀璨倾斜银河横跨天际。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermAutumnMoon,
     0x67E8F9, 0x818CF8, 0xF8FAFC, 8, 23,
     EffectType::kSparkle, EffectType::kFireworks, EffectType::kWindBlow,
     1, 28, 98},

    {"bailu", "白露", "White Dew",
     "蒹葭苍苍白露为霜，3D摇曳芦苇枝头垂悬一颗晶莹高光水晶大露珠，清月微辉。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermAutumnMoon,
     0xA5F3FC, 0x60A5FA, 0xFFFFFF, 9, 7,
     EffectType::kSparkle, EffectType::kSnowStorm, EffectType::kWindBlow,
     2, 26, 100},

    {"qiufen", "秋分", "Autumn Equinox",
     "秋分金风起，3D鎏金扇形双银杏叶清晰勾勒放射叶脉，在冷暖秋色光环间轻盈摇曳。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermAutumnLeaves,
     0xFFBF00, 0xFB923C, 0xFEF3C7, 9, 23,
     EffectType::kPetals, EffectType::kLanternFly, EffectType::kWindBlow,
     0, 40, 96},

    {"hanlu", "寒露", "Cold Dew",
     "采菊东篱下，3D十六瓣金秋菊花凌寒盛放，层叠卷曲花瓣折射澄澈寒秋星光。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermAutumnLeaves,
     0xF59E0B, 0xF472B6, 0xFEF9C3, 10, 8,
     EffectType::kPetals, EffectType::kFireworks, EffectType::kWindBlow,
     1, 44, 98},

    {"shuangjiang", "霜降", "Frost's Descent",
     "霜叶红于二月花，3D五裂锯齿红枫叶灼灼悬浮，底部光环与边缘凝结闪烁冰白霜晶。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermAutumnLeaves,
     0xFF4D29, 0xBAE6FD, 0xF8FAFC, 10, 23,
     EffectType::kPetals, EffectType::kSnowStorm, EffectType::kWindBlow,
     2, 44, 100},

    {"lidong", "立冬", "Start of Winter",
     "立冬围炉煮茶，一尊3D中式古风提梁茶壶暖光微漾，壶口升起袅袅发光热茶雾气。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermWinterFrost,
     0xFB923C, 0x38BDF8, 0xFEF3C7, 11, 7,
     EffectType::kSparkle, EffectType::kLanternFly, EffectType::kWindBlow,
     0, 32, 96},

    {"xiaoxue", "小雪", "Minor Snow",
     "小雪落江南，一座3D双层翘角飞檐雪亭静立冰蓝底座之上，轻柔六角初雪缓缓飘坠。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermWinterFrost,
     0x7DD3FC, 0xA78BFA, 0xF0F9FF, 11, 22,
     EffectType::kSparkle, EffectType::kSnowStorm, EffectType::kSnowStorm,
     1, 32, 96},

    {"daxue", "大雪", "Major Snow",
     "大雪漫琼瑶，3D六瓣巨型晶体雪花雕塑携顶部紫青极光幕布流转，鹅毛密雪纷飞。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermWinterFrost,
     0x38BDF8, 0xA855F7, 0xFFFFFF, 12, 7,
     EffectType::kSnowStorm, EffectType::kSnowStorm, EffectType::kSnowStorm,
     2, 38, 100},

    {"dongzhi", "冬至", "Winter Solstice",
     "冬至夜最长，外圈冰蓝旋雪星环流转，中央一盏3D中式暖金八角团圆宫灯温柔照亮长夜。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermWinterLantern,
     0xFFB84D, 0x38BDF8, 0xFFF7E0, 12, 21,
     EffectType::kLanternFly, EffectType::kFireworks, EffectType::kWindBlow,
     0, 34, 98},

    {"xiaohan", "小寒", "Minor Cold",
     "岁寒然后知松柏之后凋，一株3D苍劲迎客古松挺立于冰蓝雪环之中，青翠傲寒。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermWinterLantern,
     0x34D399, 0x38BDF8, 0xE0F2FE, 1, 5,
     EffectType::kSparkle, EffectType::kSnowStorm, EffectType::kSnowStorm,
     1, 34, 98},

    {"dahan", "大寒", "Major Cold",
     "踏雪寻梅待春归，苍劲折枝梅干上四朵3D五瓣朱红傲梅凌寒怒放，冰蓝风雪映衬暗香。",
     ThemeCategory::kSolarTerm, VisualTemplate::kTermWinterLantern,
     0xFF1E42, 0x22D3EE, 0xFFF0F5, 1, 20,
     EffectType::kFireworks, EffectType::kSnowStorm, EffectType::kWindBlow,
     2, 42, 100},

    // ================= Custom Anniversary / Birthday =================
    {"custom_day", "纪念日", "Special Day",
     "3D旋转双层玫瑰金星尘全息蛋糕携3支摇曳烛火悬浮于香槟星环之上，对着棱镜吹气可吹灭蜡烛化作青烟并炸开全屏金色庆祝烟花！",
     ThemeCategory::kCustomDay, VisualTemplate::kCustomDay,
     0xF472B6, 0xFDE68A, 0x67E8F9, 1, 1,
     EffectType::kFireworks, EffectType::kFireworks, EffectType::kCandleBlow,
     0, 36, 100},
};

struct LunarFestivalDate {
    int year;
    uint8_t cny_month;
    uint8_t cny_day;
    uint8_t mid_month;
    uint8_t mid_day;
};

// Accurate Gregorian dates for Chinese New Year (农历正月初一) and Mid-Autumn (农历八月十五) 2024..2036.
constexpr LunarFestivalDate kLunarTable[] = {
    {2024, 2, 10, 9, 17},
    {2025, 1, 29, 10, 6},
    {2026, 2, 17, 9, 25},
    {2027, 2, 6, 9, 15},
    {2028, 1, 26, 10, 3},
    {2029, 2, 13, 9, 22},
    {2030, 2, 3, 9, 12},
    {2031, 1, 23, 10, 1},
    {2032, 2, 11, 9, 19},
    {2033, 1, 31, 9, 8},
    {2034, 2, 19, 9, 27},
    {2035, 2, 8, 9, 16},
    {2036, 1, 28, 10, 4},
};

bool IsLeapYear(int y) {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

int DaysInMonth(int y, int m) {
    static constexpr int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m < 1 || m > 12) return 30;
    if (m == 2 && IsLeapYear(y)) return 29;
    return kDays[m - 1];
}

int DayOfYear(int y, int m, int d) {
    int sum = 0;
    for (int i = 1; i < m; ++i) {
        sum += DaysInMonth(y, i);
    }
    return sum + d;
}

int DaysBetween(int y1, int m1, int d1, int y2, int m2, int d2) {
    if (y1 == y2) {
        return DayOfYear(y2, m2, d2) - DayOfYear(y1, m1, d1);
    }
    int total = (IsLeapYear(y1) ? 366 : 365) - DayOfYear(y1, m1, d1);
    for (int y = y1 + 1; y < y2; ++y) {
        total += IsLeapYear(y) ? 366 : 365;
    }
    total += DayOfYear(y2, m2, d2);
    return total;
}

bool GetLunarDatesForYear(int year, uint8_t& cny_m, uint8_t& cny_d, uint8_t& mid_m, uint8_t& mid_d) {
    for (const auto& entry : kLunarTable) {
        if (entry.year == year) {
            cny_m = entry.cny_month;
            cny_d = entry.cny_day;
            mid_m = entry.mid_month;
            mid_d = entry.mid_day;
            return true;
        }
    }
    cny_m = 2;
    cny_d = 5;
    mid_m = 9;
    mid_d = 20;
    return false;
}

std::string ToLowerTrim(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (unsigned char c : input) {
        if (c == ' ' || c == '-' || c == '_') {
            if (!out.empty() && out.back() != '_') {
                out.push_back('_');
            }
        } else {
            out.push_back(static_cast<char>(std::tolower(c)));
        }
    }
    while (!out.empty() && out.back() == '_') {
        out.pop_back();
    }
    return out;
}

}  // namespace

size_t FestivalRegistry::Count() {
    return sizeof(kThemes) / sizeof(kThemes[0]);
}

const ThemeSpec& FestivalRegistry::At(size_t index) {
    return kThemes[index % Count()];
}

const ThemeSpec* FestivalRegistry::Find(const std::string& id_or_alias) {
    if (id_or_alias.empty()) {
        return nullptr;
    }
    const std::string norm = ToLowerTrim(id_or_alias);
    if (norm == "auto" || id_or_alias == "自动" || id_or_alias == "自动历法") {
        return nullptr;
    }

    for (size_t i = 0; i < Count(); ++i) {
        if (norm == kThemes[i].id || id_or_alias == kThemes[i].name_zh ||
            norm == ToLowerTrim(kThemes[i].name_en)) {
            return &kThemes[i];
        }
    }

    if (id_or_alias.find("圣诞") != std::string::npos || norm == "xmas") {
        return Find("christmas");
    }
    if (id_or_alias.find("春节") != std::string::npos || id_or_alias.find("过年") != std::string::npos ||
        id_or_alias.find("新年") != std::string::npos || norm == "cny" || norm == "new_year" ||
        norm == "lunar_new_year") {
        return Find("spring_festival");
    }
    if (id_or_alias.find("万圣") != std::string::npos || id_or_alias.find("南瓜") != std::string::npos) {
        return Find("halloween");
    }
    if (id_or_alias.find("中秋") != std::string::npos || norm == "midautumn" || norm == "moon_festival") {
        return Find("mid_autumn");
    }
    if (id_or_alias.find("生日") != std::string::npos || id_or_alias.find("纪念") != std::string::npos ||
        norm == "birthday" || norm == "anniversary" || norm == "custom") {
        return Find("custom_day");
    }

    for (size_t i = 0; i < Count(); ++i) {
        if (id_or_alias.find(kThemes[i].name_zh) != std::string::npos) {
            return &kThemes[i];
        }
    }
    return nullptr;
}

int FestivalRegistry::IndexOf(const std::string& id) {
    for (size_t i = 0; i < Count(); ++i) {
        if (id == kThemes[i].id) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

const ThemeSpec& FestivalRegistry::Next(const std::string& current_id, int delta) {
    int idx = IndexOf(current_id);
    if (idx < 0) {
        idx = 0;
    }
    const int n = static_cast<int>(Count());
    int next_idx = (idx + delta) % n;
    if (next_idx < 0) {
        next_idx += n;
    }
    return kThemes[next_idx];
}

const ThemeSpec& FestivalRegistry::ResolveAuto(int year, int month, int day,
                                               const HoloFestSettings& settings) {
    if (year < 2024 || month < 1 || month > 12 || day < 1 || day > 31) {
        return *Find("christmas");
    }

    if (settings.custom_day_enabled && settings.custom_day_month == month &&
        settings.custom_day_day == day) {
        return *Find("custom_day");
    }

    if (month == 12 && (day == 24 || day == 25)) {
        return *Find("christmas");
    }
    if (month == 10 && (day == 30 || day == 31)) {
        return *Find("halloween");
    }

    uint8_t cny_m = 0, cny_d = 0, mid_m = 0, mid_d = 0;
    GetLunarDatesForYear(year, cny_m, cny_d, mid_m, mid_d);
    const int today_doy = DayOfYear(year, month, day);
    const int cny_doy = DayOfYear(year, cny_m, cny_d);
    if (today_doy >= cny_doy - 1 && today_doy <= cny_doy + 3) {
        return *Find("spring_festival");
    }
    const int mid_doy = DayOfYear(year, mid_m, mid_d);
    if (today_doy >= mid_doy - 1 && today_doy <= mid_doy) {
        return *Find("mid_autumn");
    }

    const int md = month * 100 + day;
    const ThemeSpec* best = nullptr;
    int best_md = -1;
    const ThemeSpec* wrap_last = nullptr;
    int wrap_max_md = -1;

    for (size_t i = 0; i < Count(); ++i) {
        if (kThemes[i].category != ThemeCategory::kSolarTerm) {
            continue;
        }
        const int term_md = kThemes[i].start_month * 100 + kThemes[i].start_day;
        if (term_md > wrap_max_md) {
            wrap_max_md = term_md;
            wrap_last = &kThemes[i];
        }
        if (term_md <= md && term_md > best_md) {
            best_md = term_md;
            best = &kThemes[i];
        }
    }
    if (best != nullptr) {
        return *best;
    }
    return wrap_last != nullptr ? *wrap_last : kThemes[0];
}

NextFestivalInfo FestivalRegistry::GetNextMajorFestival(int year, int month, int day,
                                                        const HoloFestSettings& settings) {
    if (year < 2024 || month < 1 || month > 12 || day < 1 || day > 31) {
        return {"christmas", "圣诞节", -1};
    }

    struct Candidate {
        const char* id;
        const char* name_zh;
        int y;
        int m;
        int d;
    };

    uint8_t cny_m = 0, cny_d = 0, mid_m = 0, mid_d = 0;
    GetLunarDatesForYear(year, cny_m, cny_d, mid_m, mid_d);
    uint8_t cny_m2 = 0, cny_d2 = 0, mid_m2 = 0, mid_d2 = 0;
    GetLunarDatesForYear(year + 1, cny_m2, cny_d2, mid_m2, mid_d2);

    Candidate cands[10] = {
        {"spring_festival", "春节", year, cny_m, cny_d},
        {"mid_autumn", "中秋节", year, mid_m, mid_d},
        {"halloween", "万圣节", year, 10, 31},
        {"christmas", "圣诞节", year, 12, 25},
        {"spring_festival", "春节", year + 1, cny_m2, cny_d2},
        {"mid_autumn", "中秋节", year + 1, mid_m2, mid_d2},
        {"halloween", "万圣节", year + 1, 10, 31},
        {"christmas", "圣诞节", year + 1, 12, 25},
        {"custom_day", "纪念日", year, settings.custom_day_month, settings.custom_day_day},
        {"custom_day", "纪念日", year + 1, settings.custom_day_month, settings.custom_day_day},
    };
    const int count = settings.custom_day_enabled ? 10 : 8;

    NextFestivalInfo best = {"christmas", "圣诞节", 9999};
    for (int i = 0; i < count; ++i) {
        const int diff = DaysBetween(year, month, day, cands[i].y, cands[i].m, cands[i].d);
        if (diff >= 0 && diff < best.days_remaining) {
            best.id = cands[i].id;
            best.name_zh = cands[i].name_zh;
            best.days_remaining = diff;
        }
    }
    return best;
}

EffectType FestivalRegistry::ParseEffect(const std::string& name) {
    const std::string norm = ToLowerTrim(name);
    if (norm == "snow_storm" || norm == "blizzard" || norm == "snow" ||
        name.find("雪") != std::string::npos) {
        return EffectType::kSnowStorm;
    }
    if (norm == "fireworks" || norm == "firework" || name.find("烟花") != std::string::npos) {
        return EffectType::kFireworks;
    }
    if (norm == "coin_rain" || norm == "coins" || norm == "fu" ||
        name.find("金币") != std::string::npos || name.find("发财") != std::string::npos) {
        return EffectType::kCoinRain;
    }
    if (norm == "ghost_pop" || norm == "ghost" || name.find("幽灵") != std::string::npos ||
        name.find("鬼") != std::string::npos) {
        return EffectType::kGhostPop;
    }
    if (norm == "lantern_fly" || norm == "lantern" || name.find("孔明灯") != std::string::npos ||
        name.find("灯笼") != std::string::npos || name.find("天灯") != std::string::npos) {
        return EffectType::kLanternFly;
    }
    if (norm == "thunder" || norm == "lightning" || name.find("闪电") != std::string::npos ||
        name.find("雷") != std::string::npos) {
        return EffectType::kThunder;
    }
    if (norm == "petals" || norm == "petal" || norm == "flower" ||
        name.find("花瓣") != std::string::npos || name.find("飞花") != std::string::npos) {
        return EffectType::kPetals;
    }
    if (norm == "wind_blow" || norm == "wind" || norm == "blow" ||
        name.find("吹风") != std::string::npos || name.find("风") != std::string::npos) {
        return EffectType::kWindBlow;
    }
    if (norm == "candle_blow" || norm == "candle" || name.find("蜡烛") != std::string::npos ||
        name.find("许愿") != std::string::npos) {
        return EffectType::kCandleBlow;
    }
    if (norm == "sparkle" || norm == "star" || name.find("星") != std::string::npos) {
        return EffectType::kSparkle;
    }
    return EffectType::kNone;
}

const char* FestivalRegistry::EffectName(EffectType effect) {
    switch (effect) {
        case EffectType::kSparkle: return "sparkle";
        case EffectType::kSnowStorm: return "snow_storm";
        case EffectType::kFireworks: return "fireworks";
        case EffectType::kCoinRain: return "coin_rain";
        case EffectType::kGhostPop: return "ghost_pop";
        case EffectType::kLanternFly: return "lantern_fly";
        case EffectType::kThunder: return "thunder";
        case EffectType::kPetals: return "petals";
        case EffectType::kWindBlow: return "wind_blow";
        case EffectType::kCandleBlow: return "candle_blow";
        default: return "none";
    }
}

const char* FestivalRegistry::GetSealChar(VisualTemplate tpl, uint8_t /*variant*/) {
    switch (tpl) {
        case VisualTemplate::kChristmas:
        case VisualTemplate::kSpringFestival:
        case VisualTemplate::kHalloween:
        case VisualTemplate::kMidAutumn:
            return "节";
        case VisualTemplate::kCustomDay:
            return "庆";
        case VisualTemplate::kTermSpringRain:
        case VisualTemplate::kTermSpringBlossom:
            return "春";
        case VisualTemplate::kTermSummerLotus:
        case VisualTemplate::kTermSummerSun:
            return "夏";
        case VisualTemplate::kTermAutumnMoon:
        case VisualTemplate::kTermAutumnLeaves:
            return "秋";
        case VisualTemplate::kTermWinterFrost:
        case VisualTemplate::kTermWinterLantern:
            return "冬";
    }
    return "令";
}

const char* FestivalRegistry::GetPoeticMotif(VisualTemplate tpl, uint8_t variant) {
    switch (tpl) {
        case VisualTemplate::kChristmas:      return "星辉圣树";
        case VisualTemplate::kSpringFestival: return "朱砂宫灯";
        case VisualTemplate::kHalloween:      return "幻紫南瓜";
        case VisualTemplate::kMidAutumn:      return "广寒玉兔";
        case VisualTemplate::kCustomDay:      return "星光蛋糕";
        case VisualTemplate::kTermSpringRain:
            return (variant == 0) ? "春燕衔芽" : (variant == 1 ? "油纸听雨" : "雷鼓惊春");
        case VisualTemplate::kTermSpringBlossom:
            return (variant == 0) ? "太极阴阳" : (variant == 1 ? "沙燕纸鸢" : "国色牡丹");
        case VisualTemplate::kTermSummerLotus:
            return (variant == 0) ? "清风墨竹" : (variant == 1 ? "金穗初盈" : "蜻蜓立荷");
        case VisualTemplate::kTermSummerSun:
            return (variant == 0) ? "浑天曜阳" : (variant == 1 ? "江南团扇" : "碧池盛荷");
        case VisualTemplate::kTermAutumnMoon:
            return (variant == 0) ? "一叶梧桐" : (variant == 1 ? "乌篷星河" : "蒹葭玉露");
        case VisualTemplate::kTermAutumnLeaves:
            return (variant == 0) ? "金扇银杏" : (variant == 1 ? "东篱秋菊" : "霜染红枫");
        case VisualTemplate::kTermWinterFrost:
            return (variant == 0) ? "围炉煮茶" : (variant == 1 ? "飞檐雪亭" : "六出冰晶");
        case VisualTemplate::kTermWinterLantern:
            return (variant == 0) ? "暖金宫灯" : (variant == 1 ? "迎客古松" : "踏雪寻梅");
    }
    return "浮光节令";
}

}  // namespace holofest
