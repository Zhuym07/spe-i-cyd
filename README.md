# SPF-I 型便携联络装置 · ESP32 CYD

[网页刷写](https://spf-i.ckar.fly/#install) · [使用指南](https://spf-i.ckar.fly/#guide) · [固件校验](https://spf-i.ckar.fly/firmware/SHA256SUMS) · [授权说明](NOTICE.md)

**SPF-I** 是给 ESP32-2432S028R 制作的《重返未来：1999》非官方同人联络器。这里维护 ESP32 固件和 Cloudflare Pages 网页刷写器。支持维尔汀像素待机、开机动画、触屏交互和离线 TF 卡 TXT 阅读。

SPF-I is a fan-made Reverse: 1999 pocket communicator for the 2.8-inch Cheap Yellow Display. This repository includes Arduino / PlatformIO firmware and a self-hosted Web Serial installer. No cloud account, Wi-Fi connection or mobile app is required on the device.

![SPF-I 互动待机动作预览](https://spf-i.ckar.fly/img/Idle.gif)

## 设备

| 项目 | 适配范围 |
| --- | --- |
| 主控 | 经典 ESP32，4 MB Flash，ESP32-2432S028R |
| 屏幕 | 320 × 240，2.8 英寸，XPT2046 电阻触摸。支持尝试 ILI9341、ILI9341V 和 ST7789，未覆盖所有实板批次 |
| 音频 | GPIO26 板载功放，另接匹配的无源喇叭 |
| 存储 | FAT32 microSD，CS 5、SCK 18、MISO 19、MOSI 23 |
| 触控 | CS 33、CLK 25、MISO 39、MOSI 32，软件 SPI 独立于存储卡 |
| 版本 | V19.0.0，保留 V10 阅读位置的按书迁移 |

<a id="install"></a>
## 安装与更新

**V19.0.0 新增签名 OTA 和独立恢复程序。** 从 V18 或 LAB 首次更新需要 USB 迁移。旧的机内画廊会被覆盖，请先将需要的画作逐张导出到 TF 卡，再确认迁移。导出的是 BMP 文件，无法直接还原成机内画位。V19 保留八个画位，采用单独的数据分区。

- **联网更新**　设置 → 关于 → 系统更新 → 热点更新。手机连 SPF-I-REC，使用设备显示的临时 KEY。在浏览器打开 http://192.168.4.1，输入可信的 2.4 GHz Wi-Fi、密码和 KEY。设备会关闭本地热点、校时并从正式 Pages 获取签名包。如网络限制 NTP，请使用离线包。配网数据通过热点内的 HTTP 表单传输，请勿在公共场所泄露 KEY。可使用临时手机热点。
- **离线更新**　下载 [SPFI.UPD](https://spf-i.ckar.fly/firmware/SPFI.UPD)，在恢复网页手动上传，或将文件放到 FAT32 卡根目录后选择 TF 卡更新。无卡时通过签名头检查就开始写入，中断需要重传。更新结束后从卡上移走文件。不要把 UPD 当 BIN 烧录。
- **进入救援**　先松开 BOOT，点按 EN / RESET 后随即按住 BOOT 一秒。按着 BOOT 上电会进入芯片下载模式。恢复程序独立显示密码和进度，未写入时可再按一次 BOOT 返回。首次启动延迟确认，失败时尝试进入 REC。只保留一个主程序，无法自动恢复旧版本。引导或 REC 损坏需要 USB。
- **实测范围**　LAB4 到 LAB5 已验证无卡 HTTPS 下载、验签、写入和重启。V19 的新版分区、手机表单配网及异常断电恢复尚需实机复测。

**V18.0.0** 新增[打印终端和涂鸦画廊](#打印终端与画廊)。经典蓝牙音箱输出仍为实验功能，尚未进行真机配对测试。将音箱置于配对模式，打开“设置 → 蓝牙音箱 → 开启并搜索”，选择设备试听。无音箱时仍可使用原板输出。“设置 → 关于”列出项目来源和许可。

1. 备份原程序和重要数据。用 USB 数据线连接电脑，关闭串口监视器。在桌面 Chrome 或 Edge 打开 [Web Serial 刷写器](https://spf-i.ckar.fly/#install)。
2. 已有兼容 SPF-I（含旧名 SPE-I） 选「升级现有 SPF-I」。首次安装选「首次安装或重置」。连接后核对板型，再确认写入。不要用于加密或启用安全启动的设备。
3. 迁移会改写引导、分区表、应用和 REC，保留 NVS。V19 匹配时只更新应用。首次安装写入合并镜像，覆盖原程序、PIN、校准和板上进度。**V10 请先升级、插回原卡、逐本打开并检查进度，再考虑重置。**
4. 主菜单 → 设置 → 背光与绿调，可独立选择五档亮度和绿调，自动保存。默认亮度 5、绿调 1，左下角恢复默认。侧看偏白时可试亮度 3、绿调 4。
5. 首次使用按提示点四角和中心。短按 BOOT 重新校准。运行中按住约 2 秒松开，循环切换方向、反色和红蓝顺序。
6. 白屏或错行时，等上电 3 秒后按住 BOOT 约 5 秒再松开。每次切换一档，板载红灯闪烁次数对应 1 自动、2 ILI9341、3 ST7789、4 ILI9341V 兼容、5 原生横屏。选择会保存并重置颜色和方向组合，画面正确后按提示校准。不要按住 BOOT 通电。

自动模式读取 0x04 和 0xD3，并用显存回读判断行宽。ILI9341V 可能与 ILI9341 共用 ID，先试标准配置，备用配置保留面板默认电压和伽马。无回读时默认标准横屏。仅适用于相同 SPI 接线与 XPT2046 电阻触摸板，不适用于电容触摸版。

离线安装可下载 [合并镜像](https://spf-i.ckar.fly/firmware/spf-i-v19.bin) 并比对 [SHA256SUMS](https://spf-i.ckar.fly/firmware/SHA256SUMS)。以下为 esptool 4.x 的完整安装命令，替换串口后使用。它会覆盖设备设置。

```sh
esptool.py --chip esp32 --port COM3 --baud 460800 write_flash 0x0 spf-i-v19.bin
```

## 操作

- 左右划切换来电和暴雨动画，播放中单击进入拍照模式，停留在当前场景，保留波纹、眨眼或逆雨和闪烁光标。再点继续，双击重播。上划打开菜单，轻点右下角返回上一级。在「动画档案」打开「持续模式」后，选中的动画会循环播放，重启后保留设置。播放时长按约 0.85 秒回到动画档案，轻点右下角回主菜单。待机点礼帽、点人物或连续轻点会触发不同动作。
- 需要稳定拍摄时关闭设置中的随机事件。「工具 → 神秘术监测」由环境光传感器驱动，供道具展示。
- 收件箱读取卡根目录和 `/Books` 下共最多 96 个 TXT。推荐 UTF-8，也支持 GB2312 和带 BOM 的 UTF-16，字库以简体中文为主。左右翻页，点中间调字号、跳页或加书签。
- 阅读位置、书签、每本书的字号和最近打开记录保存在卡上 `/SPF-I/`，旧卡沿用 `/SPE-I/`。按路径、大小和文件开头匹配；备份时保留原路径和记录目录。两份记录轮流写入，校验失败时回退至上次可读的记录。断电后再插拔卡。
- 四位 PIN 只保护本机入口，卡内文件和进度未加密。三分钟无操作退出收件箱。
- 白屏、触摸异常或串口无法连接，请先看 [常见问题](https://spf-i.ckar.fly/#faq)。反馈时提供板型、端口类型、屏幕现象和版本，请勿上传 PIN、个人文件或设备备份。

## 打印终端与画廊

从主菜单进入「工具 → 打印终端」。开机动画、拍照模式和收件箱保留。绘图和保存不需要打印机。

- **打印**　进入「打印机设置」，按蓝牙名称和地址选中设备，先做不走纸的配对测试。帮帮机 D1 使用经典蓝牙 SPP，已实测出纸。其他 384 / 576 点 SPP 设备仅提供实验配置，BLE 专用机型暂不支持。切换到蓝牙音箱前先重启。
- **票据**　通讯记录用附近 Wi-Fi 的信道和信号强度生成曲线，纪念凭条根据可发现的经典蓝牙设备绘制星图。暴雨预警是道具动画主题票。票上不印附近设备名称或地址。文本打印可从收件箱打开 TXT，打印当前页。
- **手机投稿**　选择票种后点「手机投稿」，连接屏幕上的临时热点，在手机浏览器打开 \`http://192.168.4.1\`。可填访客名或发送短文，在 CYD 上确认出纸。时间取自手机，以 UTC 显示。未校时显示运行时间。
- **签名与绘画**　可在确认页签名。涂鸦打印提供 304 × 640 画布、四档网点、橡皮和逐笔撤销。点当前选中的铅笔或橡皮可调大小。压感取决于电阻屏接触读数，实际手感因设备而异。
- **保存与导出**　点「完成」后可保存到 8 个机内画位，或导出 1 位 BMP 到 TF 卡的 \`/SKETCH/\`。打开画廊作品后可继续编辑或重印。退出前请保存，整片擦除前先导出作品。票据签名不会保存到画廊。

## 从源码构建

使用 PlatformIO Core 6、Python 3.11+ 和 Node.js 22。仓库含必需的点阵、声音及字库资源，编译不依赖系统中文字体。请从仓库根目录执行。

```sh
pio run -d firmware
pio run -d rescue
python tools/release.py
npm ci --ignore-scripts
npm run build
python -m http.server 8080 --directory site
```

运行 release.py 需要 Python 3.11 和 Node.js 22。脚本校验 release 目录中的已签名发布产物并生成合并镜像，不会自动发布本机新编译的程序。详见 [发布流程](RELEASE.md)。浏览器打开 http://localhost:8080 。安装 Chrome 后执行 `npm test` 检查页面、分享图尺寸并模拟串口分支。需要重新绘制分享图时，在安装微软雅黑和 Chrome 的 Windows 上运行 `node tools/cover.mjs`。模拟测试不能代替实板测试。

| 路径 | 内容 |
| --- | --- |
| firmware/src | 设备程序、手势、阅读器与像素待机 |
| firmware/*.bin | 编译输入资源，不能直接烧录 |
| firmware/*.py、tools/encode.py | 点阵、字体和音频生成脚本。重新生成需要 Pillow、NumPy、SciPy 及对应 Windows 字体 |
| tools/app.js | 串口授权、芯片容量检查、分区比对、固件校验和写入 |
| site | 静态落地页与站点元数据。生成的 app.js 和部署镜像不进 Git |

## Cloudflare Pages

Cloudflare Pages 直接连接 GitHub 仓库，生产分支为 `main`。以仓库根目录为构建目录，执行 `bash tools/pages.sh`，输出目录为 `site`。使用 Node.js 22 和 Python 3.11，保留 Pages 的 npm 自动安装。脚本验证离线签名的固件，生成合并镜像、校验清单和网页刷写器。绑定自有域名后，在 Pages 生产环境设置 SITE_URL（例如 https://example.org）并重新部署，即可同步 canonical、分享卡片、结构化数据和站点地图。README 和 GitHub About 链接需另行更新。

## A4 自印贴纸

[下载键盘与铭牌 PDF](site/print/SPF-I_A4.pdf) · A4 单面六套。按实际大小 100% 打印，关闭“适合页面”，确认校准线为 50 mm。每套含 88 × 54 mm 键盘和 29 × 7 mm 铭牌。按裁切标记剪下后先干放对位。

## 授权与署名

原作者 **Zhuym07 / CkarFly** · [原项目](https://github.com/Zhuym07/spf-i-cyd)

原创代码采用 [GPL-3.0-only](LICENSE) 及 [第 7 条 (b)(c) 附加条款](TERMS.md)。分发时保留原作者和来源，明确标识修改版。A4 中可授权的原创设计采用 [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/deed.zh-hans)。其他贴纸和模型不随仓库发布。角色像素图、标志、字体及第三方组件的权利边界见 [NOTICE.md](NOTICE.md)。
