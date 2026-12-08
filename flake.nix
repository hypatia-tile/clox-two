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
        # Clang 18 accepts -std=c23; GCC 13 still exposes c2x to Meson.
        # https://mesonbuild.com/Reference-manual_returned_compiler.html
        clangStdenv = pkgs.clangStdenv;
        # Lean from nixos-24.11 (v4.10.0); keep in sync with formal/lean-toolchain.
        leanPkgs = [ pkgs.lean4 ];
        nativeBuildInputs = with pkgs; [
          meson
          ninja
          pkg-config
          clang-tools # clang-format, clang-tidy
        ] ++ leanPkgs;
      in {
        packages.default = clangStdenv.mkDerivation {
          pname = "clox-two";
          version = "0.1.0";
          src = ./.;
          nativeBuildInputs = with pkgs; [ meson ninja pkg-config ];
          mesonBuildType = "release";
        };

        # Lean formal package is built with Lake inside the dev shell for now:
        #   nix develop -c bash -lc 'cd formal && lake build'
        # A dedicated flake package/check can land with CI in a later phase.

        devShells.default = pkgs.mkShell.override { stdenv = clangStdenv; } {
          inherit nativeBuildInputs;
          # Ignore ~/.local pip Meson so the flake’s Meson/Clang pair stays consistent.
          PYTHONNOUSERSITE = "1";
          shellHook = ''
            export PYTHONNOUSERSITE=1
            echo "clox-two dev shell (C23 via clang $(clang --version | head -1); Lean $(lean --version | head -1))"
            echo "  meson setup build && meson compile -C build && meson test -C build"
            echo "  (cd formal && lake build)"
          '';
        };
      });
}
