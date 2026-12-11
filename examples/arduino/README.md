# NM-CYD-C5 Arduino Examples

English | [中文](README_zh.md)

Install **esp32 by Espressif Systems** from the [Espressif board index](https://espressif.github.io/arduino-esp32/package_esp32_index.json). The examples use **ESP32C5 Dev Module** and were prepared with Arduino-ESP32 **4.0.0**. Select **Flash Size → 16MB**. For the ESP32-C5 native USB port, use **USB CDC On Boot → Enabled**. For the USB-to-UART download port, use **USB CDC On Boot → Disabled**. Open the serial monitor at **115200 baud** on the corresponding port.

Open the sketch with Arduino IDE and keep its same-named directory intact. Install the listed libraries from Library Manager and accept their dependencies.

| Sketch | Libraries | What to check |
| --- | --- | --- |
| [TouchLVGL](TouchLVGL/TouchLVGL.ino) | lvgl 9.4.0, Adafruit ST7735 and ST7789 Library 1.11.0, XPT2046_Touchscreen 1.4 | Tap and release each of the four red dots. Tap the button and check the counter. Reset to check that the calibration persists. Send `c` to recalibrate. Keep `build_opt.h` with the sketch. |
| [MLX90640Thermal](MLX90640Thermal/MLX90640Thermal.ino) | Adafruit MLX90640 1.1.2, Adafruit ST7735 and ST7789 Library 1.11.0 | Connect the sensor to CN1. Move your hand into the field of view and check the 256×192 thermal image and min/max temperatures. Send `a` for automatic scaling, `l` to lock the current range, or `f` for −40 to 300 °C. |
| [AHT20Sensor](AHT20Sensor/AHT20Sensor.ino) | Adafruit ST7735 and ST7789 Library 1.11.0, Arduino Wire | See CRC-checked temperature and humidity on the LCD and serial monitor about every 2 seconds. If U28 is absent, the screen prompts you to check CN1 and the sketch retries. |
| [WS2812Demo](WS2812Demo/WS2812Demo.ino) | lvgl 9.4.0, Adafruit ST7735 and ST7789 Library 1.11.0, XPT2046_Touchscreen 1.4 | Calibrate the touchscreen if prompted. Tap a color or Off to control the onboard LED on GPIO27. Send `t` to cycle, `0` to turn it off, or `c` to recalibrate. |

All display examples use the stock Adafruit ST7789 driver and also use Adafruit GFX Library 2.0.0 and Adafruit BusIO 1.17.4. Library Manager may install Adafruit seesaw Library and SD as declared dependencies.

AHT20 and WS2812 always log to UART0 through the CH340. With USB CDC On Boot enabled, native USB also supports logging and commands.

## C5 pinout

| CN1 pin | Signal |
| --- | --- |
| 1 | 3.3 V |
| 2 | SDA / GPIO9 |
| 3 | SCL / GPIO8 |
| 4 | GND |

MLX90640 uses address `0x33` at 400 kHz. AHT20 uses address `0x38` at 100 kHz in its sketch. CN1 is shared with onboard AHT20 U28. If U28 is populated, use it for the AHT20 example so the bus has only one device at `0x38`.

The ST7789 and XPT2046 share SPI (SCK GPIO6, MISO GPIO2, MOSI GPIO7). LCD CS is GPIO23 and DC is GPIO24. LCD reset is tied to the board reset. The active-high backlight is GPIO25. Touch CS is GPIO1 and the sketch polls the controller. SD CS is GPIO10 and stays high in all display examples. [C5 v1.0 schematic](../../Documention/2-sch/SCH_NM-CYD-C5-v1.0.pdf)

## Arduino CLI

From the repository root, replace `TouchLVGL` with the sketch directory to compile.

```sh
arduino-cli compile --fqbn esp32:esp32:esp32c5:FlashSize=16M,CDCOnBoot=cdc examples/arduino/TouchLVGL
```

The AHT20 and MLX90640 examples were adapted from the [NM-CYD-S31 Arduino examples](https://gitee.com/Rockbase-iot/NM-CYD-S31/tree/master/examples/arduino). [MIT license](LICENSE)
