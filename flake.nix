{
  description = "clox-two: a two-pass bytecode VM for Lox (Crafting Interpreters)";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-24.11";
    flake-utils.url = "github:numtide/flake-utils";
  };

  outputs = { self, nixpkgs, flake-utils }:
    flake-utils.lib.eachDefaultSystem (system:
      let
        pkgs = import nixpkgs { inherit system; };
        # Clang 18+ accepts -std=c23; GCC 13 still wants c2x.
        # Prefer Clang so Meson's c_std=c23 maps cleanly.
        # https://mesonbuild.com/Reference-manual_returned_compiler.html#compilerhas_argument
        nativeBuildInputs = with pkgs; [
          meson
          ninja
          pkg-config
          clang_18
          clang-tools # clang-format, clang-tidy
        ];
      in {
        packages.default = pkgs.stdenv.mkDerivation {
          pname = "clox-two";
          version = "0.1.0";
          src = ./.;
          nativeBuildInputs = with pkgs; [ meson ninja pkg-config clang_18 ];
          # Force Clang for -std=c23.
          CC = "${pkgs.clang_18}/bin/clang";
          mesonBuildType = "release";
        };

        devShells.default = pkgs.mkShell {
          inherit nativeBuildInputs;
          CC = "${pkgs.clang_18}/bin/clang";
          shellHook = ''
            echo "clox-two dev shell (C23 via clang)"
            echo "  meson setup build && meson compile -C build && meson test -C build"
          '';
        };
      });
}