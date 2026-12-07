{ pkgs, ... }:
let
  mingw = pkgs.pkgsCross.mingw-msvcrt-x86_64;
  runtimeLibs = with pkgs; [
    libGL
    libx11
    libxcursor
    libxrandr
    libxinerama
    libxi
    libxext
    wayland
    libxkbcommon
    alsa-lib
  ];
in
{
  packages =
    with pkgs;
    [
      cmake
      ninja
      gcc
      pkg-config
      emscripten
      mingw.buildPackages.gcc
      zip
      clang-tools
    ]
    ++ runtimeLibs;

  env.LD_LIBRARY_PATH = pkgs.lib.makeLibraryPath runtimeLibs;

  enterShell = ''
    export CC=gcc CXX=g++
    export EM_CACHE="$HOME/.cache/emscripten"
  '';
}
