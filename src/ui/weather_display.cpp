#include "ui/weather_display.h"

#include <lgfx/v1/lgfx_fonts.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "config.h"
#include "hardware/display.h"
#include "hardware/display_font.h"

namespace gfx_fonts = lgfx::v1::fonts;

namespace ui {
namespace {

constexpr int kCenterX = config::kDisplayWidth / 2;
constexpr int kCenterY = config::kDisplayHeight / 2;
constexpr int kLineGap = 6;
constexpr auto& kWeatherGfxTitle = gfx_fonts::FreeSansBold18pt7b;
constexpr auto& kWeatherGfxBody = gfx_fonts::FreeSansBold12pt7b;
constexpr auto& kWeatherGfxDetail = gfx_fonts::FreeSans9pt7b;
constexpr auto& kWeatherGfxTemp = gfx_fonts::FreeSansBold18pt7b;
constexpr uint8_t kWeatherVariantCount = 5;

uint8_t s_weather_variant = 0;

struct TextLine {
  const char* text;
  float vlw_size;
  const lgfx::GFXfont* gfx_font;
};

uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return tft.color565(r, g, b); }

int lineHeightGfx(const lgfx::GFXfont* font) {
  displayFontSetBitmap(tft, font);
  return tft.fontHeight();
}

int lineHeightVlw(float size) {
  displayFontSetSmoothSize(tft, size);
  return tft.fontHeight();
}

void applyLineStyle(const TextLine& line) {
  if (displayFontIsSmooth()) {
    displayFontSetSmoothSize(tft, line.vlw_size);
  } else {
    displayFontSetBitmap(tft, line.gfx_font);
  }
}

void drawTextBlock(uint16_t bg, uint16_t fg, const TextLine* lines, size_t count) {
  tft.fillScreen(bg);
  tft.setTextColor(fg, bg);
  tft.setTextDatum(textdatum_t::middle_center);

  int total_h = 0;
  for (size_t i = 0; i < count; ++i) {
    total_h += displayFontIsSmooth() ? lineHeightVlw(lines[i].vlw_size)
                                     : lineHeightGfx(lines[i].gfx_font);
    if (i + 1 < count) {
      total_h += kLineGap;
    }
  }

  int y = (config::kDisplayHeight - total_h) / 2;
  for (size_t i = 0; i < count; ++i) {
    applyLineStyle(lines[i]);
    const int h = displayFontIsSmooth() ? lineHeightVlw(lines[i].vlw_size)
                                        : lineHeightGfx(lines[i].gfx_font);
    tft.drawString(lines[i].text, kCenterX, y + h / 2);
    y += h + kLineGap;
  }
}

void applyFittedStyle(const char* text, int target_h, int max_w,
                      const lgfx::GFXfont* gfx_font) {
  if (displayFontIsSmooth()) {
    displayFontSetSmoothSize(tft, 1.0f);
  } else {
    displayFontSetBitmap(tft, gfx_font);
  }

  const int base_h = tft.fontHeight();
  const int base_w = tft.textWidth(text);
  if (base_h <= 0 || base_w <= 0) {
    return;
  }
  float scale = static_cast<float>(target_h) / static_cast<float>(base_h);
  const float width_scale =
      static_cast<float>(max_w) / static_cast<float>(base_w);
  if (scale > width_scale) {
    scale = width_scale;
  }
  tft.setTextSize(scale);
}

void drawFittedText(const char* text, int x, int y, int target_h, int max_w,
                    const lgfx::GFXfont* gfx_font, uint16_t color,
                    textdatum_t datum = textdatum_t::middle_center) {
  applyFittedStyle(text, target_h, max_w, gfx_font);
  tft.setTextDatum(datum);
  tft.setTextColor(color, config::kColorBlack);
  tft.drawString(text, x, y);
}

void drawWeatherIcon(services::weather::Icon icon, int cx, int cy) {
  const uint16_t white = config::kTextOnBlack;
  const uint16_t yellow = rgb(255, 220, 40);
  const uint16_t gray = rgb(170, 190, 205);
  const uint16_t blue = rgb(90, 190, 255);

  switch (icon) {
    case services::weather::Icon::ClearDay:
      tft.fillCircle(cx, cy, 16, yellow);
      for (int i = 0; i < 8; ++i) {
        const float a = i * 0.785398163f;
        const int x1 = cx + static_cast<int>(std::lround(std::cos(a) * 23));
        const int y1 = cy + static_cast<int>(std::lround(std::sin(a) * 23));
        const int x2 = cx + static_cast<int>(std::lround(std::cos(a) * 31));
        const int y2 = cy + static_cast<int>(std::lround(std::sin(a) * 31));
        tft.drawWideLine(x1, y1, x2, y2, 2.0f, yellow);
      }
      break;
    case services::weather::Icon::ClearNight:
      tft.fillCircle(cx - 4, cy, 18, white);
      tft.fillCircle(cx + 6, cy - 4, 18, config::kColorBlack);
      break;
    case services::weather::Icon::Fog:
      for (int i = -1; i <= 1; ++i) {
        tft.drawWideLine(cx - 34, cy + i * 12, cx + 34, cy + i * 12, 2.0f,
                         gray);
      }
      break;
    case services::weather::Icon::Rain:
      tft.fillCircle(cx - 16, cy - 8, 14, gray);
      tft.fillCircle(cx + 2, cy - 15, 18, gray);
      tft.fillCircle(cx + 20, cy - 6, 13, gray);
      tft.fillRect(cx - 26, cy - 8, 54, 18, gray);
      for (int i = 0; i < 4; ++i) {
        const int x = cx - 24 + i * 16;
        tft.drawWideLine(x, cy + 20, x - 6, cy + 33, 2.0f, blue);
      }
      break;
    case services::weather::Icon::Storm:
      tft.fillCircle(cx - 16, cy - 8, 14, gray);
      tft.fillCircle(cx + 2, cy - 15, 18, gray);
      tft.fillCircle(cx + 20, cy - 6, 13, gray);
      tft.fillRect(cx - 26, cy - 8, 54, 18, gray);
      tft.fillTriangle(cx - 4, cy + 8, cx - 18, cy + 36, cx, cy + 27, yellow);
      tft.fillTriangle(cx + 1, cy + 18, cx + 18, cy + 18, cx - 3, cy + 43,
                       yellow);
      break;
    case services::weather::Icon::Snow:
      for (int i = 0; i < 6; ++i) {
        const float a = i * 0.523598776f;
        const int dx = static_cast<int>(std::lround(std::cos(a) * 28));
        const int dy = static_cast<int>(std::lround(std::sin(a) * 28));
        tft.drawWideLine(cx - dx, cy - dy, cx + dx, cy + dy, 2.0f, white);
      }
      tft.fillCircle(cx, cy, 4, white);
      break;
    case services::weather::Icon::Cloud:
    default:
      tft.fillCircle(cx - 18, cy, 15, gray);
      tft.fillCircle(cx + 1, cy - 10, 21, gray);
      tft.fillCircle(cx + 23, cy, 15, gray);
      tft.fillRect(cx - 31, cy - 1, 66, 20, gray);
      break;
  }
}

const char* windCardinal(int deg) {
  static constexpr const char* kDirs[] = {
      "N", "NE", "E", "SE", "S", "SW", "W", "NW",
  };
  int index = static_cast<int>(std::lround(static_cast<float>(deg) / 45.0f)) % 8;
  if (index < 0) {
    index += 8;
  }
  return kDirs[index];
}

void formatTemp(char* out, size_t out_len,
                const services::weather::CurrentWeather& weather,
                bool use_miles) {
  snprintf(out, out_len, "%d%s", static_cast<int>(std::lround(weather.temperature)),
           use_miles ? "F" : "C");
}

void formatWind(char* out, size_t out_len,
                const services::weather::CurrentWeather& weather,
                bool use_miles) {
  snprintf(out, out_len, "%s %d %s", windCardinal(weather.wind_dir_deg),
           static_cast<int>(std::lround(weather.wind_speed)),
           use_miles ? "mph" : "kmh");
}

void drawThermometer(int x, int y, int h, uint16_t color) {
  const int stem_w = 10;
  const int bulb_r = 12;
  tft.drawRoundRect(x - stem_w / 2, y - h / 2, stem_w, h - bulb_r, 5, color);
  tft.fillCircle(x, y + h / 2 - bulb_r, bulb_r, color);
  tft.fillRect(x - stem_w / 2 + 3, y + h / 2 - bulb_r - 38, stem_w - 6, 38,
               color);
}

void drawWindArrow(int cx, int cy, int radius, int deg, uint16_t color) {
  const float rad = static_cast<float>(deg) * 0.01745329252f;
  const int tx = cx + static_cast<int>(std::lround(std::sin(rad) * radius));
  const int ty = cy - static_cast<int>(std::lround(std::cos(rad) * radius));
  const int bx = cx - static_cast<int>(std::lround(std::sin(rad) * 12));
  const int by = cy + static_cast<int>(std::lround(std::cos(rad) * 12));
  const int wing_x = static_cast<int>(std::lround(std::cos(rad) * 8));
  const int wing_y = static_cast<int>(std::lround(std::sin(rad) * 8));
  tft.drawWideLine(bx, by, tx, ty, 2.0f, color);
  tft.fillTriangle(tx, ty, tx - wing_x - static_cast<int>(std::lround(std::sin(rad) * 14)),
                   ty - wing_y + static_cast<int>(std::lround(std::cos(rad) * 14)),
                   tx + wing_x - static_cast<int>(std::lround(std::sin(rad) * 14)),
                   ty + wing_y + static_cast<int>(std::lround(std::cos(rad) * 14)),
                   color);
}

void drawCompass(int cx, int cy, int r, int deg) {
  const uint16_t ring = rgb(60, 95, 120);
  const uint16_t blue = rgb(90, 190, 255);
  tft.drawCircle(cx, cy, r, ring);
  tft.drawCircle(cx, cy, r - 1, ring);
  drawFittedText("N", cx, cy - r + 16, 14, 24, &kWeatherGfxDetail,
                 config::kTextOnBlack);
  drawFittedText("S", cx, cy + r - 14, 14, 24, &kWeatherGfxDetail,
                 config::kTextOnBlack);
  drawFittedText("W", cx - r + 15, cy, 14, 24, &kWeatherGfxDetail,
                 config::kTextOnBlack);
  drawFittedText("E", cx + r - 15, cy, 14, 24, &kWeatherGfxDetail,
                 config::kTextOnBlack);
  drawWindArrow(cx, cy, r - 28, deg, blue);
}

void drawDayNightIcon(bool is_day, int cx, int cy) {
  if (is_day) {
    drawWeatherIcon(services::weather::Icon::ClearDay, cx, cy);
  } else {
    drawWeatherIcon(services::weather::Icon::ClearNight, cx, cy);
  }
}

void drawCircleTile(int cx, int cy, int r, uint16_t outline) {
  tft.drawCircle(cx, cy, r, outline);
  tft.drawCircle(cx, cy, r - 1, outline);
}

void drawVariantDots() {
  const int total_w = kWeatherVariantCount * 9 - 3;
  int x = kCenterX - total_w / 2;
  for (uint8_t i = 0; i < kWeatherVariantCount; ++i) {
    const uint16_t color =
        i == s_weather_variant ? rgb(255, 210, 0) : rgb(55, 75, 90);
    tft.fillCircle(x + i * 9, 224, i == s_weather_variant ? 3 : 2, color);
  }
}

void drawSummaryView(const services::weather::CurrentWeather& weather,
                     bool use_miles) {
  char temp_line[12];
  char wind_line[28];
  formatTemp(temp_line, sizeof(temp_line), weather, use_miles);
  formatWind(wind_line, sizeof(wind_line), weather, use_miles);

  drawWeatherIcon(weather.icon, kCenterX, 42);
  drawFittedText(temp_line, kCenterX, 105, 58, 210, &kWeatherGfxTemp,
                 config::kTextOnBlack);
  drawFittedText(weather.condition, kCenterX, 157, 25, 220, &kWeatherGfxBody,
                 config::kTextOnBlack);
  drawWindArrow(68, 188, 18, weather.wind_dir_deg, rgb(90, 190, 255));
  drawFittedText(wind_line, 132, 188, 20, 150, &kWeatherGfxDetail,
                 config::kTextOnBlack);
}

void drawTemperatureView(const services::weather::CurrentWeather& weather,
                         bool use_miles) {
  char temp_line[12];
  char condition_line[24];
  formatTemp(temp_line, sizeof(temp_line), weather, use_miles);
  snprintf(condition_line, sizeof(condition_line), "%s", weather.condition);

  drawThermometer(52, 120, 120, rgb(255, 95, 75));
  drawFittedText(temp_line, 145, 104, 72, 145, &kWeatherGfxTemp,
                 config::kTextOnBlack);
  drawWeatherIcon(weather.icon, 146, 164);
  drawFittedText(condition_line, kCenterX, 202, 20, 200, &kWeatherGfxBody,
                 rgb(170, 190, 205));
}

void drawWindView(const services::weather::CurrentWeather& weather,
                  bool use_miles) {
  char speed_line[18];
  char unit_line[8];
  snprintf(speed_line, sizeof(speed_line), "%d",
           static_cast<int>(std::lround(weather.wind_speed)));
  snprintf(unit_line, sizeof(unit_line), "%s", use_miles ? "mph" : "kmh");

  drawCompass(kCenterX, 102, 76, weather.wind_dir_deg);
  drawFittedText(speed_line, 97, 195, 38, 70, &kWeatherGfxTemp,
                 config::kTextOnBlack);
  drawFittedText(unit_line, 148, 195, 22, 48, &kWeatherGfxBody,
                 rgb(170, 190, 205));
  drawFittedText(windCardinal(weather.wind_dir_deg), kCenterX, 154, 24, 80,
                 &kWeatherGfxBody, rgb(90, 190, 255));
}

void drawConditionView(const services::weather::CurrentWeather& weather,
                       bool use_miles) {
  char temp_line[12];
  formatTemp(temp_line, sizeof(temp_line), weather, use_miles);

  drawWeatherIcon(weather.icon, kCenterX, 88);
  drawFittedText(weather.condition, kCenterX, 156, 32, 220, &kWeatherGfxBody,
                 config::kTextOnBlack);
  drawFittedText(temp_line, 83, 196, 25, 70, &kWeatherGfxTemp,
                 rgb(255, 210, 0));
  drawWindArrow(139, 196, 16, weather.wind_dir_deg, rgb(90, 190, 255));
  drawFittedText(windCardinal(weather.wind_dir_deg), 174, 196, 18, 42,
                 &kWeatherGfxDetail, rgb(170, 190, 205));
}

void drawDetailGridView(const services::weather::CurrentWeather& weather,
                        bool use_miles) {
  char temp_line[12];
  char speed_line[18];
  formatTemp(temp_line, sizeof(temp_line), weather, use_miles);
  snprintf(speed_line, sizeof(speed_line), "%d %s",
           static_cast<int>(std::lround(weather.wind_speed)),
           use_miles ? "mph" : "kmh");

  const uint16_t outline = rgb(45, 75, 95);
  drawCircleTile(82, 72, 39, outline);
  drawCircleTile(158, 72, 39, outline);
  drawCircleTile(82, 158, 39, outline);
  drawCircleTile(158, 158, 39, outline);

  drawThermometer(58, 73, 44, rgb(255, 95, 75));
  drawFittedText(temp_line, 94, 73, 26, 48, &kWeatherGfxTemp,
                 config::kTextOnBlack);

  drawWindArrow(146, 72, 20, weather.wind_dir_deg, rgb(90, 190, 255));
  drawFittedText(windCardinal(weather.wind_dir_deg), 178, 72, 20, 34,
                 &kWeatherGfxBody, config::kTextOnBlack);

  drawWeatherIcon(weather.icon, 82, 145);
  drawFittedText(weather.condition, 82, 181, 14, 70, &kWeatherGfxDetail,
                 rgb(170, 190, 205));

  drawDayNightIcon(weather.is_day, 158, 145);
  drawFittedText(speed_line, 158, 181, 14, 70, &kWeatherGfxDetail,
                 rgb(170, 190, 205));
}

}  // namespace

