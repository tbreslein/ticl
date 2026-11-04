{
  description = "ticl - Tommy's C library";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs =
    { nixpkgs, ... }:
    let
      systems = [
        "x86_64-linux"
        "aarch64-linux"
        "x86_64-darwin"
        "aarch64-darwin"
      ];
      forAllSystems = f: nixpkgs.lib.genAttrs systems (system: f nixpkgs.legacyPackages.${system});
    in
    {
      devShells = forAllSystems (pkgs: {
        # build the shell on clang's stdenv instead of dropping compilers into
        # the gcc one: then the wrapper hook sets up NIX_CFLAGS_COMPILE (glibc
        # headers) for clang and gcc alike. On darwin clang is the default
        # stdenv anyway, so this changes nothing there.
        default = (pkgs.mkShell.override { stdenv = pkgs.clangStdenv; }) {
          packages = with pkgs; [
            clang-tools # clangd, clang-tidy, clang-format (clang itself comes from the stdenv)
            gcc
            gnumake
          ];
        };
      });
    };
}
