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
        # Meson only offers c_std=c23 for Clang >= 18. pkgs.clangStdenv is
        # still Clang 16 on Darwin in nixos-24.11, so pin LLVM 18 explicitly.
        # https://mesonbuild.com/Reference-manual_returned_compiler.html
        llvm = pkgs.llvmPackages_18;
        clangStdenv = llvm.stdenv;
        nativeBuildInputs = with pkgs; [
          meson
          ninja
          pkg-config
          llvm.clang-tools # clang-format, clang-tidy (same LLVM as the compiler)
        ];
      in {
        packages.default = clangStdenv.mkDerivation {
          pname = "clox-two";
          version = "0.1.0";
          src = ./.;
          nativeBuildInputs = with pkgs; [ meson ninja pkg-config ];
          mesonBuildType = "release";
        };

        devShells.default = pkgs.mkShell.override { stdenv = clangStdenv; } {
          inherit nativeBuildInputs;
          # Ignore ~/.local pip Meson so the flake’s Meson/Clang pair stays consistent.
          PYTHONNOUSERSITE = "1";
          shellHook = ''
            export PYTHONNOUSERSITE=1
            echo "clox-two dev shell (C23 via clang $(clang --version | head -1))"
            echo "  meson setup build && meson compile -C build && meson test -C build"
          '';
        };
      });
}