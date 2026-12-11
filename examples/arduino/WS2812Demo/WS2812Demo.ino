#include <stdarg.h>
#include <Adafruit_ST7789.h>
#include <Preferences.h>
#include <SPI.h>
#include <XPT2046_Touchscreen.h>
#include <lvgl.h>

constexpr int width = 320;
constexpr int height = 240;
constexpr int inset = 24;
constexpr int lcdCs = 23;
constexpr int lcdDc = 24;
constexpr int backlight = 25;
constexpr int touchCs = 1;
constexpr int sdCs = 10;

struct Point {
  int x;
  int y;
};

static constexpr Point targets[] = {
  {inset, inset}, {width - 1 - inset, inset},
  {inset, height - 1 - inset}, {width - 1 - inset, height - 1 - inset}
};

static Adafruit_ST7789 lcd(&SPI, lcdCs, lcdDc, -1);
static XPT2046_Touchscreen touch(touchCs);
alignas(4) static uint16_t drawBuffer[width * 20];
static lv_obj_t *message;
static lv_obj_t *marker;
static Point corners[4];
static Point lastPoint;
static unsigned targetIndex;
static bool calibrating;
static bool waitingForRelease;

static int determinant() {
  return (corners[1].x - corners[0].x) * (corners[2].y - corners[0].y) -
         (corners[2].x - corners[0].x) * (corners[1].y - corners[0].y);
}

static Point mapPoint(Point raw) {
  const Point dx{corners[1].x - corners[0].x, corners[1].y - corners[0].y};
  const Point dy{corners[2].x - corners[0].x, corners[2].y - corners[0].y};
  raw.x -= corners[0].x;
  raw.y -= corners[0].y;
  const float scale = 1.0f / determinant();
  const float x = (raw.x * dy.y - raw.y * dy.x) * scale;
  const float y = (dx.x * raw.y - dx.y * raw.x) * scale;
  return {int(lroundf(inset + x * (width - 1 - 2 * inset))),
          int(lroundf(inset + y * (height - 1 - 2 * inset)))};
}

static bool validCalibration() {
  for (const auto &corner : corners) {
    if (corner.x < 0 || corner.x > 4095 || corner.y < 0 || corner.y > 4095) return false;
  }
  if (abs(determinant()) < 1000000) return false;
  const Point check = mapPoint(corners[3]);
  return abs(check.x - targets[3].x) <= 30 && abs(check.y - targets[3].y) <= 30;
}

static void flushDisplay(lv_display_t *display, const lv_area_t *area, uint8_t *pixels) {
  lcd.drawRGBBitmap(area->x1, area->y1, reinterpret_cast<uint16_t *>(pixels),
                    area->x2 - area->x1 + 1, area->y2 - area->y1 + 1);
  lv_display_flush_ready(display);
}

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

struct LedColor {
  const char *name;
  uint32_t rgb;
};

static constexpr LedColor colors[] = {
  {"Red", 0xFF0000}, {"Green", 0x00FF00}, {"Blue", 0x0000FF},
  {"Yellow", 0xFFFF00}, {"Cyan", 0x00FFFF}, {"Magenta", 0xFF00FF},
  {"White", 0xFFFFFF}, {"Off", 0x000000}
};
static lv_obj_t *statusLabel;
static const LedColor *selected = &colors[7];
static bool cycling;
static unsigned nextColor;
static uint32_t lastChange;

static void setColor(const LedColor &color);

static void setColor(const LedColor &color) {
  selected = &color;
  const uint32_t rgb = color.rgb;
  rgbLedWriteOrdered(27, LED_COLOR_ORDER_GRB, ((rgb >> 16) & 0xFF) >> 3,
                     ((rgb >> 8) & 0xFF) >> 3, (rgb & 0xFF) >> 3);
  if (statusLabel) lv_label_set_text_fmt(statusLabel, "LED: %s", color.name);
  consoleLog("LED: %s", color.name);
}

static void selectColor(lv_event_t *event) {
  cycling = false;
  setColor(*static_cast<const LedColor *>(lv_event_get_user_data(event)));
}

static void showDemo() {
  lv_obj_t *screen = lv_screen_active();
  lv_obj_clean(screen);
  lv_obj_t *title = lv_label_create(screen);
  lv_label_set_text(title, "WS2812 | Select a color");
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 16);
  for (unsigned i = 0; i < sizeof(colors) / sizeof(colors[0]); ++i) {
    lv_obj_t *button = lv_button_create(screen);
    lv_obj_set_size(button, 130, 34);
    lv_obj_set_pos(button, 22 + (i % 2) * 146, 43 + (i / 2) * 41);
    const lv_color_t bg = lv_color_hex(i == 7 ? 0x30343B : colors[i].rgb);
    lv_obj_set_style_bg_color(button, bg, 0);
    lv_obj_set_style_text_color(button, lv_color_hex(i == 2 || i == 7 ? 0xFFFFFF : 0x000000), 0);
    lv_obj_t *caption = lv_label_create(button);
    lv_label_set_text(caption, colors[i].name);
    lv_obj_center(caption);
    lv_obj_add_event_cb(button, selectColor, LV_EVENT_CLICKED, const_cast<LedColor *>(&colors[i]));
  }
  statusLabel = lv_label_create(screen);
  lv_label_set_text_fmt(statusLabel, "LED: %s", selected->name);
  lv_obj_align(statusLabel, LV_ALIGN_BOTTOM_MID, 0, -12);
}

