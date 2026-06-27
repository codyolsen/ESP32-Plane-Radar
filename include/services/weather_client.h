#pragma once

#include <cstdint>

namespace services::weather {

using PollFn = void (*)();

enum class Units : uint8_t {
  Metric,
  Imperial,
};

enum class Icon : uint8_t {
  ClearDay,
  ClearNight,
  Cloud,
  Rain,
  Storm,
  Snow,
  Fog,
};

struct CurrentWeather {
  float temperature = 0.0f;
  float wind_speed = 0.0f;
  int weather_code = 0;
  int wind_dir_deg = 0;
  bool is_day = true;
  Icon icon = Icon::Cloud;
  char condition[16] = "";
};

bool fetchCurrent(double lat, double lon, Units units, CurrentWeather* out,
                  PollFn poll_fn = nullptr);
const char* lastError();

}  // namespace services::weather
