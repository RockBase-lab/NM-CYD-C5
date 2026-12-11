# NM-CYD-C5 Arduino 示例

[English](README.md) | 中文

用 [Espressif 板卡索引](https://espressif.github.io/arduino-esp32/package_esp32_index.json) 安装 **esp32 by Espressif Systems**。示例使用 **ESP32C5 Dev Module** 和 Arduino-ESP32 **4.0.0**，Flash Size 选择 **16MB**。使用 ESP32-C5 原生 USB 口时，选择 **USB CDC On Boot → Enabled**。使用 USB 转 UART 下载口时，选择 **USB CDC On Boot → Disabled**。打开对应端口的串口监视器，波特率设为 **115200**。

在 Arduino IDE 打开对应的 `.ino`，保留同名目录及附带文件。通过库管理器安装下表所列的库及其依赖。

| 示例 | 依赖 | 验收 |
| --- | --- | --- |
| [TouchLVGL](TouchLVGL/TouchLVGL.ino) | lvgl 9.4.0、Adafruit ST7735 and ST7789 Library 1.11.0、XPT2046_Touchscreen 1.4 | 依次按下并松开四个红点。点击按钮检查计数，复位检查校准参数是否保留。发送 `c` 重新校准。保留目录内的 `build_opt.h`。 |
| [MLX90640Thermal](MLX90640Thermal/MLX90640Thermal.ino) | Adafruit MLX90640 1.1.2、Adafruit ST7735 and ST7789 Library 1.11.0 | 将模块接入 CN1。把手移入视场，观察 256×192 热图及最低、最高温度。发送 `a` 自动调整色阶、`l` 锁定当前色阶、`f` 切换至 −40 至 300 °C。 |
| [AHT20Sensor](AHT20Sensor/AHT20Sensor.ino) | Adafruit ST7735 and ST7789 Library 1.11.0、Arduino Wire | LCD 和串口约每 2 秒更新一次经过 CRC 校验的温湿度。检测不到 U28 时，屏幕提示检查 CN1，程序自动重试。 |
| [WS2812Demo](WS2812Demo/WS2812Demo.ino) | lvgl 9.4.0、Adafruit ST7735 and ST7789 Library 1.11.0、XPT2046_Touchscreen 1.4 | 首次使用时按提示完成四点校准。触摸屏可选七种颜色和关灯，驱动 GPIO27 的板载灯。串口命令 `t` 循环、`0` 关灯、`c` 重校。 |

使用屏幕的示例使用 Adafruit 原版 ST7789 驱动，同时使用 Adafruit GFX Library 2.0.0 和 Adafruit BusIO 1.17.4。库管理器可能会按驱动的依赖声明安装 Adafruit seesaw Library 和 SD。

AHT20 和 WS2812 示例始终通过 CH340 对应的 UART0 输出日志。启用 USB CDC On Boot 后，原生 USB 也可查看日志和发送命令。

## C5 接线

| CN1 引脚 | 信号 |
| --- | --- |
| 1 | 3.3 V |
| 2 | SDA / IO9 |
| 3 | SCL / IO8 |
| 4 | GND |

MLX90640 示例使用 `0x33` 和 400 kHz，AHT20 示例使用 `0x38` 和 100 kHz。CN1 与板载 AHT20 U28 共用 I²C。U28 已贴装时直接用板载传感器，避免总线上出现两个 `0x38` 设备。

ST7789 与 XPT2046 共用 SPI（SCK IO6、MISO IO2、MOSI IO7）。屏幕 CS 为 IO23，DC 为 IO24，RST 接开发板复位。IO25 控制背光，高电平点亮。触摸 CS 为 IO1，由程序轮询。使用屏幕的示例均将 SD 卡片选 IO10 保持为高电平。[C5 v1.0 原理图](../../Documention/2-sch/SCH_NM-CYD-C5-v1.0.pdf)

## Arduino CLI

在仓库根目录执行，将 `TouchLVGL` 换成要编译的示例目录。

```sh
arduino-cli compile --fqbn esp32:esp32:esp32c5:FlashSize=16M,CDCOnBoot=cdc examples/arduino/TouchLVGL
```

AHT20 和 MLX90640 程序移植自 [NM-CYD-S31 Arduino 示例](https://gitee.com/Rockbase-iot/NM-CYD-S31/tree/master/examples/arduino)。[MIT 许可证](LICENSE)
