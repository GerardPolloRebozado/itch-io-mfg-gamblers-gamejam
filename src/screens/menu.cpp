#include "screens/menu.hpp"
#include "ui.hpp"

enum class Screen { kMenu, kSettings };

MenuAction UpdateDrawMenu(raylib::Window &window) {
  static Screen screen = Screen::kMenu;

  window.ClearBackground(constants::kBackgroundColor);

  const float width = window.GetWidth();
  const float height = window.GetHeight();

  switch (screen) {
  case Screen::kMenu: {
    DrawCenteredText("Game", constants::kTitleFontSize, height / 5, width);

    const float firstButtonY = height / 2 - constants::kButtonHeight;
    const float step = constants::kButtonHeight + constants::kButtonGap;
    const bool play = DrawButton(CenteredButton(firstButtonY, width), "Play");
    const bool settings =
        DrawButton(CenteredButton(firstButtonY + step, width), "Settings");
    const bool exit =
        DrawButton(CenteredButton(firstButtonY + 2 * step, width), "Exit");

    if (play) {
      return MenuAction::kPlay;
    }
    if (exit) {
      return MenuAction::kExit;
    }
    if (settings) {
      screen = Screen::kSettings;
    }
    break;
  }
  case Screen::kSettings:
    DrawCenteredText("Settings", constants::kTitleFontSize, height / 4, width);
    DrawCenteredText("No settings yet!", constants::kLabelFontSize, height / 2,
                     width);
    if (DrawButton(CenteredButton(height * 0.65f, width), "Back")) {
      screen = Screen::kMenu;
    }
    break;
  }

  return MenuAction::kNone;
}
