#include "screens/play.hpp"
#include "ui.hpp"

bool UpdateDrawPlay(raylib::Window &window) {
  window.ClearBackground(constants::kBackgroundColor);

  const float width = window.GetWidth();
  const float height = window.GetHeight();
  DrawCenteredText("GAME", constants::kTitleFontSize,
                   height / 2 - constants::kTitleFontSize / 2, width);

  return DrawButton(CenteredButton(height * 0.75f, width), "Back");
}
