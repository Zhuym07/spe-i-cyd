# 授权与来源

Copyright © 2026 Zhuym07 / CkarFly · [SPF-I 原项目](https://github.com/Zhuym07/spf-i-cyd)

## 固件和网页

原创程序代码采用 [GPL-3.0-only](LICENSE)。自 V18 Beta 起，原作者有权授权的相应代码还适用 [第 7 条 (b)(c) 附加条款](TERMS.md)。允许依许可修改和再分发。在法律允许的范围内不提供担保。源代码和构建步骤见 [README](README.md)。

## 印刷与模型

公开印刷件仅有 [SPF-I A4 键盘和铭牌](site/print/SPF-I_A4.pdf)。作者对其中有权授权的原创排版和图形采用 [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/deed.zh-hans)。分享时请注明 Zhuym07 / CkarFly、项目链接和许可，标明修改，限非商业使用，改编后分享须沿用相同或兼容许可。可自行打印。原作名称、标志和其他第三方元素不在此授权范围。

其他贴纸、分层印刷源稿、实体模型及打印工程不随仓库发布。另行发布的模型以相应下载包内的许可为准。

## 美术与依赖

本项目为《重返未来：1999》非官方同人作品。原作角色、名称和标志归各自权利人。运行和预览所需的角色像素图、插画、展示图、图标与声音不作为独立素材包开放授权。个人 Logo 保留权利。公开可读不代表取得独立提取、改作或商用素材的许可。上述说明不削减 GPL 对程序代码或依法适用的权限。发布衍生作品前请确认相应权利，必要时替换资源。

- reader.bin 由 Noto Sans SC 制作，遵循 SIL Open Font License 1.1。见 firmware/FONT_LICENSE.txt。未包含 Windows 字体文件。
- Web installer uses @espressif/esptool-js (Apache-2.0), esp-flasher-stub (Apache-2.0 or MIT), pako and atob-lite. Production license copies are emitted by tools/licenses.mjs.
- ESP32 firmware builds against Arduino-ESP32 and ESP-IDF via PlatformIO. These components retain their own licenses. See https://github.com/espressif/arduino-esp32 and https://github.com/espressif/esp-idf .

## V18 打印终端

固件内嵌票面图案与像素素材。原作标志、名称及其他第三方元素的权利归各自权利人所有，不因程序代码许可而转授。喵喵机与帮帮机名称仅用于说明设备兼容性。
协议与机型差异参考 [paperang-p2-lib](https://github.com/mdj2812/paperang-p2-lib)、[paperang-cli](https://github.com/wyrtensi/paperang-cli) 和 [paperang-d1](https://github.com/QSMX816/paperang-d1)。

## V19 recovery

The bootloader uses ESP-IDF 5.4.1 under Apache-2.0. See [boot/LICENSE-IDF](boot/LICENSE-IDF) and the SPDX notices. The SPF-I boot override adds GPIO0 recovery selection and RTC startup tracking. Recovery includes public TLS trust certificates and an update verification public key.

## Menu lettering

The large menu lettering uses rasterized glyphs from [Fusion Pixel Font](https://github.com/TakWolf/fusion-pixel-font/releases/tag/2026.11.10), 12px monospaced Simplified Chinese, Copyright (c) 2022 TakWolf. See [SIL OFL 1.1 and upstream notices](firmware/FUSION-OFL.txt). Rebuild with `python tools/menu_art.py path/to/fusion-pixel-font-12px-monospaced-ttf-v2026.11.10.zip` and Pillow.

## Optional card font
SPF-I Pocket 16 (site/fonts/Unicode.bin) repacks the [GNU Unifont 16.0.04 combined bitmap release](https://unifoundry.com/pub/unifont/unifont-16.0.04/font-builds/unifont_all-16.0.04.hex.gz) into indexed cells with centered narrow non-ASCII glyphs. See [authors and SIL OFL 1.1](site/fonts/OFL.txt), also embedded in the file. Source SHA-256: 20e8b505f602488697979eefc69857f7f6106bceab702f5ac559f4f84e0e7494.
