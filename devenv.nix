# Dev environment (NixOS / Nix). Auto-loaded by direnv via .envrc, or run `devenv shell`.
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
      python3
      clang-tools
    ]
    ++ runtimeLibs;

  env.LD_LIBRARY_PATH = pkgs.lib.makeLibraryPath runtimeLibs;

  enterShell = ''
    export CC=gcc CXX=g++
    # emscripten from nixpkgs needs a writable cache
    export EM_CACHE="$HOME/.cache/emscripten"
  '';
}
