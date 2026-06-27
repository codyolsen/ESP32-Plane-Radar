#include "ui/timed_wait_feedback.h"

#include <Arduino.h>

#include <algorithm>
#include <cmath>

#include "config.h"
#include "hardware/display.h"

namespace ui {
namespace {

constexpr unsigned long kFrameMs = 40;
constexpr float kDegToRad = 0.01745329252f;
constexpr float kAngleStepDeg = 0.5f;

bool s_visible = false;
unsigned long s_last_draw_ms = 0;
int s_last_degrees = -1;

uint16_t feedbackColor() {
  return tft.color565(255, 210, 0);
}

void drawArcPixels(int start_degrees, int end_degrees, uint16_t color) {
  if (end_degrees <= start_degrees) {
    return;
  }

  const int w = tft.width();
  const int h = tft.height();
  const float cx = (static_cast<float>(w) - 1.0f) * 0.5f;
  const float cy = (static_cast<float>(h) - 1.0f) * 0.5f;
  const float outer_r = (static_cast<float>(std::min(w, h)) - 1.0f) * 0.5f;
  const float inner_r = outer_r - 1.0f;
  const float start_deg = static_cast<float>(std::max(0, start_degrees));
  const float end_deg = static_cast<float>(std::min(360, end_degrees));

  tft.startWrite();
  for (float deg = start_deg; deg <= end_deg; deg += kAngleStepDeg) {
    const float rad = deg * kDegToRad;
    const float s = sinf(rad);
    const float c = cosf(rad);
    const int x0 = static_cast<int>(lroundf(cx + s * outer_r));
    const int y0 = static_cast<int>(lroundf(cy - c * outer_r));
    const int x1 = static_cast<int>(lroundf(cx + s * inner_r));
    const int y1 = static_cast<int>(lroundf(cy - c * inner_r));
    tft.writePixel(x0, y0, color);
    tft.writePixel(x1, y1, color);
  }
  tft.endWrite();
}

int degreesFor(unsigned long elapsed_ms, unsigned long limit_ms) {
  if (limit_ms == 0 || elapsed_ms >= limit_ms) {
    return 360;
  }
  return static_cast<int>((elapsed_ms * 360UL) / limit_ms);
}

void clearStroke() {
  drawArcPixels(0, 360, config::kColorBlack);
}

}  // namespace

void timedWaitFeedbackDraw(unsigned long elapsed_ms, unsigned long limit_ms) {
  const unsigned long now = millis();
  const int degrees = degreesFor(elapsed_ms, limit_ms);
  if (s_visible && degrees == s_last_degrees &&
      now - s_last_draw_ms < kFrameMs) {
    return;
  }

  if (!s_visible || degrees < s_last_degrees) {
    clearStroke();
    s_last_degrees = 0;
  }

  drawArcPixels(s_last_degrees, degrees, feedbackColor());
  s_visible = true;
  s_last_degrees = degrees;
  s_last_draw_ms = now;
}

void timedWaitFeedbackClear() {
  if (!s_visible) {
    return;
  }
  clearStroke();
  s_visible = false;
  s_last_draw_ms = 0;
  s_last_degrees = -1;
}

}  // namespace ui
