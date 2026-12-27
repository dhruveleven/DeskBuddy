// DeskBuddy: animated eyes that follow a finger and react to taps.
#include <Arduino.h>

#include "Display.hpp"
#include "Face.hpp"

namespace {

constexpr uint32_t kTapMaxMs = 300;
constexpr int kTapMaxTravel = 24;
constexpr uint32_t kReleaseMs = 40;  // ignore brief dropouts from the sensor

Display display;
Face face(display);

bool touching = false;
bool moved = false;
int startX = 0;
int startY = 0;
uint32_t touchStart = 0;
uint32_t lastSeen = 0;
uint32_t frames = 0;

void handleTouch() {
  const uint32_t now = millis();
  int32_t x = 0;
  int32_t y = 0;
  if (display.getTouch(&x, &y) > 0) {
    lastSeen = now;
    if (!touching) {
      touching = true;
      moved = false;
      touchStart = now;
      startX = x;
      startY = y;
      face.onTouchDown(x, y);
    } else {
      moved |= abs(x - startX) > kTapMaxTravel || abs(y - startY) > kTapMaxTravel;
      face.onTouchMove(x, y);
    }
  } else if (touching && now - lastSeen >= kReleaseMs) {
    touching = false;
    face.onTouchUp();
    if (!moved && lastSeen - touchStart <= kTapMaxMs) face.onTap(startX, startY);
  }
}

// Serial commands for testing without a finger:
//   tap X Y | down X Y | up | idle SECONDS | shot | info
void handleCommand(const char* line) {
  int x = 0;
  int y = 0;
  if (sscanf(line, "tap %d %d", &x, &y) == 2) {
    face.onTouchDown(x, y);
    face.onTouchUp();
    face.onTap(x, y);
  } else if (sscanf(line, "down %d %d", &x, &y) == 2) {
    face.onTouchDown(x, y);
  } else if (strcmp(line, "up") == 0) {
    face.onTouchUp();
  } else if (sscanf(line, "idle %d", &x) == 1) {
    face.skipIdle(x * 1000UL);
  } else if (strcmp(line, "shot") == 0) {
    face.sendScreenshot(Serial);
  } else if (strcmp(line, "info") == 0) {
    Serial.printf("mood=%s frames=%u ms=%lu heap=%u\n", face.moodName(), frames,
                  millis(), ESP.getFreeHeap());
  }
}

void handleSerial() {
  static char line[32];
  static size_t length = 0;
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n') {
      line[length] = '\0';
      length = 0;
      handleCommand(line);
    } else if (c != '\r' && length < sizeof(line) - 1) {
      line[length++] = c;
    }
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  randomSeed(esp_random());
  if (!display.init()) Serial.println("Display init FAILED");
  display.setRotation(1);  // landscape, 480x320
  if (!face.begin()) {
    Serial.println("Not enough memory for the eyes");
    while (true) delay(1000);
  }
  Serial.println("DeskBuddy ready");
}

void loop() {
  handleTouch();
  handleSerial();
  face.update();
  ++frames;
}
