# ✨ 浮光节令 · HoloFest

> 把四季流转、窗外晴雨，和一位随时陪聊的 AI 小智，装进桌上的一方玻璃棱镜里。

把一块 **40mm 玻璃分光棱镜** 平放在 2.16 寸纯黑 AMOLED 屏幕上，就能在方寸之间看见悬浮旋转的 3D 圣诞树、红灯笼、二十四节气和实时天气；轻敲棱镜或点一下屏边，烟花就在指尖炸开；对着它轻轻吹口气，满屏星尘瞬间飞散再优雅重聚。

它同时还是一位**随时待命的小智 AI 语音伴侣**——喊一声「你好小智」，就能自然聊天、查百科、听陪伴，也能一句话让它切节日、看天气、改城市、放烟花、下暴风雪或报出手机设置网址。

**浮光节令（HoloFest）** 基于开源项目 [小智（XiaoZhi）ESP32](https://github.com/78/xiaozhi-esp32) 二次开发，完整保留原有 AI 语音对话，面向 40mm 桌面分光棱镜做了全套 3D 全息光影、实时天气、桌面交互与手机网页工坊。

<p align="center">
  <img src="docs/images/stage-christmas.png" width="180" alt="圣诞节全息圣诞树" />
  <img src="docs/images/stage-spring-festival.png" width="180" alt="春节全息红灯笼" />
  <img src="docs/images/weather-thunder.png" width="180" alt="实时全息雷阵雨" />
  <img src="docs/images/stage-voice-listening.png" width="180" alt="小智 AI 语音交互" />
</p>

- **适用开发板**：微雪 `Waveshare ESP32-S3-Touch-AMOLED-2.16`（480×480 AMOLED 触摸屏）
- **搭配棱镜**：40×40×40mm 50:50 玻璃分光棱镜（平放静置在屏幕上即可）
- **文档入口**：[功能介绍](docs/功能介绍.md) · [首次烧录与使用教程](docs/首次使用教程.md)

---

## 核心亮点

### 随时陪聊，还能一句话控全场：小智 AI 语音

平时它是安静旋转的桌面全息光影，喊一声「你好小智」（或轻按机身 `BOOT` 键），它立刻变成你的桌面 AI 伙伴——闲聊解闷、问百科、随时打断都能顺畅接话。

对话时屏幕**不会弹出杂乱文字挡住画面**，只在底部亮起一条呼吸霓虹声波条，让你边看光影边聊天。除了自由对话，还能直接用日常口语指挥它：

- **换节日与节气**：「切到圣诞节」「看看冬至」「看看雨水」「切到自定义 1」「恢复自动历法」
- **看天气与轮播**：「看看天气」「切回节气」「把天气改成郑州」「天气和节日每 30 秒交替显示」「看看雷阵雨特效」
- **放彩蛋与调设置**：「放个烟花」「恭喜发财」「来场暴风雪」「放孔明灯」「打开镜像」「设置网址是多少」

<p align="center">
  <img src="docs/images/stage-voice-listening.png" width="240" alt="小智 AI 语音聆听状态" />
</p>

---

### 4 大节日 + 自定义纪念日，自带 4 秒开场光影

每次切换主题，都会先有一道光环自下而上旋转凝聚成 3D 主景，底部配有朱砂小印章与楷体发光题字；屏幕上的时间和文字支持在手机后台自由选 **「常驻显示」「3 秒淡出」** 或 **「全部关闭（纯黑无字）」**。

<p align="center">
  <img src="docs/images/stage-christmas.png" width="180" alt="圣诞节" />
  <img src="docs/images/stage-spring-festival.png" width="180" alt="春节" />
  <img src="docs/images/stage-halloween.png" width="180" alt="万圣节" />
  <img src="docs/images/stage-mid-autumn.png" width="180" alt="中秋节" />
</p>

还支持设置 1 个**自定义纪念日 / 生日**——当天自动亮起 3D 星光双层蛋糕，**对着棱镜轻轻吹口气就能吹灭蜡烛，升起青烟并炸开三连发金色烟花**。

<p align="center">
  <img src="docs/images/stage-birthday.png" width="220" alt="自定义纪念日星光蛋糕" />
</p>

---

### 24 节气 · 24 套中国传统国风 3D 雕塑

开机联网后自动对照公历与农历，到了哪一天就亮起哪一天的节气或节日。全部 24 节气各有各的传统意象，绝不重样——立春的剪尾春燕、雨水的油纸伞、惊蛰的雷鼓紫电、谷雨的牡丹、芒种的荷塘蜻蜓、夏至的浑天仪、秋分的银杏、霜降的红枫、立冬的围炉煮茶、大寒的踏雪寻梅，陪你走过一整年。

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

免注册、免填 Key，连上 Wi-Fi 自动按你设置的城市每 30 分钟更新一次天气，按晴天、星夜、多云、小雨、雷阵雨、下雪、雾风呈现对应的 3D 全息天气。

支持 **「只看节气」「只看天气」「天气与节气定时交替轮播」** 3 种模式；任意时候在屏边**上下一滑**就能秒切天气和节气，天气画面下左右滑还能试看全部 7 种天气特效。

<p align="center">
  <img src="docs/images/weather-sunny.png" width="180" alt="晴天" />
  <img src="docs/images/weather-rain.png" width="180" alt="雨天" />
  <img src="docs/images/weather-thunder.png" width="180" alt="雷阵雨" />
  <img src="docs/images/weather-snow.png" width="180" alt="下雪" />
</p>

---

### 不动棱镜，也能玩出花样

玻璃棱镜较重，固件**完全不需要晃动或倾斜机身**，静静放在桌上就能玩：

- **点哪里，烟花就在哪里炸开**：指尖轻点棱镜四周露出的屏幕边缘，星爆烟花、水面涟漪或闪电立刻在点击位置原地绽放；
- **隔着棱镜轻轻一敲**：轻敲玻璃棱镜顶面或旁边桌面，按敲击方位弹出烟花/闪电；连续轻敲两下，触发 8 秒暴风雪或满屏金币雨；
- **对着棱镜吹口气**：闲置时对着底部轻吹一下，3D 粒子瞬间被风吹散成满屏星尘，2 秒后优雅聚回原形（生日蛋糕则直接吹灭蜡烛！）；
- **一键回小智原界面**：长按屏边或三击/长按机身 `BOOT` 键，随时切回小智原版表情界面。

---

### 手机打开就能玩：本地控制台 &「浮光工坊」DIY

设备连网后，手机浏览器打开 **`http://holofest.local`**（记不住地址直接问小智“设置网址是多少”），不用装 App 就能一站式控制和创作：

- **随时调参**：一键调正棱镜镜像方向、亮度、**边缘文字 3 档显示（常驻 / 3 秒淡出 / 全部关闭）**、天气城市、轮播时长与轻敲/吹气灵敏度；
- **3D 工坊 DIY**：在手机上自由选配色、涂鸦画霓虹线条，或上传本地图片自动转成 3D 悬浮发光像素画，实时预览并一键推到棱镜上，还能存进 4 个自定义槽位，之后直接喊小智「切到自定义 1」就能呼出。

<p align="center">
  <img src="docs/images/web-console.png" width="260" alt="手机本地控制台" />
  <img src="docs/images/studio-ui.png" width="260" alt="浮光工坊 3D DIY" />
</p>
<p align="center">
  <img src="docs/images/stage-diy-doodle.png" width="210" alt="DIY 霓虹手绘" />
  <img src="docs/images/stage-diy-pixel.png" width="210" alt="DIY 悬浮发光像素画" />
</p>

完整图文说明见 👉 [功能介绍](docs/功能介绍.md)。

---

## 烧录与第一次使用

仅适配微雪 **`Waveshare ESP32-S3-Touch-AMOLED-2.16`**，其他尺寸开发板不可通刷。

1. 用支持传数据的 Type-C 线把开发板连上电脑，用 Chrome / Edge 打开 [esptool-js 网页烧录工具](https://espressif.github.io/esptool-js/)（也支持用 `idf.py` 自行编译烧录）；
2. 首次刷机先点 `Erase Flash`，再将固件刷入芯片，重启开机；
3. 手机连上 `Xiaozhi-XXXX` 热点配好 2.4GHz Wi-Fi，去 [xiaozhi.me](https://xiaozhi.me) 填屏幕 6 位码绑定小智账号；
4. 平稳放上 40mm 玻璃分光棱镜，喊一声 **「你好小智，设置网址是多少」**，手机打开后台把镜像方向调正即可开玩。

零基础一步步图文步骤看 👉 [首次烧录与使用教程](docs/首次使用教程.md)。

---

## 开源基础与致谢

浮光节令基于开源项目 **小智（XiaoZhi）ESP32** 二次开发：

- 上游仓库：https://github.com/78/xiaozhi-esp32

感谢小智原作者（[78](https://github.com/78)）及开源社区贡献者。本项目为社区二次开发，**非小智官方产品或官方分支**。
