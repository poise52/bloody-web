class BloodyWeb < Formula
  desc "Cross-platform desktop webview runtime written in Blood"
  homepage "https://github.com/poise52/bloody-web"
  version "0.1.0"
  license "MIT"

  on_macos do
    if Hardware::CPU.arm?
      url "https://github.com/poise52/bloody-web/releases/download/v#{version}/bloody-web-macos-arm64"
      sha256 "0000000000000000000000000000000000000000000000000000000000000000"
    else
      url "https://github.com/poise52/bloody-web/releases/download/v#{version}/bloody-web-macos-x86_64"
      sha256 "0000000000000000000000000000000000000000000000000000000000000000"
    end
  end

  on_linux do
    depends_on "gtk+3"
    depends_on "webkitgtk"

    if Hardware::CPU.arm?
      url "https://github.com/poise52/bloody-web/releases/download/v#{version}/bloody-web-linux-arm64"
      sha256 "0000000000000000000000000000000000000000000000000000000000000000"
    else
      url "https://github.com/poise52/bloody-web/releases/download/v#{version}/bloody-web-linux-x86_64"
      sha256 "0000000000000000000000000000000000000000000000000000000000000000"
    end
  end

  livecheck do
    url :stable
    strategy :github_latest
  end

  def install
    asset = Dir["bloody-web-*"].first
    odie "bloody-web release binary not found" if asset.nil?
    bin.install asset => "bloody-web"
  end

  test do
    assert_predicate bin/"bloody-web", :executable?
  end
end
