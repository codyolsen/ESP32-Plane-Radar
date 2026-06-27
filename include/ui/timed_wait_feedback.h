#pragma once

#include <Arduino.h>

namespace ui {

/** Draw elapsed/limit progress as a 2 px clockwise stroke at the round screen edge. */
void timedWaitFeedbackDraw(unsigned long elapsed_ms, unsigned long limit_ms);

/** Remove the timed wait feedback stroke from the screen edge. */
void timedWaitFeedbackClear();

}  // namespace ui
