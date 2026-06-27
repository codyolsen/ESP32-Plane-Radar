/**
 * Plane Radar — WiFi setup, then radar UI on the round GC9A01 display.
 */

#include <Arduino.h>
#include <WiFi.h>

#include "config.h"
#include "hardware/display.h"
#include "services/adsb_client.h"
#include "services/radar_location.h"
#include "services/weather_client.h"
#include "services/wifi_setup.h"
#include "ui/radar_display.h"
#include "ui/radar_range.h"
#include "ui/status_screens.h"
#include "ui/weather_display.h"

namespace {

bool g_radar_visible = false;
bool g_weather_mode_active = false;
bool g_reset_prompt_visible = false;
bool g_last_weather_valid = false;
services::weather::CurrentWeather g_last_weather;
unsigned long g_wifi_down_since = 0;
unsigned long g_last_reconnect_ms = 0;
unsigned long g_last_adsb_fetch_ms = 0;
unsigned long g_weather_visible_until_ms = 0;

void showRadarIfConnected() {
  if (WiFi.status() != WL_CONNECTED) {
    g_radar_visible = false;
    g_weather_mode_active = false;
    return;
  }
  ui::radarDisplayDraw();
  g_radar_visible = true;
  g_weather_mode_active = false;
  g_reset_prompt_visible = false;
}

void onRangeTap() {
  g_weather_visible_until_ms = 0;
  g_weather_mode_active = false;
  ui::radar::rangeNext();
  char range_label[12];
  ui::radar::formatCurrentRing3Label(range_label, sizeof(range_label));
  Serial.printf("Range: %s (outer ~%.0f km)\n", range_label,
                ui::radar::rangeCurrent().outer_km);

  if (WiFi.status() == WL_CONNECTED) {
    g_radar_visible = true;
    ui::radarDisplayShowRangeOverlay();
  }
}

void pollWeatherNetwork() {
  bootButtonPollLongPress();
  wifiLoop();
}

void showWeatherFor(unsigned long duration_ms) {
  g_radar_visible = false;
  g_weather_mode_active = true;
  g_reset_prompt_visible = false;
  g_weather_visible_until_ms =
      duration_ms == 0 ? 0 : millis() + duration_ms;
}

void hideWeatherAndShowRadar() {
  g_weather_visible_until_ms = 0;
  g_weather_mode_active = false;
  g_reset_prompt_visible = false;
  showRadarIfConnected();
}

void restoreAfterResetPrompt() {
  g_reset_prompt_visible = false;
  bootButtonClearEvents();
  if (g_weather_mode_active && g_last_weather_valid) {
    ui::weatherDisplayDraw(g_last_weather, ui::radar::useMiles());
    g_radar_visible = false;
    return;
  }
  showRadarIfConnected();
}

void onWeatherHold() {
  if (g_weather_mode_active) {
    hideWeatherAndShowRadar();
    return;
  }

  g_weather_visible_until_ms = 0;
  if (WiFi.status() != WL_CONNECTED) {
    ui::weatherDisplayError("Wi-Fi offline");
    showWeatherFor(config::kWeatherErrorScreenMs);
    return;
  }

  ui::weatherDisplayLoading();
  services::weather::CurrentWeather weather;
  const services::weather::Units units =
      ui::radar::useMiles() ? services::weather::Units::Imperial
                            : services::weather::Units::Metric;
  if (!services::weather::fetchCurrent(services::location::lat(),
                                       services::location::lon(), units, &weather,
                                       pollWeatherNetwork)) {
    ui::weatherDisplayError(services::weather::lastError());
    showWeatherFor(config::kWeatherErrorScreenMs);
    return;
  }

  g_last_weather = weather;
  g_last_weather_valid = true;
  ui::weatherDisplayDraw(weather, ui::radar::useMiles());
  showWeatherFor(0);
}

void showResetPrompt() {
  statusScreenResetPrompt();
  g_radar_visible = false;
  g_weather_visible_until_ms = 0;
  g_reset_prompt_visible = true;
  bootButtonClearEvents();
}

void handleResetPromptButton() {
  bootButtonPollLongPress();
  bootButtonClearEvents();
}

void handleWeatherButton() {
  bootButtonPollLongPress();
  if (bootButtonConsumeResetPrompt()) {
    showResetPrompt();
    return;
  }
  if (bootButtonConsumeWeatherHold()) {
    hideWeatherAndShowRadar();
    return;
  }
  if (bootButtonConsumeTap() && g_last_weather_valid) {
    ui::weatherDisplayNextVariant(g_last_weather, ui::radar::useMiles());
  }
}

void handleRadarButton() {
  bootButtonPollLongPress();
  if (bootButtonConsumeResetPrompt()) {
    showResetPrompt();
  } else if (bootButtonConsumeWeatherHold()) {
    onWeatherHold();
  } else if (bootButtonConsumeTap()) {
    onRangeTap();
  }
}

void handleBootButton() {
  if (g_reset_prompt_visible) {
    handleResetPromptButton();
  } else if (g_weather_mode_active || g_weather_visible_until_ms != 0) {
    handleWeatherButton();
  } else {
    handleRadarButton();
  }
}

bool radarRedrawLocked() {
  return wifiBootButtonPressed();
}

void fetchAndDrawAircraft() {
  const float fetch_km = ui::radar::fetchRadiusKm();
  if (!services::adsb::fetchUpdate(services::location::lat(),
                                   services::location::lon(), fetch_km)) {
    handleBootButton();
    return;
  }
  if (radarRedrawLocked()) {
    handleBootButton();
    return;
  }
  ui::radarDisplayRefreshAircraft();
  handleBootButton();
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.println("Plane Radar");

  bootButtonInit();
  displayInit();
  if (wifiShowsSetupScreenOnBoot()) {
    statusScreenPortal();
  }
  services::location::init();
  ui::radar::rangeInit();
  services::adsb::setPollFn(wifiLoop);

  if (wifiSetupConnect()) {
    showRadarIfConnected();
  }
}

void loop() {
  handleBootButton();
  wifiLoop();
  if (g_reset_prompt_visible) {
    if (wifiBootButtonPressed()) {
      delay(10);
      return;
    }
    restoreAfterResetPrompt();
    delay(10);
    return;
  }
  if (g_radar_visible && radarRedrawLocked()) {
    delay(10);
    return;
  }
  if (g_weather_visible_until_ms != 0) {
    if (millis() < g_weather_visible_until_ms) {
      delay(10);
      return;
    }
    g_weather_visible_until_ms = 0;
    showRadarIfConnected();
  }
  if (g_weather_mode_active) {
    delay(10);
    return;
  }
  if (g_radar_visible && WiFi.status() == WL_CONNECTED) {
    ui::radarDisplayUpdateRangeOverlay();
  }

  if (WiFi.status() != WL_CONNECTED) {
    if (g_radar_visible) {
      Serial.println("WiFi lost — will reconnect");
      g_radar_visible = false;
    }

    if (g_wifi_down_since == 0) {
      g_wifi_down_since = millis();
    }

    const unsigned long down_ms = millis() - g_wifi_down_since;
    if (down_ms >= config::kWifiDownGraceMs &&
        millis() - g_last_reconnect_ms >= config::kWifiReconnectIntervalMs) {
      g_last_reconnect_ms = millis();
      if (wifiReconnect()) {
        g_wifi_down_since = 0;
        showRadarIfConnected();
      }
    }
  } else {
    g_wifi_down_since = 0;
    if (!g_radar_visible) {
      showRadarIfConnected();
    } else if (millis() - g_last_adsb_fetch_ms >= config::kAdsbFetchIntervalMs) {
      g_last_adsb_fetch_ms = millis();
      fetchAndDrawAircraft();
    }
  }

  delay(10);
}
