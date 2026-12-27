#pragma once

#include <Arduino.h>

#include "Display.hpp"

enum class Mood { Neutral, Happy, Annoyed, Surprised, Wince, Drowsy, Asleep };

// Two animated eyes. Call update() every frame; report touches as they happen.
class Face {
 public:
  explicit Face(Display& display) : display_(display), canvas_(&display) {}

  bool begin();
  void update();

  void onTouchDown(int x, int y);
  void onTouchMove(int x, int y);
  void onTouchUp();
  void onTap(int x, int y);

  Mood mood() const { return mood_; }
  const char* moodName() const;

  // Debug helpers, driven from the serial port.
  void skipIdle(uint32_t ms) { lastActivity_ -= ms; }
  void sendScreenshot(Print& out);

 private:
  // Everything that is eased from frame to frame.
  struct Pose {
    float gazeX[2] = {0, 0};  // -1..1, per eye so they converge on a finger
    float gazeY[2] = {0, 0};
    float open[2] = {1, 1};   // 0 closed, 1 fully open
    float scale = 1;
    float pupil = 1;
    float happy = 0;    // lower lid pushed up into a smile
    float annoyed = 0;  // upper lid slanted towards the nose
    float droop = 0;    // upper lid lowered
    float warmth = 0;   // 0 cyan, 1 orange
  };

  void setMood(Mood mood, uint32_t durationMs = 0);
  void updateMood(uint32_t now);
  void updateGaze(uint32_t now);
  void updateTargets();
  void ease(float dt);
  float blinkFactor(uint32_t now);
  void drawEye(int eye);
  void drawSleepMarks(uint32_t now);

  Display& display_;
  LGFX_Sprite canvas_;  // shared by both eyes, one at a time
  Pose pose_;
  Pose target_;
  Mood mood_ = Mood::Neutral;
  uint32_t moodUntil_ = 0;  // only used by moods that time out
  uint32_t lastFrame_ = 0;
  uint32_t lastActivity_ = 0;
  uint32_t nextGlance_ = 0;
  uint32_t nextBlink_ = 0;
  uint32_t blinkStart_ = 0;
  bool blinking_ = false;
  bool doubleBlink_ = false;
  float blink_ = 1;
  bool touching_ = false;
  bool wokeByTouch_ = false;
  int touchX_ = 0;
  int touchY_ = 0;
  int pokedEye_ = 0;
  int tapCount_ = 0;
  uint32_t firstTap_ = 0;
  float brightness_ = 180;
  int shownBrightness_ = -1;
  int shownMarks_ = 0;
};
