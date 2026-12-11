#include <Adafruit_MLX90640.h>
#include <Adafruit_ST7789.h>
#include <SPI.h>
#include <Wire.h>
#include <algorithm>
#include <cmath>
constexpr int thermalSda = 9;
constexpr int thermalScl = 8;
constexpr int screenWidth = 320;
constexpr int screenHeight = 240;
constexpr int lcdCs = 23;
constexpr int lcdDc = 24;
constexpr int backlight = 25;
constexpr int columns = 32;
constexpr int rows = 24;
constexpr int scale = 8;
constexpr int width = columns * scale;
constexpr int height = rows * scale;
constexpr int left = (screenWidth - width) / 2;
constexpr int top = (screenHeight - height) / 2;
constexpr int scaleBarY = top + height + 2;
constexpr float colorMinC = -40.0f;
constexpr float colorMaxC = 300.0f;

static Adafruit_MLX90640 sensor;
static Adafruit_ST7789 lcd(&SPI, lcdCs, lcdDc, -1);
static float temperatures[rows * columns];
static uint16_t strip[width * scale];
static bool ready;
enum class RangeMode { Auto, Locked, Full };
static RangeMode mode = RangeMode::Auto;
static float low = colorMinC, high = colorMaxC;
static float history[rows * columns];
static float sorted[rows * columns];
static uint16_t palette[256];
static int intensity[rows * columns];
static bool firstAuto = true;

static uint16_t thermalColor(float fraction) {
  static constexpr uint8_t stops[][3] = {
    {16, 0, 64}, {0, 64, 220}, {0, 210, 195}, {255, 220, 30}, {235, 60, 0}, {255, 255, 255}
  };
  const float position = std::clamp(fraction, 0.0f, 1.0f) * 5;
  const int index = std::min(int(position), 4);
  const float blend = position - index;
  const auto channel = [&](int component) {
    return int(stops[index][component] + blend * (stops[index + 1][component] - stops[index][component]));
  };
  return ((channel(0) >> 3) << 11) | ((channel(1) >> 2) << 5) | (channel(2) >> 3);
}

static void showLabel(int yPos, const char *message) {
  lcd.fillRect(0, yPos, screenWidth, 16, ST77XX_BLACK);
  lcd.setCursor(left, yPos);
  lcd.print(message);
}

static bool drawFrame() {
  float minimum = INFINITY, maximum = -INFINITY;
  int count = 0;
  for (int i = 0; i < rows * columns; ++i) {
    const float value = temperatures[i];
    if (!std::isfinite(value)) {
      history[i] = NAN;
      continue;
    }
    minimum = std::min(minimum, value);
    maximum = std::max(maximum, value);
    // Follow moving edges immediately; average small frame-to-frame fluctuations.
    if (std::isfinite(history[i]) && std::fabs(value - history[i]) < 2.0f) {
      history[i] += 0.5f * (value - history[i]);
    } else history[i] = value;
    sorted[count++] = history[i];
  }
  if (!count) return false;
  if (mode == RangeMode::Auto) {
    std::sort(sorted, sorted + count);
    const int trim = count / 50;
    const float lower = std::clamp(sorted[trim], colorMinC, colorMaxC);
    const float upper = std::clamp(sorted[count - 1 - trim], colorMinC, colorMaxC);
    const float span = std::clamp(upper - lower + 4.0f, 12.0f, colorMaxC - colorMinC);
    const float target = std::clamp((lower + upper - span) * 0.5f, colorMinC, colorMaxC - span);
    const float gain = firstAuto ? 1.0f : 0.18f;
    low += gain * (target - low);
    high += gain * (target + span - high);
    firstAuto = false;
  }

  for (int i = 0; i < rows * columns; ++i) {
    intensity[i] = std::isfinite(history[i]) ?
        int(255 * std::clamp((history[i] - low) / (high - low), 0.0f, 1.0f) + 0.5f) : -1;
  }
  // Interpolate palette indices in two directions; keep the temperature readouts raw.
  for (int row = 0; row < rows; ++row) {
    const int nextRow = std::min(row + 1, rows - 1);
    for (int column = 0; column < columns; ++column) {
      const int next = std::min(column + 1, columns - 1);
      const int a = intensity[row * columns + column], b = intensity[row * columns + next];
      const int c = intensity[nextRow * columns + column], d = intensity[nextRow * columns + next];
      for (int y = 0; y < scale; ++y) {
        uint16_t *line = strip + y * width + column * scale;
        if (std::min({a, b, c, d}) < 0) {
          std::fill_n(line, scale, a < 0 ? 0 : palette[a]);
          continue;
        }
        const int left = a * (scale - y) + c * y;
        const int right = b * (scale - y) + d * y;
        for (int x = 0; x < scale; ++x) {
          line[x] = palette[(left * (scale - x) + right * x) / (scale * scale)];
        }
      }
    }
    const int yPos = top + row * scale;
    lcd.drawRGBBitmap(left, yPos, strip, width, scale);
  }
  char text[64];
  snprintf(text, sizeof(text), "MIN %.1f C     MAX %.1f C", minimum, maximum);
  showLabel(4, text);
  const char *name = mode == RangeMode::Auto ? "AUTO" : mode == RangeMode::Locked ? "LOCK" : "FULL";
  snprintf(text, sizeof(text), "%s %.1f to %.1f C", name, low, high);
  showLabel(scaleBarY + 10, text);
  return true;
}

