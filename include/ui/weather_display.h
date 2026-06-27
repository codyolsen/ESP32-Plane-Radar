#pragma once

#include "services/weather_client.h"

namespace ui {

void weatherDisplayLoading();
void weatherDisplayError(const char* message);
void weatherDisplayDraw(const services::weather::CurrentWeather& weather,
                        bool use_miles);
void weatherDisplayNextVariant(const services::weather::CurrentWeather& weather,
                               bool use_miles);

}  // namespace ui
