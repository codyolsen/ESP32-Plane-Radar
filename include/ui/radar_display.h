#pragma once

namespace ui {

/** Draw the static sonar/radar grid (black disc, green overlay, labels). */
void radarDisplayDraw();

/** Redraw aircraft only (blits cached grid; no full-screen clear). */
void radarDisplayRefreshAircraft();

/** Start the large transient range label overlay after a range button tap. */
void radarDisplayShowRangeOverlay();

/** Advance/redraw the range overlay fade if it is active. */
bool radarDisplayUpdateRangeOverlay();

}  // namespace ui
