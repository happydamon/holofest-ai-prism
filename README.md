# ✨ 浮光节令 · HoloFest

> 把四季流转、全息时钟、窗外晴雨，和一位灵动陪聊的小智 AI 粒子桌宠，装进桌上的一方玻璃棱镜里。

把一块 **40mm 玻璃分光棱镜** 平放在 2.16 寸纯黑 AMOLED 屏幕上，就能在方寸之间看见满屏悬浮旋转的 3D 圣诞树、红灯笼、二十四节气、实时天气与精密全息时钟，搭配左右国风竖排楷体题字与朱砂印章；轻敲棱镜或轻点屏边，烟花就在指尖绽放，对着它轻轻吹口气，满屏星尘瞬间飞散再优雅重聚。

它同时还是一位**随时待命的小智 AI 语音伴侣 & 全息粒子桌宠**——喊一声「你好小智」，屏幕立刻亮出灵动眨眼的发光粒子双眼与动态声波嘴型，陪你自然聊天、查百科，也能一句话切节气、看天气、切时钟、换桌宠表情、放烟花或报出手机设置网址。

**浮光节令（HoloFest）** 基于开源项目 [小智（XiaoZhi）ESP32](https://github.com/78/xiaozhi-esp32) 二次开发，完整保留原有 AI 语音对话，面向 40mm 桌面分光棱镜打造了全套 3D 全息光影、全息星仪时钟、小智粒子桌宠、实时天气、三键实体操控与手机网页工坊。

<p align="center">
  <img src="docs/images/stage-christmas.png" width="180" alt="圣诞节全息圣诞树" />
  <img src="docs/images/stage-pet.png" width="180" alt="小智粒子桌宠" />
  <img src="docs/images/stage-clock.png" width="180" alt="全息星仪时钟" />
  <img src="docs/images/weather-thunder.png" width="180" alt="实时全息雷阵雨" />
</p>

- **适用开发板**：微雪 `Waveshare ESP32-S3-Touch-AMOLED-2.16`（480×480 AMOLED 触摸屏）
- **搭配棱镜**：40×40×40mm 50:50 玻璃分光棱镜（平放静置在屏幕上即可）
- **文档入口**：[功能介绍](docs/功能介绍.md) · [首次烧录与使用教程](docs/首次使用教程.md)

---

## 核心亮点

### 小智 AI 粒子桌宠 & 语音对话记录

平时它可以是安静旋转的节气光影或时钟，也能常驻为纯黑极简的**全息粒子桌宠**——拥有 **10 种灵动全息表情**（待机灵眸、专注聆听、声波对话、开心笑眼、心动爱心、惊喜睁眼、好奇思考、委屈泪光、傲娇怒目、慵懒微眯），会自然眨眼、四处张望，每一种表情都有专属动态发光嘴型。

- **轻敲棱镜切表情**：在桌宠画面下轻敲棱镜顶面（或点按屏边），立刻顺次切换表情；连敲两下秒变心动爱心眼，吹气则惊喜睁眼并吹散像素；
- **语音对话自动联动**：喊一声「你好小智」（或单击 `BOOT` 键），自动唤出桌宠聆听/说话声波嘴型，全息界面保持纯净无杂乱字幕；长按 `BOOT` 键切入小智对话界面，还能清晰回看多轮聊天记录；
- **一句话直控全场**：
  - **换视图与轮播**：「切到全息时钟」「切到小智桌宠」「看看天气」「切回节气」「天气、时钟和节气每 30 秒轮播」
  - **换节日与节气**：「切到圣诞节」「看看冬至」「看看雨水」「切到自定义 1」「恢复自动历法」
  - **调天气与特效**：「把天气改成郑州」「看看下雪特效」「放个烟花」「恭喜发财」「打开镜像」「设置网址是多少」

<p align="center">
  <img src="docs/images/stage-pet.png" width="165" alt="小智待机灵眸" />
  <img src="docs/images/stage-pet-happy.png" width="165" alt="小智开心笑眼" />
  <img src="docs/images/stage-pet-loving.png" width="165" alt="小智心动爱心" />
  <img src="docs/images/stage-pet-speaking.png" width="165" alt="小智声波对话" />
  <img src="docs/images/stage-xiaozhi-chat.png" width="165" alt="小智多轮对话记录" />
</p>

---

### 全息星仪时钟：精密双环表盘，居中纯粹耐看

专供桌面摆件设计的纯黑**全息星仪时钟**：双层蓝青精密表圈搭配 60 格清晰刻度与香槟金 12/3/6/9 主时标，外圈流淌丝滑扫秒彗星光弧，内环实时走动金色时针宝石与青色分针指针；表盘正中对称排布日期、立体发光大字时间与秒数，零干扰纯黑底色，支持独立常驻或与天气、节气、桌宠定时平滑轮播。

<p align="center">
  <img src="docs/images/stage-clock.png" width="230" alt="全息星仪时钟" />
</p>

---

### 4 大节日 + 自定义纪念日，自带 4 秒开场光影

全息主景居中大比例铺满棱镜视野，左侧极细竖排霓虹时钟，右侧朱砂小印章与竖排楷体发光题字；每次切换主题先播一段 4 秒螺旋凝聚开场动画，边缘时间和文字支持在按键或手机后台随时选 **「常驻显示」「3 秒淡出」** 或 **「全部关闭（纯黑无字）」**。

<p align="center">
  <img src="docs/images/stage-christmas.png" width="180" alt="圣诞节" />
  <img src="docs/images/stage-spring-festival.png" width="180" alt="春节" />
  <img src="docs/images/stage-halloween.png" width="180" alt="万圣节" />
  <img src="docs/images/stage-mid-autumn.png" width="180" alt="中秋节" />
</p>

支持设置 1 个**自定义纪念日 / 生日**——当天自动亮起 3D 星光双层蛋糕，**对着棱镜轻轻吹口气就能吹灭蜡烛，升起青烟并炸开三连发金色烟花**。

<p align="center">
  <img src="docs/images/stage-birthday.png" width="210" alt="自定义纪念日星光蛋糕" />
</p>

---

### 24 节气 · 24 套中国传统国风 3D 雕塑

开机联网后自动对照公历与农历，到了哪一天就亮起哪一天的节气或节日。全部 24 节气各有专属传统意象——立春春燕、雨水油纸伞、惊蛰雷鼓紫电、谷雨牡丹、芒种荷塘蜻蜓、夏至浑天仪、秋分银杏、霜降红枫、立冬围炉煮茶、大寒踏雪寻梅，陪你走过一整年。

<p align="center">
  <img src="docs/images/term-jingzhe.png" width="165" alt="惊蛰" />
  <img src="docs/images/term-chunfen.png" width="165" alt="春分" />
  <img src="docs/images/term-lixia.png" width="165" alt="芒种" />
  <img src="docs/images/term-xiazhi.png" width="165" alt="夏至" />
</p>
<p align="center">
  <img src="docs/images/term-bailu.png" width="165" alt="白露" />
  <img src="docs/images/term-shuangjiang.png" width="165" alt="霜降" />
  <img src="docs/images/term-daxue.png" width="165" alt="大雪" />
  <img src="docs/images/term-dongzhi.png" width="165" alt="大寒" />
</p>

---

### 窗外晴雨搬进棱镜：实时全息天气

免注册、免填 Key，连上 Wi-Fi 自动按设定城市每 30 分钟静默刷新天气。晴日（发光日轮与 12 道渐变金芒）、晴夜（闭合弯月与闪烁伴星）、多云（立体积云配探头暖阳）、雨天（高悬雨云与立体斜雨涟漪）、雷阵雨（雷云与粗金闪电）、下雪（巨型六角旋转冰晶雪花）、雾风 **7 套 3D 天气形态鲜明、一目了然**。

支持固定单一视图或定时平滑轮播（节气/天气交替、三视图轮播、全视图轮播）；任意时刻在屏边**上下一滑**即可在「节气 → 天气 → 时钟 → 桌宠」间自由循环，天气下左右滑还能逐个预览全部特效。

<p align="center">
  <img src="docs/images/weather-sunny.png" width="155" alt="晴日" />
  <img src="docs/images/weather-night.png" width="155" alt="晴夜" />
  <img src="docs/images/weather-cloudy.png" width="155" alt="多云" />
  <img src="docs/images/weather-rain.png" width="155" alt="雨天" />
  <img src="docs/images/weather-thunder.png" width="155" alt="雷阵雨" />
  <img src="docs/images/weather-snow.png" width="155" alt="下雪" />
</p>

---

### 三键全控 + 桌面零位移互动

玻璃棱镜平放静置在屏幕上，**完全不需要倾斜或摇晃机身**，机身顶部三枚实体按键与屏边手势即可轻松掌控：

| 实体按键（屏幕正面从左到右） | 单击 | 双击 | 长按 | 三击 |
| :--- | :--- | :--- | :--- | :--- |
| **左键 `KEY`** | 小智音量 `+10%` | 开关棱镜镜像 | 切换边缘文字（常驻/淡出/隐藏） | 循环切换四大视图 |
| **中键 `PWR`** | 小智音量 `-10%` | 切换边缘文字（常驻/淡出/隐藏） | 按约 1.2 秒开关棱镜镜像（长按 6 秒关机） | — |
| **右键 `BOOT`** | 唤醒 / 打断小智 | 循环切换下一主题 | 切全息舞台 / 小智对话界面 | 触发当前强彩蛋 |

- **轻敲与点屏边**：节气/天气下点屏边或轻敲棱镜，烟花/闪电原地炸开（连敲 2 下触发暴风雪或金币雨）；桌宠下轻敲一下直接切换小智表情；
- **对着棱镜吹口气**：闲置时轻吹一口气，3D 粒子瞬间飞散成满屏星尘再优雅聚回（生日蛋糕吹灭蜡烛，桌宠惊喜睁眼）；
- **手机网页控台 & 3D 工坊 DIY**：手机连同一 Wi-Fi 打开 **`http://holofest.local`**（或直接问小智“设置网址是多少”），无需装 App 即可调音量、棱镜镜像、亮度、显示模式、天气城市，也能在「浮光工坊」画霓虹涂鸦或把照片转为 3D 发光像素画存入 4 个掉电保存槽位。

<p align="center">
  <img src="docs/images/stage-diy-doodle.png" width="210" alt="DIY 霓虹手绘" />
  <img src="docs/images/stage-diy-pixel.png" width="210" alt="DIY 悬浮发光像素画" />
</p>

完整图文说明见 👉 [功能介绍](docs/功能介绍.md)。

---

## 烧录与第一次使用

仅适配微雪 **`Waveshare ESP32-S3-Touch-AMOLED-2.16`**，其他尺寸开发板不可通刷。

1. 用支持传数据的 Type-C 线把开发板连上电脑，用 Chrome / Edge 打开 [esptool-js 网页烧录工具](https://espressif.github.io/esptool-js/)（也支持用 `idf.py` 自行编译烧录）；
2. 首次刷机先点 `Erase Flash`，再将合并固件写入 `0x0`，重启开机；
3. 手机连上 `Xiaozhi-XXXX` 热点配好 2.4GHz Wi-Fi，去 [xiaozhi.me](https://xiaozhi.me) 填屏幕 6 位码绑定小智账号；
4. 平稳放上 40mm 玻璃分光棱镜，双击左键 `KEY`（或长按中键 `PWR` 1.2 秒）一键调正棱镜镜像，喊一声 **「你好小智」** 即可开玩。

零基础一步步图文步骤看 👉 [首次烧录与使用教程](docs/首次使用教程.md)。

---

## 开源基础与致谢

浮光节令基于开源项目 **小智（XiaoZhi）ESP32** 二次开发：

- 上游仓库：https://github.com/78/xiaozhi-esp32

感谢小智原作者（[78](https://github.com/78)）及开源社区贡献者。本项目为社区二次开发，**非小智官方产品或官方分支**。
