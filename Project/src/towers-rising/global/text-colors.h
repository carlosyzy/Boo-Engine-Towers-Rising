#pragma once

// Target display colors (sRGB): Normal #000000, Positive #B64032, Negative #ACACAC.
// The UI shader writes linear RGB to an sRGB render target. Convert the
// palette here to avoid a second sRGB encoding washing out the text.
// String colors use the nearest 8-bit linear value; animated text keeps floats.
namespace TextColors {
static constexpr const char* White = "#ffffff";
static constexpr const char* Normal = "#000000";
static constexpr const char* Positive = "#770d08";
static constexpr const char* Negative = "#696969";
static constexpr float PositiveR = 0.467783796f;
static constexpr float PositiveG = 0.051269458f;
static constexpr float PositiveB = 0.031896033f;
static constexpr float NegativeR = 0.412542613f;
static constexpr float NegativeG = 0.412542613f;
static constexpr float NegativeB = 0.412542613f;
}
