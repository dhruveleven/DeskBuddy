#include "Face.hpp"

#include <math.h>

namespace {

constexpr int kCanvasW = 176;
constexpr int kCanvasH = 194;
constexpr int kEyeX[2] = {140, 340};
constexpr int kEyeY = 160;
constexpr float kEyeW = 130;
constexpr float kEyeH = 150;
constexpr float kEyeRadius = 48;
constexpr float kPupilRadius = 30;

constexpr uint32_t kDrowsyAfterMs = 30000;
constexpr uint32_t kAsleepAfterMs = 60000;
constexpr uint32_t kTapWindowMs = 2000;
constexpr int kTapsToAnnoy = 4;

constexpr float kAwakeBrightness = 180;
constexpr float kAsleepBrightness = 30;

constexpr uint32_t kBlinkCloseMs = 70;
constexpr uint32_t kBlinkHoldMs = 30;
constexpr uint32_t kBlinkOpenMs = 120;

float clampUnit(float v) { return constrain(v, -1.0f, 1.0f); }

float mix(float a, float b, float t) { return a + (b - a) * t; }

bool isTimed(Mood mood) {
  return mood == Mood::Happy || mood == Mood::Annoyed ||
         mood == Mood::Surprised || mood == Mood::Wince;
}

// True once `now` has reached `when`, safe across millis() wrap-around.
bool reached(uint32_t now, uint32_t when) {
  return static_cast<int32_t>(now - when) >= 0;
}

}  // namespace

bool Face::begin() {
  canvas_.setColorDepth(16);
  if (!canvas_.createSprite(kCanvasW, kCanvasH)) return false;
  display_.fillScreen(TFT_BLACK);
  const uint32_t now = millis();
  lastFrame_ = lastActivity_ = now;
  nextGlance_ = now + 1500;
  nextBlink_ = now + 2000;
  pose_.open[0] = pose_.open[1] = 0;  // open the eyes on start-up
  return true;
}

const char* Face::moodName() const {
  switch (mood_) {
    case Mood::Neutral: return "neutral";
    case Mood::Happy: return "happy";
    case Mood::Annoyed: return "annoyed";
    case Mood::Surprised: return "surprised";
    case Mood::Wince: return "wince";
    case Mood::Drowsy: return "drowsy";
    case Mood::Asleep: return "asleep";
  }
  return "?";
}

void Face::setMood(Mood mood, uint32_t durationMs) {
  mood_ = mood;
  if (mood == Mood::Drowsy) nextGlance_ = millis();  // lower the gaze now
  moodUntil_ = millis() + durationMs;
}

void Face::onTouchDown(int x, int y) {
  wokeByTouch_ = mood_ == Mood::Drowsy || mood_ == Mood::Asleep;
  if (wokeByTouch_) setMood(Mood::Surprised, 900);
  touching_ = true;
  onTouchMove(x, y);
}

void Face::onTouchMove(int x, int y) {
  touchX_ = x;
  touchY_ = y;
  lastActivity_ = millis();
}

void Face::onTouchUp() {
  touching_ = false;
  lastActivity_ = millis();
  nextGlance_ = lastActivity_ + 900;  // keep looking there for a moment
}

void Face::onTap(int x, int y) {
  if (wokeByTouch_) return;  // that touch already woke us up

  const uint32_t now = millis();
  if (tapCount_ == 0 || now - firstTap_ > kTapWindowMs) {
    tapCount_ = 0;
    firstTap_ = now;
  }
  if (++tapCount_ >= kTapsToAnnoy) {
    tapCount_ = 0;
    setMood(Mood::Annoyed, 2500);
    return;
  }
  if (mood_ == Mood::Annoyed) return;

  for (int eye = 0; eye < 2; ++eye) {
    const float dx = (x - kEyeX[eye]) / (kEyeW / 2);
    const float dy = (y - kEyeY) / (kEyeH / 2);
    if (dx * dx + dy * dy <= 1) {
      pokedEye_ = eye;
      setMood(Mood::Wince, 700);
      return;
    }
  }
  setMood(Mood::Happy, 1600);
}

void Face::updateMood(uint32_t now) {
  if (isTimed(mood_)) {
    if (reached(now, moodUntil_)) setMood(Mood::Neutral);
    return;
  }
  if (touching_) lastActivity_ = now;
  const uint32_t idle = now - lastActivity_;
  const Mood wanted = idle >= kAsleepAfterMs   ? Mood::Asleep
                      : idle >= kDrowsyAfterMs ? Mood::Drowsy
                                               : Mood::Neutral;
  if (wanted != mood_) setMood(wanted);
}

