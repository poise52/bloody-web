{
  description = "bloody-web — cross-platform desktop webview runtime in Blood 0.0.26";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    flake-utils.url = "github:numtide/flake-utils";
  };

  outputs = { self, nixpkgs, flake-utils }:
    let
      overlay = final: prev: {
        bloody-web = final.callPackage ./packaging/nix/bloody-web.nix { };
      };
    in
    {
      overlays.default = overlay;
    }
    // flake-utils.lib.eachDefaultSystem (system:
      let
        pkgs = import nixpkgs {
          inherit system;
          overlays = [ self.overlays.default ];
        };
        webkitDeps = with pkgs; [
          webkitgtk_4_1
          libsoup_3
          gtk3
          glib
          glib-networking
          gsettings-desktop-schemas
          openssl
        ];
        dataDirs = pkgs.lib.concatStringsSep ":" [
          "${pkgs.gsettings-desktop-schemas}/share/gsettings-schemas/${pkgs.gsettings-desktop-schemas.name}"
          "${pkgs.gtk3}/share"
          "${pkgs.glib}/share"
        ];
      in
      {
        packages = {
          default = pkgs.bloody-web;
          bloody-web = pkgs.bloody-web;
        };

        devShells.default = pkgs.mkShell {
          name = "bloody-web";
          packages = webkitDeps ++ (with pkgs; [
            pkg-config
            clang
            nodejs
            bun
            pnpm
            wrapGAppsHook3
          ]);
          LD_LIBRARY_PATH = pkgs.lib.makeLibraryPath webkitDeps;
          XDG_DATA_DIRS = dataDirs;
          shellHook = ''
            export LD_LIBRARY_PATH="${pkgs.lib.makeLibraryPath webkitDeps}''${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
            export XDG_DATA_DIRS="${dataDirs}''${XDG_DATA_DIRS:+:$XDG_DATA_DIRS}"
          '';
        };
      });
}
