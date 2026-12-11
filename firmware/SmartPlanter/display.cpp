// display.cpp — LED 點陣顯示
//
// 使用 UNO R4 WiFi 內建的 12 × 8 LED 點陣顯示土壤濕度與系統狀態：
//
//   第 0 列、最右邊一點：Wi-Fi 已連線時亮起
//   第 1–5 列：目前濕度（3 × 5 字型），例如「45%」；100% 顯示「100」；
//              感測器異常時顯示「--」
//   第 7 列：狀態指示
//     左側 3 點：水泵運轉中
//     中間 3 點：風扇運轉中
//     右側 3 點：低水位（閃爍）
//
// 每次呼叫都先組出畫面，只有畫面和上次不同時才更新點陣。
#include "config.h"
#include "interfaces.h"
#include <Arduino_LED_Matrix.h>
#include <string.h>

static ArduinoLEDMatrix matrix;

constexpr uint8_t ROWS = 8;
constexpr uint8_t COLS = 12;
static uint8_t frame[ROWS][COLS];
static uint8_t shown[ROWS][COLS];

// 3 × 5 字型：每個字 5 列，每列用 3 個位元表示（最高位元在左）
static const uint8_t DIGITS[10][5] = {
  {0b111, 0b101, 0b101, 0b101, 0b111},   // 0
  {0b010, 0b110, 0b010, 0b010, 0b111},   // 1
  {0b111, 0b001, 0b111, 0b100, 0b111},   // 2
  {0b111, 0b001, 0b111, 0b001, 0b111},   // 3
  {0b101, 0b101, 0b111, 0b001, 0b001},   // 4
  {0b111, 0b100, 0b111, 0b001, 0b111},   // 5
  {0b111, 0b100, 0b111, 0b101, 0b111},   // 6
  {0b111, 0b001, 0b010, 0b010, 0b010},   // 7
  {0b111, 0b101, 0b111, 0b101, 0b111},   // 8
  {0b111, 0b101, 0b111, 0b001, 0b111},   // 9
};
static const uint8_t PERCENT[5] = {0b100, 0b001, 0b010, 0b100, 0b001};   // 左上點、斜線、右下點
static const uint8_t DASH[5]    = {0b000, 0b000, 0b111, 0b000, 0b000};

// 在第 1–5 列、從第 col 欄開始畫一個 3 × 5 的字
static void drawGlyph(const uint8_t glyph[5], uint8_t col) {
  for (uint8_t r = 0; r < 5; ++r) {
    for (uint8_t c = 0; c < 3; ++c) {
      frame[1 + r][col + c] = (glyph[r] >> (2 - c)) & 1;
    }
  }
}

// 在第 7 列點亮從 col 開始的 3 個點
static void drawIndicator(uint8_t col) {
  for (uint8_t c = 0; c < 3; ++c) {
    frame[7][col + c] = 1;
  }
}

static void drawMoisture(int moisture) {
  if (moisture < 0 || moisture > 100) {
    drawGlyph(DASH, 0);
    drawGlyph(DASH, 4);
    return;
  }
  if (moisture == 100) {
    drawGlyph(DIGITS[1], 0);
    drawGlyph(DIGITS[0], 4);
    drawGlyph(DIGITS[0], 8);
    return;
  }
  if (moisture >= 10) {
    drawGlyph(DIGITS[moisture / 10], 0);
  }
  drawGlyph(DIGITS[moisture % 10], 4);
  drawGlyph(PERCENT, 8);
}

void displayInit() {
  matrix.begin();
  memset(shown, 0xFF, sizeof(shown));   // 保證第一次一定會繪製
}

void displayUpdate(int moisture, bool lowWater) {
  memset(frame, 0, sizeof(frame));

  drawMoisture(moisture);

  if (wifiIsConnected()) frame[0][COLS - 1] = 1;
  if (isPumpOn()) drawIndicator(0);
  if (isFanOn())  drawIndicator(4);
  if (lowWater && (millis() / BEEP_HALF_MS) % 2 == 0) drawIndicator(9);

  if (memcmp(frame, shown, sizeof(frame)) != 0) {
    memcpy(shown, frame, sizeof(frame));
    matrix.renderBitmap(frame, ROWS, COLS);
  }
}
