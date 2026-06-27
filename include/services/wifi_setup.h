#pragma once

/** True when the next boot should show the setup screen first (after credential reset). */
bool wifiShowsSetupScreenOnBoot();
void wifiResetCredentialsAndReboot();
/** Boot flow: connect with UI, open portal only if saved creds fail. */
bool wifiSetupConnect();
/** Reconnect using saved creds; never opens the captive portal. */
bool wifiReconnect();
/** Keeps the LAN config portal alive; call every loop() iteration. */
void wifiLoop();
bool wifiBootButtonPressed();
/** GPIO + interrupt setup; call once early in setup(). */
void bootButtonInit();
/** Latched short tap (survives blocking HTTP/display work). */
bool bootButtonConsumeTap();
/** Latched 1-5s hold action for weather/radar toggle. */
bool bootButtonConsumeWeatherHold();
/** True once per hold when the weather/reset threshold is crossed. */
bool bootButtonConsumeResetPrompt();
/** Drop any pending latched button events. */
void bootButtonClearEvents();
/** Call each loop iteration; triggers WiFi reset on long hold. */
void bootButtonPollLongPress();
