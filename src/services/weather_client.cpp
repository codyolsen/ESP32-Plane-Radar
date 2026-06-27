#include "services/weather_client.h"

#include <HTTPClient.h>
#include <WiFiClient.h>

#include <Arduino.h>
#include <ArduinoJson.h>

#include <cmath>
#include <cstdio>
#include <cstring>

namespace services::weather {

namespace {

constexpr char kApiBase[] = "http://api.open-meteo.com/v1/forecast";
constexpr int kConnectAttemptMs = 200;
constexpr unsigned long kRequestTimeoutMs = 10000;

char s_last_error[32] = "";

void setError(const char* message) {
  strncpy(s_last_error, message, sizeof(s_last_error) - 1);
  s_last_error[sizeof(s_last_error) - 1] = '\0';
}

void setHttpError(int code) {
  snprintf(s_last_error, sizeof(s_last_error), "HTTP %d", code);
}

void pollNetwork(PollFn poll_fn) {
  if (poll_fn != nullptr) {
    poll_fn();
  }
}

int performGetWithPoll(HTTPClient& http, PollFn poll_fn) {
  http.setConnectTimeout(kConnectAttemptMs);
  const unsigned long deadline = millis() + kRequestTimeoutMs;
  while (millis() < deadline) {
    pollNetwork(poll_fn);
    const int code = http.GET();
    if (code > 0) {
      return code;
    }
    if (code != HTTPC_ERROR_CONNECTION_REFUSED &&
        code != HTTPC_ERROR_NOT_CONNECTED) {
      return code;
    }
    delay(5);
  }
  return HTTPC_ERROR_READ_TIMEOUT;
}

void setCondition(CurrentWeather* out, const char* label, Icon icon) {
  strncpy(out->condition, label, sizeof(out->condition) - 1);
  out->condition[sizeof(out->condition) - 1] = '\0';
  out->icon = icon;
}

void classifyWeather(CurrentWeather* out) {
  const int code = out->weather_code;
  if (code == 0) {
    setCondition(out, "Clear", out->is_day ? Icon::ClearDay : Icon::ClearNight);
  } else if (code >= 1 && code <= 3) {
    setCondition(out, code == 1 ? "Partly cloudy" : "Cloudy", Icon::Cloud);
  } else if (code == 45 || code == 48) {
    setCondition(out, "Fog", Icon::Fog);
  } else if ((code >= 51 && code <= 57) || (code >= 61 && code <= 67) ||
             (code >= 80 && code <= 82)) {
    setCondition(out, code <= 57 ? "Drizzle" : "Rain", Icon::Rain);
  } else if ((code >= 71 && code <= 77) || code == 85 || code == 86) {
    setCondition(out, "Snow", Icon::Snow);
  } else if (code == 95 || code == 96 || code == 99) {
    setCondition(out, "Storm", Icon::Storm);
  } else {
    setCondition(out, "Cloudy", Icon::Cloud);
  }
}

bool readJsonFloat(const JsonObject& obj, const char* key, float* out) {
  if (obj[key].is<float>() || obj[key].is<double>() || obj[key].is<int>()) {
    *out = obj[key].as<float>();
    return true;
  }
  return false;
}

}  // namespace

bool fetchCurrent(double lat, double lon, Units units, CurrentWeather* out,
                  PollFn poll_fn) {
  if (out == nullptr) {
    setError("No output");
    return false;
  }
  setError("");

  String url = kApiBase;
  url += "?latitude=";
  url += String(lat, 6);
  url += "&longitude=";
  url += String(lon, 6);
  url += "&current=temperature_2m,weather_code,is_day,wind_speed_10m,wind_direction_10m";
  url += "&forecast_days=1";
  if (units == Units::Imperial) {
    url += "&temperature_unit=fahrenheit&wind_speed_unit=mph";
  } else {
    url += "&temperature_unit=celsius&wind_speed_unit=kmh";
  }

  WiFiClient client;

  HTTPClient http;
  if (!http.begin(client, url)) {
    Serial.println("weather: http.begin failed");
    setError("Begin failed");
    return false;
  }

  http.setTimeout(kRequestTimeoutMs);
  const int code = performGetWithPoll(http, poll_fn);
  if (code != HTTP_CODE_OK) {
    Serial.printf("weather: HTTP %d\n", code);
    setHttpError(code);
    http.end();
    return false;
  }

  pollNetwork(poll_fn);
  String payload = http.getString();
  pollNetwork(poll_fn);
  if (payload.length() == 0) {
    Serial.println("weather: empty response");
    setError("Empty response");
    http.end();
    return false;
  }
  http.end();

  JsonDocument doc;
  const DeserializationError err = deserializeJson(doc, payload);
  if (err) {
    Serial.printf("weather: JSON parse error: %s\n", err.c_str());
    setError("JSON error");
    return false;
  }

  JsonObject current = doc["current"].as<JsonObject>();
  if (current.isNull()) {
    Serial.println("weather: missing current object");
    setError("No current");
    return false;
  }

  CurrentWeather weather;
  if (!readJsonFloat(current, "temperature_2m", &weather.temperature) ||
      !readJsonFloat(current, "wind_speed_10m", &weather.wind_speed)) {
    Serial.println("weather: missing current values");
    setError("Missing values");
    return false;
  }

  weather.weather_code = current["weather_code"].as<int>();
  weather.wind_dir_deg = current["wind_direction_10m"].as<int>();
  weather.is_day = current["is_day"].as<int>() != 0;
  classifyWeather(&weather);
  *out = weather;

  Serial.printf("weather: %.0f, %s, wind %.0f\n", weather.temperature,
                weather.condition, weather.wind_speed);
  return true;
}

const char* lastError() {
  return s_last_error[0] != '\0' ? s_last_error : "Fetch failed";
}

}  // namespace services::weather
