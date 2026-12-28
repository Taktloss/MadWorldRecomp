#!/usr/bin/env python3
"""Sammelt die Lizenztexte aller Teile eines Pakets. Aufruf: lizenzen.py <linux|windows> <Paketordner> [<Ordner mit Systemlizenzen>]"""
import shutil, sys
from pathlib import Path

NUGET = Path.home() / ".nuget/packages"
RUNTIME = Path("engine/wiicompiled/runtime")


def main(system, package, extra=None):
    target = Path(package) / "lizenzen"
    target.mkdir(exist_ok=True)
    platform = "linux-x64" if system == "linux" else "win-x64"
    deps = Path("work/paket/deps")
    texts = {
        "wiicompiled": Path("LICENSE"), "aurora": Path("ref/aurora-wiicompiled/LICENSE"), "FSR1": Path("engine/wiicompiled/licenses/FSR1.txt"),
        "Roboto": Path("engine/wiicompiled/licenses/Roboto-OFL.txt"),
        "dotnet": NUGET / f"microsoft.netcore.app.runtime.{platform}/9.0.21/LICENSE.TXT",
        "dotnet-Teile": NUGET / f"microsoft.netcore.app.runtime.{platform}/9.0.21/THIRD-PARTY-NOTICES.TXT",
        "cryptopp": RUNTIME / "third_party/cryptopp/License.txt", "libco": RUNTIME / "third_party/libco/LICENSE", "pugixml": RUNTIME / "third_party/pugixml/LICENSE.md",
        "smaa": RUNTIME / "third_party/smaa/LICENSE.txt", "toml11": RUNTIME / "third_party/toml11/LICENSE",
        "abseil": deps / "abseil-cpp-src/LICENSE", "fmt": deps / "fmt-src/LICENSE", "freetype": deps / "freetype-src/LICENSE.TXT", "freetype-FTL": deps / "freetype-src/docs/FTL.TXT",
        "imgui": deps / "imgui-src/LICENSE.txt", "mbedtls": deps / "mkw_mbedtls_upstream-src/LICENSE", "libpng": deps / "png-src/LICENSE", "SDL3": deps / "sdl-src/LICENSE.txt",
        "tracy": deps / "tracy-src/LICENSE", "xxhash": deps / "xxhash-src/LICENSE", "zlib-ng": deps / "zlib-src/LICENSE.md", "zstd": deps / "zstd-src/LICENSE",
    }
    # steckt in SDL
    texts["SDL-hidapi"] = Path("engine/wiicompiled/licenses/SDL-hidapi.txt")
    if system == "linux":
        text = Path("tools/paket/lizenzen/mpl/MPL-2.0.txt").read_text(encoding="utf-8")
        (target / "cacert.txt").write_text("cacert.pem: Stammzertifikate aus Mozilla Firefox, https://curl.se/docs/caextract.html, MPL-2.0. Die Datei ist selbst der Quelltext.\n\n" + text, encoding="utf-8")
    for name, source in texts.items(): shutil.copy(source, target / f"{name}.txt")
    for source in Path("tools/paket/lizenzen").glob("*.txt"):
        if system == "linux" or source.name != "appimage.txt": shutil.copy(source, target / source.name)
    if extra:
        for source in Path(extra).iterdir(): shutil.copy(source, target / (source.name if source.suffix == ".txt" else source.name + ".txt"))
    print(len(list(target.iterdir())), "Lizenzdateien")


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]) if len(sys.argv) in (3, 4) and sys.argv[1] in ("linux", "windows") else __doc__)