void Face::updateGaze(uint32_t now) {
  if (touching_) {
    for (int eye = 0; eye < 2; ++eye) {
      target_.gazeX[eye] = clampUnit((touchX_ - kEyeX[eye]) / 160.0f);
      target_.gazeY[eye] = clampUnit((touchY_ - kEyeY) / 110.0f);
    }
    return;
  }
  if (mood_ == Mood::Asleep) {
    target_.gazeX[0] = target_.gazeX[1] = 0;
    target_.gazeY[0] = target_.gazeY[1] = 0.4f;
    return;
  }
  if (!reached(now, nextGlance_)) return;

  // Mostly look ahead, with glances around the room.
  const bool ahead = random(100) < 40;
  const float x = ahead ? 0 : random(-90, 91) / 100.0f;
  const float y = mood_ == Mood::Drowsy ? 0.5f  // too tired to look up
                  : ahead               ? 0
                                        : random(-60, 61) / 100.0f;
  target_.gazeX[0] = target_.gazeX[1] = x;
  target_.gazeY[0] = target_.gazeY[1] = y;
  nextGlance_ = now + (mood_ == Mood::Drowsy ? random(2500, 5000)
                                             : random(900, 3200));
}

void Face::updateTargets() {
  target_.open[0] = target_.open[1] = 1;
  target_.scale = 1;
  target_.pupil = 1;
  target_.happy = 0;
  target_.annoyed = 0;
  target_.droop = 0;
  target_.warmth = 0;

  switch (mood_) {
    case Mood::Neutral:
      break;
    case Mood::Happy:
      target_.happy = 1;
      target_.scale = 1.05f;
      break;
    case Mood::Annoyed:
      target_.annoyed = 1;
      target_.warmth = 1;
      target_.pupil = 0.85f;
      break;
    case Mood::Surprised:
      target_.scale = 1.08f;
      target_.pupil = 0.6f;
      break;
    case Mood::Wince:
      target_.open[pokedEye_] = 0;
      target_.open[1 - pokedEye_] = 0.7f;
      break;
    case Mood::Drowsy:
      target_.droop = 0.42f;
      break;
    case Mood::Asleep:
      target_.open[0] = target_.open[1] = 0;
      break;
  }
}

void Face::ease(float dt) {
  // Frame-rate independent easing; higher rate means snappier.
  auto approach = [dt](float& value, float target, float rate) {
    value += (target - value) * (1 - expf(-rate * dt));
  };
  const float lidRate = mood_ == Mood::Drowsy || mood_ == Mood::Asleep ? 2 : 18;
  for (int eye = 0; eye < 2; ++eye) {
    approach(pose_.gazeX[eye], target_.gazeX[eye], 16);
    approach(pose_.gazeY[eye], target_.gazeY[eye], 16);
    approach(pose_.open[eye], target_.open[eye], lidRate);
  }
  approach(pose_.scale, target_.scale, 14);
  approach(pose_.pupil, target_.pupil, 14);
  approach(pose_.happy, target_.happy, 14);
  approach(pose_.annoyed, target_.annoyed, 12);
  approach(pose_.droop, target_.droop, lidRate);
  approach(pose_.warmth, target_.warmth, 6);
  const bool asleep = mood_ == Mood::Asleep;
  approach(brightness_, asleep ? kAsleepBrightness : kAwakeBrightness,
           asleep ? 1 : 10);
}

float Face::blinkFactor(uint32_t now) {
  const bool canBlink = mood_ == Mood::Neutral || mood_ == Mood::Drowsy ||
                        mood_ == Mood::Annoyed;
  if (!blinking_) {
    if (!reached(now, nextBlink_)) return 1;
    if (!canBlink) {
      nextBlink_ = now + 800;
      return 1;
    }
    blinking_ = true;
    blinkStart_ = now;
  }

  uint32_t t = now - blinkStart_;
  if (t < kBlinkCloseMs) return 1 - static_cast<float>(t) / kBlinkCloseMs;
  t -= kBlinkCloseMs;
  if (t < kBlinkHoldMs) return 0;
  t -= kBlinkHoldMs;
  if (t < kBlinkOpenMs) return static_cast<float>(t) / kBlinkOpenMs;

  blinking_ = false;
  doubleBlink_ = !doubleBlink_ && random(100) < 20;
  nextBlink_ = now + (doubleBlink_ ? 90 : random(2200, 6000));
  return 1;
}

