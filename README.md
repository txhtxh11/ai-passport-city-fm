# City FM：AI Passport 独立城市网络电台

基于 [liangdabiao/ai-passport-radio-browser](https://github.com/liangdabiao/ai-passport-radio-browser)（MIT）改造的独立固件。它不再启动小智、不连接小智云，也不需要飞牛 NAS 或自建转码网关；联网后直接访问公共电台目录和公开直播流。

## 已实现

- **开机即独立电台**，不是小智里的一个插件；AI Passport（ESP32‑C3 / 8 MB）上沿用已验证的屏幕、三键 ADC、ES8311、Helix MP3 解码器与 raw-socket 播放链路。
- **全国选城**：标题页可浏览全国337个选择项——333个大陆地级行政区（地级市、地区、自治州、盟）及4个直辖市；选择写入 NVS。公共IP定位成功后加载所在城市；定位错到无可用源城市时回退默认韶关，不把用户困在空页。
- **手机热点配网**：无已保存 Wi‑Fi 时长按 OK 打开热点 **CityFM**（开放热点），手机连接后打开 **http://192.168.4.1**。页面扫描附近 2.4 GHz 网络并保存凭据。低内存设备上主页按512字节流式发送，能正常打开。
- **保存多个 Wi‑Fi**：底层最多保存10组，新的置前；周围有多个已保存热点时按信号质量选择。换到有已保存网络的地方自动重连；全部不可用时进入配网。
- **纯公网电台目录**：经公共 HTTP RadioBrowser 节点按城市名查询 MP3、非 HLS、最近检查可用且隐藏故障的台；只接受设备能直连的 HTTP，蜻蜓 `https://lhttp*.qtfm.cn/live/...` 规范为已测可用的 `http://lhttp.qingting.fm/live/...`。不经过 NAS、不转码。
- **本地优先、省内补足**：先查所选城市，不足8个再查所属省补充。界面和串口日志区分本地台与省内台，不把省级台冒充本地台。
- **动态名称中文字库**：16px Noto 子集覆盖 UI、全国城市名、RadioBrowser 中国区1145条 MP3 台名所用字符，避免“综”等动态字出现口型乱码。
- **熄屏省电**：无操作30秒自动关背光，播放继续；双击 OK 可手动熄屏；熄屏时第一次按任意键/OK只唤醒屏幕，该次按键被吞掉，不换台、不暂停、不返回。左侧硬件电源键接硬件锁存、不在 MCU GPIO 上，固件无法把它改成熄屏键。

## 操作

| 页面 | 短按上/下 | 长按上/下 | 短按 OK | 长按 OK |
|---|---|---|---|---|
| 标题/选城 | 上一城/下一城（存 NVS） | 跨10城 | 进入电台页 | 打开配网热点 |
| 电台 | 上一台/下一台；播放中立即切 | 音量 ± | 播放/暂停 | 返回标题并停播 |
| 任意页面 | 双击 OK：手动熄屏。熄屏后任意功能键只唤醒。 |

## 实测记录（2026‑12‑18，AI Passport v2 硬件）

- 只写应用地址 `0x10000`，esptool 回读哈希校验通过；设备原小智 v2 应用及原厂8 MB完整备份保留在工作区，不属于公开源码。
- 热配网页面 `/scan`、`/saved/list`、`/` 正常；首次配网成功保存 Wi‑Fi，重启自动重连 `ASUS`，获得 `192.168.50.244`。
- 标题页切换韶关、深圳、再回韶关，NVS/动态查询正常；串口日志显示韶关 `local=1 total=7`、深圳 `local=4 total=10`。
- RadioBrowser 实际返回 HTTP 1152/6754字节，设备完整解析并加载：韶关综合广播＋广东音乐之声、珠江经济台、股市广播、交通之声、城市之声、新闻广播。
- 播放器实际连接 `audio/mpeg`，解析并打开 `48000 Hz / 2ch / 64 kbps` 音频输出；空闲日志出现 `空闲熄屏（播放继续）`。

### 关于“韶关有几个本地台”

截至上述日期，**只有一个正在提供可直连公开 MP3 流的真正韶关本地台：韶关综合广播**。其余6条是标明“广东…”的省内补充，界面会标“省内电台”，不是韶关本地台。公开资料确实另有“韶关交通旅游广播 FM97.5”：TingFM 索引为 post 16551、指向蜻蜓频道5022075，但实测该64k URL返回404；另一收听导航明确标注该台“停播”。因此没有把它写成虚假的可用台，也不能把 GHz 天线广播当作设备自带模拟FM——AI Passport 没有模拟调谐器，本固件是网络电台。

## 已知限制

- 目录依赖第三方公共 RadioBrowser 数据；某地目录无记录不等于该地没有广播，只表示没找到可验证的公开网络流。未公开、需登录、仅限 App/DRM 的源不会也不能抓取。
- 当前只解码 MP3；AAC、HLS、仅 HTTPS 的流不在支持范围。自动IP定位受运营商出口/VPN影响，可能不准，以手动选城为准。
- 公网 CDN 的持续供流速度不受固件控制；重连、缓冲能缓解短暂抖动，不能保证所有台在所有时段无限卡顿。此独立固件已移除小智云/大应用负担，但不承诺上游永远不会欠载。
- 这版选城在设备上操作（长按跳10），尚未实现手机端城市选择网页；手机热点页面用于 Wi‑Fi 配网。

## 构建

ESP-IDF v5.5.3，目标 ESP32‑C3、8 MB flash。组件依赖见 `dependencies.lock`；首次构建由 IDF Component Manager 获取。

```powershell
# PowerShell，先激活本机 ESP-IDF 环境
idf.py build
# 输出 build/FoloToy-AI-Passport.bin，最新约1.87 MB
```

**不要直接执行 `idf.py flash` 或写本项目默认分区表刷到已备份的 AI Passport。** 上游基线分区表给 factory 8MB 左右，会覆盖本机原有的宠物资源/设置/Recovery；本固件适配原有 miniapp 布局的 factory `0x10000`，大小必须小于 `0x2ce000`。安全升级只写应用：

```powershell
python -m esptool --chip esp32c3 --port COM4 --baud 460800 write-flash 0x10000 build/FoloToy-AI-Passport.bin
```

设备恢复小智 v2 同样只写其应用镜像到 `0x10000`；最后手段是恢复自己的8 MB原厂完整备份（含私人 Wi‑Fi，不上传 GitHub）。分享新设备应只分享应用，不复制自己的 NVS。

## 源码与数据出处

- 上游驱动/播放器骨架：FoloToy / `liangdabiao/ai-passport-radio-browser`，MIT。
- `main/nr_city.c`：由公开 `modood/Administrative-divisions-of-China` 国内行政区数据生成，333个地级行政区＋4直辖市。
- `main/nr_directory.c`：纯公网目录客户端；单块10 KB HTTP缓冲、原地 chunked 解框、轻量字符串提取（不构建完整JSON DOM，适配约25 KB启动堆）。这是对社区城市电台思路的独立低内存实现；另阅读了社区 `leo0183/leo-radio`、`shulinbao/ai-passport-radio` 的交互/电源说明用于核对。
- `assets/fonts/nr_font_16.c`：Noto Sans CJK SC（SIL OFL 1.1）子集，由 `tools/net-radio/gen_font.py` 生成；动态台名清单在 `main/nr_radio_glyphs.h`。字库母体OTF不在仓库中，重建时按脚本 `--download` 获取。
- Wi‑Fi 多凭据与门户：Espressif `esp-wifi-connect` 家族组件；本仓库对其门户主页做低内存分块发送修复。

源码：<https://github.com/txhtxh11/ai-passport-city-fm>。仓库不含作者的 Wi‑Fi 名称、密码、设备NVS或完整备份。
