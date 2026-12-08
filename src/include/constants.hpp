#ifndef CONSTANTS_HPP_
#define CONSTANTS_HPP_

#include "Color.hpp"
#include <raylib.h>

namespace constants {

constexpr int kWindowWidth = 1280;
constexpr int kWindowHeight = 720;
constexpr const char *kWindowTitle = "Hamster Heist";
constexpr unsigned int kWindowFlags = FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT;
constexpr int kTargetFps = 60;

constexpr float kLetterSpacing = 2.0f; // raylib defaults to 0, which packs glyphs together
constexpr int kTitleFontSize = 60;
constexpr int kLabelFontSize = 24;

inline const raylib::Color kTextColor = raylib::Color::RayWhite();
inline const raylib::Color kBackgroundColor(30, 32, 44);
inline const raylib::Color kButtonColor(58, 62, 84);
inline const raylib::Color kButtonHoverColor(88, 98, 138);

constexpr float kButtonWidth = 260;
constexpr float kButtonHeight = 60;
constexpr float kButtonGap = 18;

} // namespace constants

#endif
