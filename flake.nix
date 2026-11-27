{
  description = "OC LAB2 - Cache Simulator";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { nixpkgs, ... }:
    let
      pkgs = nixpkgs.legacyPackages.x86_64-linux;
    in
    {
      devShells.x86_64-linux.default = pkgs.mkShell {
        # Makefile compiles with -O0, which triggers _FORTIFY_SOURCE warnings in Nix's gcc wrapper.
        hardeningDisable = [ "fortify" "fortify3" ];
        packages = with pkgs; [
          gcc
          gnumake
          diffutils
          gdb
          valgrind
        ];
      };
    };
}
