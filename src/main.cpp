#include "constants.hpp"
#include "screens/menu.hpp"
#include "screens/play.hpp"
#include <raylib-cpp.hpp>

#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>
#endif

bool UpdateDrawFrame(raylib::Window &window) {
  enum class Screen { kMenu, kPlay };
  static Screen screen = Screen::kMenu;
  bool quit = false;

  window.BeginDrawing();
  switch (screen) {
  case Screen::kMenu: {
    const MenuAction action = UpdateDrawMenu(window);
    if (action == MenuAction::kPlay) {
      screen = Screen::kPlay;
    } else if (action == MenuAction::kExit) {
      quit = true;
    }
    break;
  }
  case Screen::kPlay:
    if (UpdateDrawPlay(window)) {
      screen = Screen::kMenu;
    }
    break;
  }
  window.DrawFPS(10, 10);
  window.EndDrawing();
  return quit;
}

int main() {
  raylib::Window window(constants::kWindowWidth, constants::kWindowHeight,
                        constants::kWindowTitle, constants::kWindowFlags);
  raylib::AudioDevice audio;

#if defined(PLATFORM_WEB)
  emscripten_set_main_loop_arg(
      [](void *arg) {
        if (UpdateDrawFrame(*static_cast<raylib::Window *>(arg))) {
          emscripten_cancel_main_loop();
        }
      },
      &window, 0, 1);
#else
  window.SetTargetFPS(constants::kTargetFps);
  while (!window.ShouldClose()) { // ESC or the window close button
    if (UpdateDrawFrame(window)) {
      break;
    }
  }
#endif

  return 0;
}