void weatherDisplayLoading() {
  const TextLine lines[] = {
      {"Weather", 1.25f, &kWeatherGfxTitle},
      {"Fetching current", 1.05f, &kWeatherGfxBody},
  };
  drawTextBlock(config::kColorBlack, config::kTextOnBlack, lines,
                sizeof(lines) / sizeof(lines[0]));
}

void weatherDisplayError(const char* message) {
  const char* detail =
      (message != nullptr && message[0] != '\0') ? message : "Unavailable";
  const TextLine lines[] = {
      {"Weather", 1.2f, &kWeatherGfxTitle},
      {detail, 1.0f, &kWeatherGfxBody},
  };
  drawTextBlock(config::kColorBlack, config::kTextOnBlack, lines,
                sizeof(lines) / sizeof(lines[0]));
}

void weatherDisplayDraw(const services::weather::CurrentWeather& weather,
                        bool use_miles) {
  tft.fillScreen(config::kColorBlack);
  switch (s_weather_variant) {
    case 1:
      drawTemperatureView(weather, use_miles);
      break;
    case 2:
      drawWindView(weather, use_miles);
      break;
    case 3:
      drawConditionView(weather, use_miles);
      break;
    case 4:
      drawDetailGridView(weather, use_miles);
      break;
    case 0:
    default:
      drawSummaryView(weather, use_miles);
      break;
  }
  drawVariantDots();
  tft.setTextDatum(textdatum_t::top_left);
}

void weatherDisplayNextVariant(const services::weather::CurrentWeather& weather,
                               bool use_miles) {
  s_weather_variant = (s_weather_variant + 1) % kWeatherVariantCount;
  weatherDisplayDraw(weather, use_miles);
}

}  // namespace ui
