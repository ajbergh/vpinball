// license:GPLv3+

#pragma once

#include "core/Settings.h"
#include "core/SettingsService.h"

#include <cmath>
#include <format>
#include <string>

namespace VPX::InGameUI::Units
{

constexpr float kCmPerInch = 2.54f;

inline bool IsImperial(const Settings& settings) { return settings.GetPlayer_Units() == 1; }
inline bool IsImperial() { return IsImperial(g_settingsService.GetActiveSettings()); }

inline float CmToDisplay(const float cm, const bool imperial) { return imperial ? cm / kCmPerInch : cm; }
inline float DisplayToCm(const float value, const bool imperial) { return imperial ? value * kCmPerInch : value; }
inline float DisplayScale(const bool imperial) { return imperial ? 1.f / kCmPerInch : 1.f; }
inline const char* UnitName(const bool imperial) { return imperial ? "in" : "cm"; }

// ImGui slider format string, e.g. "%4.1f cm" or "%4.1f in".
inline std::string FloatFormat(const bool imperial, const int digits = 1, const bool width = true)
{
   return std::format("%{}.{}f {}", width ? 4 : 0, digits, UnitName(imperial));
}

// Formats a value already expressed in the display unit.
inline std::string FormatDisplay(float value, const bool imperial, const bool plus = false, const int digits = 1)
{
   if (std::fabs(value) < 0.5f * std::pow(10.f, -digits))
      value = 0.f;
   std::string number = std::format("{:.{}f}", value, digits);
   if (plus && value >= 0.f)
      number = "+" + number;
   return number + " " + UnitName(imperial);
}

// Formats a value stored in centimeters using the active display unit.
inline std::string FormatCm(const float cm, const bool imperial, const bool plus = false, const int digits = 1)
{
   return FormatDisplay(CmToDisplay(cm, imperial), imperial, plus, digits);
}

// Step in display units for offsets/camera/window/player lengths.
inline float LengthStepDisplay(const bool imperial) { return imperial ? 0.1f : 0.5f; }
// Step in display units for the screen diagonal.
inline float DiagonalStepDisplay(const bool imperial) { return imperial ? 0.5f : 1.f; }

}