void setup() {
  Serial.begin(115200);
  for (int pin : {lcdCs, 1, 10}) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }
  pinMode(backlight, OUTPUT);
  digitalWrite(backlight, LOW);
  SPI.begin(6, 2, 7, -1);
  lcd.init(240, 320);
  lcd.setSPISpeed(20000000);
  lcd.setRotation(1);
  lcd.invertDisplay(false);
  lcd.fillScreen(ST77XX_BLACK);
  lcd.setTextSize(1);
  lcd.setTextColor(ST77XX_WHITE);
  showLabel(4, "Starting MLX90640...");
  digitalWrite(backlight, HIGH);
  if (!Wire.begin(thermalSda, thermalScl, 400000)
      || !sensor.begin(MLX90640_I2CADDR_DEFAULT, &Wire)) {
    showLabel(4, "Check 0x33: SDA9 / SCL8");
    Serial.println("MLX90640 init failed. Check CN1 wiring, then reset.");
    return;
  }
  sensor.setMode(MLX90640_CHESS);
  sensor.setRefreshRate(MLX90640_8_HZ);
  std::fill_n(history, rows * columns, NAN);
  for (int i = 0; i < 256; ++i) palette[i] = thermalColor(i / 255.0f);
  for (int column = 0; column < width; ++column) strip[column] = thermalColor(float(column) / (width - 1));
  for (int line = 1; line < scale; ++line) std::copy_n(strip, width, strip + line * width);
  lcd.drawRGBBitmap(left, scaleBarY, strip, width, scale);
  Serial.println("MLX90640 ready on SDA9/SCL8. 32x24 thermal image, 8x scale.");
  Serial.println("Range: a=auto, l=lock current limits, f=full -40..300 C.");
  ready = true;
}

void loop() {
  if (!ready) {
    delay(500);
    return;
  }
  while (Serial.available()) {
    switch (Serial.read()) {
      case 'a': firstAuto = mode != RangeMode::Auto; mode = RangeMode::Auto; break;
      case 'l': mode = RangeMode::Locked; break;
      case 'f': mode = RangeMode::Full; low = colorMinC; high = colorMaxC; break;
    }
  }
  std::fill_n(temperatures, rows * columns, NAN);
  const int status = sensor.getFrame(temperatures);
  if (status != 0 || !drawFrame()) {
    showLabel(4, "Frame error - retrying");
    Serial.printf("Thermal frame failed (sensor status %d).\n", status);
    delay(250);
  }
}