static void showTarget() {
  lv_obj_set_pos(marker, targets[targetIndex].x - 8, targets[targetIndex].y - 8);
  lv_label_set_text_fmt(message, "%u/4 Tap and release the red dot", targetIndex + 1);
}

static void startCalibration() {
  statusLabel = nullptr;
  calibrating = true;
  targetIndex = 0;
  waitingForRelease = true;
  lv_obj_t *screen = lv_screen_active();
  lv_obj_clean(screen);
  message = lv_label_create(screen);
  lv_obj_center(message);
  marker = lv_obj_create(screen);
  lv_obj_set_size(marker, 16, 16);
  lv_obj_set_style_radius(marker, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(marker, lv_color_hex(0xEA3333), 0);
  lv_obj_set_style_border_width(marker, 0, 0);
  showTarget();
  consoleLog("Tap and release each red dot.");
}

static void pollCalibration() {
  if (touch.touched()) {
    if (!waitingForRelease) {
      const TS_Point raw = touch.getPoint();
      corners[targetIndex++] = {raw.x, raw.y};
      waitingForRelease = true;
    }
    return;
  }
  waitingForRelease = false;
  if (targetIndex < 4) {
    showTarget();
    return;
  }

  if (!validCalibration()) {
    consoleLog("Calibration failed. Tap the four dots again.");
    startCalibration();
    return;
  }

  Preferences storage;
  const bool saved = storage.begin("c5-touch")
                     && storage.putBytes("corners-v1", corners, sizeof(corners)) == sizeof(corners);
  consoleLog(saved ? "Calibration saved." : "Calibrated. NVS save failed.");
  calibrating = false;
  showDemo();
}

static void readPointer(lv_indev_t *, lv_indev_data_t *data) {
  data->state = LV_INDEV_STATE_RELEASED;
  if (!calibrating && touch.touched()) {
    const TS_Point raw = touch.getPoint();
    const Point point = mapPoint({raw.x, raw.y});
    lastPoint = {constrain(point.x, 0, width - 1), constrain(point.y, 0, height - 1)};
    data->state = LV_INDEV_STATE_PRESSED;
  }
  data->point.x = lastPoint.x;
  data->point.y = lastPoint.y;
}

void setup() {
  Serial0.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.begin(115200);
  Serial.setTxTimeoutMs(10);
#endif
  consoleLog("NM-CYD-C5 WS2812 starting (GPIO27)");
  setColor(colors[7]);
  for (int pin : {lcdCs, touchCs, sdCs}) {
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
  touch.begin(SPI);

  lv_init();
  lv_tick_set_cb(millis);
  lv_display_t *display = lv_display_create(width, height);
  lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
  lv_display_set_buffers(display, drawBuffer, nullptr, sizeof(drawBuffer), LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display, flushDisplay);
  lv_indev_t *pointer = lv_indev_create();
  lv_indev_set_type(pointer, LV_INDEV_TYPE_POINTER);
  lv_indev_set_display(pointer, display);
  lv_indev_set_read_cb(pointer, readPointer);

  Preferences storage;
  const bool loaded = storage.begin("c5-touch", true)
                      && storage.getBytesLength("corners-v1") == sizeof(corners)
                      && storage.getBytes("corners-v1", corners, sizeof(corners)) == sizeof(corners)
                      && validCalibration();
  if (loaded) showDemo();
  else startCalibration();
  lv_refr_now(display);
  digitalWrite(backlight, HIGH);
  consoleLog("Touch a color, or send t=cycle, 0=off, c=calibrate.");
}

static void handleCommand(int command) {
  switch (command) {
    case '0':
      cycling = false;
      setColor(colors[7]);
      break;
    case 't':
      cycling = true;
      nextColor = 0;
      lastChange = millis() - 700;
      break;
    case 'c':
      startCalibration();
      break;
  }
}

void loop() {
  handleCommand(Serial0.read());
#if ARDUINO_USB_CDC_ON_BOOT
  handleCommand(Serial.read());
#endif
  if (cycling && millis() - lastChange >= 700) {
    static constexpr uint8_t sequence[] = {0, 1, 2, 6, 7};
    lastChange = millis();
    setColor(colors[sequence[nextColor]]);
    nextColor = (nextColor + 1) % sizeof(sequence);
  }
  if (calibrating) pollCalibration();
  lv_timer_handler();
  delay(5);
}