{ lib
, stdenv
, clang
, pkg-config
, wrapGAppsHook3
, gtk3
, webkitgtk_4_1
, libsoup_3
, glib
, glib-networking
, gsettings-desktop-schemas
, openssl
}:

stdenv.mkDerivation (finalAttrs: {
  pname = "bloody-web";
  version = "0.1.0";

  src = ../..;

  nativeBuildInputs = [
    clang
    pkg-config
    wrapGAppsHook3
  ];

  buildInputs = [
    gtk3
    webkitgtk_4_1
    libsoup_3
    glib
    glib-networking
    gsettings-desktop-schemas
    openssl
  ];

  dontWrapGApps = true;

  buildPhase = ''
    runHook preBuild
    mkdir -p build
    clang -std=c23 -O3 -fPIC -shared \
      $(pkg-config --cflags gtk+-3.0 webkit2gtk-4.1) \
      web_host/native/bw_linux.c \
      $(pkg-config --libs gtk+-3.0 webkit2gtk-4.1) \
      -o build/libbw_linux.so
    runHook postBuild
  '';

  installPhase = ''
    runHook preInstall
    mkdir -p $out/lib $out/share/bloody-web
    install -m 0755 build/libbw_linux.so $out/lib/libbw_linux.so
    cp -R web_core web_host cli sdk $out/share/bloody-web/
    runHook postInstall
  '';

  meta = {
    description = "Cross-platform desktop webview runtime in Blood 0.0.26";
    homepage = "https://github.com/poise52/bloody-web";
    license = lib.licenses.mit;
    platforms = lib.platforms.unix;
  };
})
