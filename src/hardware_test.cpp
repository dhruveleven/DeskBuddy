// Hardware test: labelled colour bars, text, and a dot that follows a finger.
#include <Arduino.h>

#include "Display.hpp"

namespace {

constexpr int kBarHeight = 60;
constexpr int kDotRadius = 14;

Display display;
bool dotVisible = false;
int dotX = 0;
int dotY = 0;

void drawBars() {
  const uint16_t colors[] = {TFT_RED, TFT_GREEN, TFT_BLUE, TFT_WHITE};
  const char* names[] = {"RED", "GREEN", "BLUE", "WHITE"};
  const int width = display.width() / 4;
  display.setTextDatum(middle_center);
  display.setFont(&fonts::FreeSansBold9pt7b);
  display.setTextColor(TFT_BLACK);
  for (int i = 0; i < 4; ++i) {
    display.fillRect(i * width, 0, width, kBarHeight, colors[i]);
    display.drawString(names[i], i * width + width / 2, kBarHeight / 2);
  }
}

void drawText() {
  display.setTextDatum(middle_center);
  display.setTextColor(TFT_WHITE);
  display.setFont(&fonts::FreeSansBold18pt7b);
  display.drawString("Hello, DeskBuddy!", display.width() / 2, 150);
  display.setFont(&fonts::FreeSans9pt7b);
  display.drawString("Drag a finger around the screen", display.width() / 2, 195);
}

void eraseDot() {
  if (!dotVisible) return;
  display.fillCircle(dotX, dotY, kDotRadius, TFT_BLACK);
  dotVisible = false;
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.printf("\nChip: %s rev %d\n", ESP.getChipModel(), ESP.getChipRevision());
  Serial.printf("Flash: %u MB\n", ESP.getFlashChipSize() / (1024 * 1024));
  Serial.printf("PSRAM: %u KB\n", ESP.getPsramSize() / 1024);

  if (!display.init()) Serial.println("Display init FAILED");
  display.setRotation(1);  // landscape, 480x320
  display.setBrightness(180);
  display.fillScreen(TFT_BLACK);
  drawBars();
  drawText();
  Serial.println("Ready: touch the screen");
}

void loop() {
  int32_t x = 0;
  int32_t y = 0;
  const bool touched = display.getTouch(&x, &y) > 0;

  if (touched && (!dotVisible || x != dotX || y != dotY)) {
    display.startWrite();
    eraseDot();
    display.fillCircle(x, y, kDotRadius, TFT_CYAN);
    display.endWrite();
    dotX = x;
    dotY = y;
    dotVisible = true;
    Serial.printf("touch %d,%d\n", dotX, dotY);
  } else if (!touched && dotVisible) {
    eraseDot();
    drawBars();  // repair anything the dot passed over
    drawText();
  }
  delay(10);
}
