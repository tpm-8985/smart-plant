#include "MoistureDisplay.h"
#include <Wire.h>
#include <stdio.h>
#include <string.h>

namespace {
constexpr uint8_t Address = 0x3C;
constexpr uint8_t Width = 128;
constexpr uint8_t Height = 64;
uint8_t screen[Height / 8][Width];

constexpr char Characters[] = "0123456789%- ADEFILMORSTU";
constexpr uint8_t Font[][5] = {
  {0x3E,0x51,0x49,0x45,0x3E}, {0,0x42,0x7F,0x40,0},
  {0x42,0x61,0x51,0x49,0x46}, {0x21,0x41,0x45,0x4B,0x31},
  {0x18,0x14,0x12,0x7F,0x10}, {0x27,0x45,0x45,0x45,0x39},
  {0x3C,0x4A,0x49,0x49,0x30}, {1,0x71,9,5,3},
  {0x36,0x49,0x49,0x49,0x36}, {6,0x49,0x49,0x29,0x1E},
  {0x23,0x13,8,0x64,0x62}, {8,8,8,8,8},
  {0,0,0,0,0}, {0x7E,0x11,0x11,0x11,0x7E}, {0x7F,0x41,0x41,0x22,0x1C},
  {0x7F,0x49,0x49,0x49,0x41}, {0x7F,9,9,9,1}, {0,0x41,0x7F,0x41,0},
  {0x7F,0x40,0x40,0x40,0x40},
  {0x7F,2,0x0C,2,0x7F}, {0x3E,0x41,0x41,0x41,0x3E},
  {0x7F,9,0x19,0x29,0x46}, {0x46,0x49,0x49,0x49,0x31},
  {1,1,0x7F,1,1}, {0x3F,0x40,0x40,0x40,0x3F}
};
static_assert(sizeof(Characters) - 1 == sizeof(Font) / sizeof(Font[0]));

void commands(const uint8_t *bytes, size_t size) {
  Wire.beginTransmission(Address);
  Wire.write(0x00);
  Wire.write(bytes, size);
  Wire.endTransmission();
}

void refresh() {
  for (uint8_t page = 0; page < Height / 8; ++page) {
    const uint8_t position[] = {uint8_t(0xB0 | page), 0x00, 0x10};
    commands(position, sizeof(position));
    for (uint8_t x = 0; x < Width; x += 16) {
      Wire.beginTransmission(Address);
      Wire.write(0x40);
      Wire.write(&screen[page][x], 16);
      Wire.endTransmission();
    }
  }
}

void fillRect(uint8_t x, uint8_t y, uint8_t width, uint8_t height) {
  for (int row = y; row < y + height; ++row) {
    for (int column = x; column < x + width; ++column) {
      screen[row / 8][column] |= 1U << (row % 8);
    }
  }
}

void centeredText(const char *text, uint8_t y, uint8_t scale) {
  uint8_t x = (Width - (strlen(text) * 6 - 1) * scale) / 2;
  for (; *text; ++text, x += 6 * scale) {
    const char *glyph = strchr(Characters, *text);
    if (glyph == nullptr) continue;
    const uint8_t *columns = Font[glyph - Characters];
    for (uint8_t column = 0; column < 5; ++column) {
      for (uint8_t row = 0; row < 7; ++row) {
        if (columns[column] & (1U << row)) {
          fillRect(x + column * scale, y + row * scale, scale, scale);
        }
      }
    }
  }
}

}

void moistureDisplayBegin() {
  Wire.begin();
  Wire.setClock(100000);
  // Match the panel settings already verified with the OLED playback sketch.
  const uint8_t init[] = {
    0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40,
    0x8D, 0x14, 0xAD, 0x8B, 0x20, 0x02, 0xA1, 0xC8,
    0xDA, 0x12, 0x81, 0x7F, 0xD9, 0x22, 0xDB, 0x40,
    0xA4, 0xA6, 0xAF
  };
  commands(init, sizeof(init));
}

void moistureDisplayShow(int moisture) {
  memset(screen, 0, sizeof(screen));
  centeredText("SOIL MOISTURE", 3, 1);

  char value[5];
  if (moisture < 0 || moisture > 100) {
    centeredText("--%", 16, 4);
    centeredText("SENSOR FAULT", 54, 1);
  } else {
    snprintf(value, sizeof(value), "%d%%", moisture);
    centeredText(value, 16, 4);
    fillRect(12, 50, 104, 1);
    fillRect(12, 60, 104, 1);
    fillRect(12, 51, 1, 9);
    fillRect(115, 51, 1, 9);
    fillRect(14, 52, moisture, 7);
  }
  refresh();
}
