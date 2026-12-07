{
  description = "Огород против нежити — уязвимый SAST-тренажёр";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { self, nixpkgs }:
    let
      systems = [ "x86_64-linux" "aarch64-linux" "x86_64-darwin" "aarch64-darwin" ];
      forAll = f: nixpkgs.lib.genAttrs systems (s: f nixpkgs.legacyPackages.${s});
    in {
      devShells = forAll (pkgs: {
        default = pkgs.mkShell {
          packages = with pkgs; [
            gcc clang clang-tools    # сборка + scan-build
            ncurses
            cppcheck flawfinder semgrep
            gnumake
          ];
          # Отключаем hardening-обёртку компилятора NixOS: иначе fortify и
          # format-security закрыли бы уязвимости A1/A5 ещё при сборке, и
          # тренажёр потерял бы смысл. Снимаем именно на уровне shell.
          hardeningDisable = [ "fortify" "format" ];
          shellHook = ''
            echo "Огород против нежити: make run | make sast | make check"
          '';
        };
      });
    };
}
