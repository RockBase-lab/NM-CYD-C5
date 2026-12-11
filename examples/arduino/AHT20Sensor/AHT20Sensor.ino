#include <stdarg.h>
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_ST7789.h>
#include <SPI.h>


constexpr int sdaPin = 9;
constexpr int sclPin = 8;
constexpr uint8_t sensorAddress = 0x38;
constexpr uint8_t calibratedBit = 0x08;
constexpr uint8_t busyBit = 0x80;
static bool sensorReady = false;

static void consoleLog(const char *format, ...) {
  char line[128];
  va_list args;
  va_start(args, format);
  vsnprintf(line, sizeof(line), format, args);
  va_end(args);
  Serial0.println(line);
#if ARDUINO_USB_CDC_ON_BOOT
  if (Serial) Serial.println(line);
#endif
}

static Adafruit_ST7789 lcd(&SPI, 23, 24, -1);

static void showStatus(const char *line1, const char *line2) {
  lcd.fillRect(0, 58, 320, 146, ST77XX_BLACK);
  lcd.setTextColor(ST77XX_WHITE);
  lcd.setTextSize(2);
  lcd.setCursor(16, 90);
  lcd.println(line1);
  lcd.setCursor(16, 120);
  lcd.println(line2);
}

static void showMeasurement(float temperature, float humidity) {
  lcd.fillRect(0, 58, 320, 146, ST77XX_BLACK);
  lcd.setTextSize(2);
  lcd.setTextColor(ST77XX_CYAN);
  lcd.setCursor(16, 64);
  lcd.print("Temperature");
  lcd.setTextSize(3);
  lcd.setCursor(16, 89);
  lcd.print(temperature, 2);
  lcd.print(" C");
  lcd.setTextSize(2);
  lcd.setTextColor(ST77XX_GREEN);
  lcd.setCursor(16, 132);
  lcd.print("Relative humidity");
  lcd.setTextSize(3);
  lcd.setCursor(16, 157);
  lcd.print(humidity, 2);
  lcd.print(" %");
}

static bool sendCommand(uint8_t command, uint8_t first, uint8_t second) {
  Wire.beginTransmission(sensorAddress);
  Wire.write(command);
  Wire.write(first);
  Wire.write(second);
  return Wire.endTransmission() == 0;
}

static bool readStatus(uint8_t &status) {
  if (Wire.requestFrom(uint8_t(sensorAddress), size_t(1)) != 1) return false;
  status = Wire.read();
  return true;
}

static bool initializeSensor() {
  uint8_t status;
  if (!Wire.begin(sdaPin, sclPin, 100000) || !readStatus(status)) return false;
  if (status & calibratedBit) return true;
  if (!sendCommand(0xBE, 0x08, 0x00)) return false;
  delay(20);
  return readStatus(status) && (status & calibratedBit);
}

static uint8_t frameCrc(const uint8_t *data, size_t count) {
  uint8_t crc = 0xFF;
  for (size_t index = 0; index < count; ++index) {
    crc ^= data[index];
    for (unsigned bit = 0; bit < 8; ++bit) {
      crc = (crc & 0x80) ? (crc << 1) ^ 0x31 : crc << 1;
    }
  }
  return crc;
}

static bool readMeasurement() {
  if (!sendCommand(0xAC, 0x33, 0x00)) return false;
  delay(80);

  uint8_t status;
  const uint32_t waitStart = millis();
  do {
    if (!readStatus(status)) return false;
    if (!(status & busyBit)) break;
    delay(5);
  } while (millis() - waitStart < 100);
  if (status & busyBit) return false;

  uint8_t frame[7];
  if (Wire.requestFrom(uint8_t(sensorAddress), sizeof(frame)) != sizeof(frame)
      || Wire.readBytes(frame, sizeof(frame)) != sizeof(frame)
      || (frame[0] & (busyBit | calibratedBit)) != calibratedBit) return false;
  if (frameCrc(frame, sizeof(frame) - 1) != frame[6]) {
    consoleLog("AHT20 CRC mismatch.");
    return false;
  }

  const uint32_t humidityRaw = (uint32_t(frame[1]) << 12) | (uint32_t(frame[2]) << 4) | (frame[3] >> 4);
  const uint32_t temperatureRaw = (uint32_t(frame[3] & 0x0F) << 16) | (uint32_t(frame[4]) << 8) | frame[5];
  const float humidity = humidityRaw * (100.0f / 1048576.0f);
  const float temperature = temperatureRaw * (200.0f / 1048576.0f) - 50.0f;
  showMeasurement(temperature, humidity);
  consoleLog("Temperature: %.2f C | Relative humidity: %.2f %%", temperature, humidity);
  return true;
}

void setup() {
  Serial0.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.begin(115200);
  Serial.setTxTimeoutMs(10);
#endif
  consoleLog("NM-CYD-C5 AHT20 starting (0x38, SDA9/SCL8)");
  for (int pin : {23, 1, 10}) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }
  pinMode(25, OUTPUT);
  digitalWrite(25, LOW);
  SPI.begin(6, 2, 7, -1);
  lcd.init(240, 320);
  lcd.setSPISpeed(20000000);
  lcd.setRotation(1);
  lcd.invertDisplay(false);
  lcd.fillScreen(ST77XX_BLACK);
  lcd.setTextColor(ST77XX_WHITE);
  lcd.setTextSize(2);
  lcd.setCursor(16, 16);
  lcd.print("NM-CYD-C5 | AHT20");
  lcd.drawFastHLine(16, 44, 288, ST77XX_WHITE);
  showStatus("Starting AHT20...", "I2C 0x38");
  digitalWrite(25, HIGH);
  delay(100);
}

void loop() {
  if (!sensorReady) sensorReady = initializeSensor();
  if (!sensorReady) {
    showStatus("AHT20 not detected", "Check U28 or CN1");
    consoleLog("AHT20 initialization failed. Check U28 or CN1 SDA9/SCL8.");
  } else if (!readMeasurement()) {
    showStatus("AHT20 read failed", "Retrying...");
    consoleLog("Invalid or incomplete AHT20 measurement. Retrying.");
    sensorReady = false;
  }
  delay(2000);
}
