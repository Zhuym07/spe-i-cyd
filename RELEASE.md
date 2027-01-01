# V19 固件维护

## 在 GitHub 发版

1. 把功能代码合并到 main，保留当前版本号。打开 [Sign and release SPF-I](https://github.com/Zhuym07/spf-i-cyd/actions/workflows/firmware-release.yml)，点击 Run workflow，分支选 main。
2. 默认的 `verify` 仅签署随机挑战并用 V19 公钥验证，不写仓库、不发版。正式发布请选择 `publish`，填写比当前版本高的版本号，如 `19.0.1`，不带 v。此流程只适用于主程序更新，分区、引导、REC 或信任根变更需另行迁移。
3. 提交后在运行页点击 Review deployments，核对提交、签名任务和固件摘要后批准 `firmware-signing`。校验模式不生成固件摘要。只批准自己主动启动且核对过的任务。
4. 正式发布会更新版本号和签名包，推送 main，创建 GitHub Release 并等待 Pages 返回相同的更新包。如果线上检查超时，先看已生成的提交、Release 和 Pages 状态，不要盲目重复发布。

签名使用受保护环境中的 `SPF_OTA_PRIVATE_KEY`。只有签名步骤读取它，编译和发布任务拿不到私钥。环境只接受 main，指定 Zhuym07 审批，禁用管理员绕过。请保留独立的加密备份，GitHub Secrets 不提供密钥取回功能。切勿将密钥写进仓库、日志、构建产物或 Pages。若需更换公钥，须同步调整签名工作流中的校验公钥并迁移设备。

## 本地维护与离线签名

正式站只发布 release 中已经签名和校验的版本。Pages 无需访问私钥。设备使用 https://spe-i-cyd-gitcheck.pages.dev/firmware/SPFI.UPD 作为主源，主源失败时从 https://spf-i.zer0code.cn/firmware/SPFI.UPD 重新下载并验签。每次发布须核对两站文件与 release/SPFI.UPD 一致。变更域名、证书根或签名公钥需要考虑旧 REC 的兼容性。

1. 使用 ESP-IDF v5.4.1 的已激活环境在 boot 目录运行 `idf.py set-target esp32` 和 `idf.py bootloader`。仅在更新引导时复制 build/bootloader/bootloader.bin 到 release。勿用 PlatformIO 默认引导替换。
2. 在项目根目录执行 `pio run -d firmware` 和 `pio run -d rescue`。不要直接 pio upload。检查两份 partitions.bin 一致，复制 firmware/.pio/build/cyd/partitions.bin 和 rescue/.pio/build/cyd/firmware.bin 到 release/partitions.bin、release/recovery.bin。boot_app0.bin 来自 Arduino-ESP32 2.0.17 tools/partitions。布局按 4 MiB 的经典 ESP32 设计。
3. 版本序号由主版本 × 10000 + 次版本 × 100 + 修订号组成。同步更新 about.h、tools/sign.mjs、tools/release.py 和网页。将 SPF_SIGNING_KEY 设为仓库外的私钥绝对路径，执行 `node tools/sign.mjs sign`。自建分支要先移走 release/public.pem，然后在自己的环境用 `node tools/sign.mjs init` 创建新密钥并重新构建和安装 REC。不可将密钥放入公开目录或提交到仓库。
4. `python tools/release.py` 验证 P-256 签名、签名头中的 SHA-256、镜像和分区尺寸。运行 `npm ci --ignore-scripts`、`npm run build`、`npm test`。交付前检查设备重启和数据保留。网页不使用未签名的本地构建覆盖已签名包。

| 范围（末地址不含） | 用途 |
| --- | --- |
| 0x9000–0xe000 | 迁移时跳过的 NVS |
| 0xe000–0x10000 | OTA 启动元数据 |
| 0x10000–0x2b0000 | 主程序 |
| 0x2b0000–0x3b8000 | REC |
| 0x3b8000–0x3f0000 | 8 个画位和 1 个换写页 |
| 0x3f0000–0x400000 | 诊断分区 |

启动计数使用 RTC 慢内存末尾 16 字节，断电可能清零。应用至少绘制三帧并运行约十秒再确认。签名验证适用于 REC 安装的更新，不代表启用了芯片安全启动。USB 全量写入应使用可信来源。