void Face::drawEye(int eye) {
  const float gx = pose_.gazeX[eye];
  const float gy = pose_.gazeY[eye];
  const float w = kEyeW * pose_.scale;
  const float h = max(8.0f, kEyeH * pose_.scale * pose_.open[eye] * blink_);
  const float cx = kCanvasW / 2 + gx * 14;
  const float cy = kCanvasH / 2 + gy * 12;
  const float top = cy - h / 2;
  const float bottom = cy + h / 2;
  const uint16_t color = canvas_.color565(mix(70, 255, pose_.warmth),
                                          mix(225, 140, pose_.warmth),
                                          mix(255, 50, pose_.warmth));

  canvas_.fillScreen(TFT_BLACK);
  canvas_.fillSmoothRoundRect(lroundf(cx - w / 2), lroundf(top), lroundf(w),
                              lroundf(h), lroundf(min(kEyeRadius, h / 2)),
                              color);

  // The pupil shrinks with the lids so a blink never cuts the eye in two.
  const float pupil = min(kPupilRadius * pose_.pupil, h * 0.42f) *
                      (1 - pose_.happy);
  if (h > 24 && pupil > 3) {
    const float px = cx + gx * 28;
    const float py = cy + gy * 35 * (h / kEyeH);
    canvas_.fillSmoothCircle(lroundf(px), lroundf(py), lroundf(pupil),
                             TFT_BLACK);
    canvas_.fillSmoothCircle(lroundf(px - pupil * 0.32f),
                             lroundf(py - pupil * 0.35f),
                             lroundf(pupil * 0.28f), TFT_WHITE);
  }

  // Lids are background-coloured shapes laid over the eye.
  if (pose_.happy > 0.02f) {
    constexpr int kCheekRadius = 110;
    canvas_.fillSmoothCircle(
        lroundf(cx),
        lroundf(bottom + kCheekRadius - pose_.happy * h * 0.6f),
        kCheekRadius, TFT_BLACK);
  }
  if (pose_.droop > 0.02f) {
    canvas_.fillRect(0, 0, kCanvasW, lroundf(top + pose_.droop * h),
                     TFT_BLACK);
  }
  if (pose_.annoyed > 0.02f) {
    const int outer = eye == 0 ? 0 : kCanvasW;
    const int inner = kCanvasW - outer;
    const int y = lroundf(top) - 2;
    canvas_.fillTriangle(outer, y, inner, y, inner,
                         lroundf(top + pose_.annoyed * h * 0.55f), TFT_BLACK);
  }
}

void Face::drawSleepMarks(uint32_t now) {
  const int marks = mood_ == Mood::Asleep ? 1 + (now / 900) % 3 : 0;
  if (marks == shownMarks_) return;
  if (marks < shownMarks_) display_.fillRect(380, 0, 100, 60, TFT_BLACK);
  display_.setTextDatum(middle_center);
  display_.setFont(&fonts::FreeSansBold9pt7b);
  display_.setTextColor(display_.color565(70, 225, 255));
  for (int i = 0; i < marks; ++i) {
    display_.drawString("z", 400 + i * 25, 46 - i * 14);
  }
  shownMarks_ = marks;
}

void Face::update() {
  const uint32_t now = millis();
  const float dt = min(0.1f, (now - lastFrame_) / 1000.0f);
  lastFrame_ = now;

  updateMood(now);
  updateGaze(now);
  updateTargets();
  ease(dt);
  blink_ = blinkFactor(now);

  const int brightness = lroundf(brightness_);
  if (brightness != shownBrightness_) {
    display_.setBrightness(brightness);
    shownBrightness_ = brightness;
  }
  for (int eye = 0; eye < 2; ++eye) {
    drawEye(eye);
    canvas_.pushSprite(kEyeX[eye] - kCanvasW / 2, kEyeY - kCanvasH / 2);
  }
  drawSleepMarks(now);
}

// Both eye areas side by side at half size, one RGB332 byte per pixel.
void Face::sendScreenshot(Print& out) {
  constexpr int w = kCanvasW / 2;
  constexpr int h = kCanvasH / 2;
  out.printf("SHOT %d %d %s\n", w * 2, h, moodName());
  uint8_t row[w];
  for (int eye = 0; eye < 2; ++eye) {
    drawEye(eye);
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        const lgfx::rgb565_t c(canvas_.readPixel(x * 2, y * 2));
        row[x] = (c.R8() & 0xE0) | ((c.G8() & 0xE0) >> 3) | (c.B8() >> 6);
      }
      out.write(row, sizeof(row));
    }
  }
}
