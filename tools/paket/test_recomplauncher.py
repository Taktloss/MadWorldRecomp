#!/usr/bin/env python3
"""Prueft das RecompLauncher-Manifest eines fertigen Pakets.

Aufruf: test_recomplauncher.py <Paketordner> [--version v0.1.5] [--schema-file DATEI]

Das Manifest muss gegen das Schema passen, das es selbst nennt. Die Belegungen werden mit
control_logic.h im Paket verglichen; die Cheat-Schalter muessen in den Laufzeitobjekten
und im Manifest stehen. Pakete aelter als v0.1.5 werden uebersprungen.
"""
import argparse
import csv
import json
import re
import sys
import urllib.request
from pathlib import Path

# Einstellungen, die mit v0.1.5 dazukamen; die Basis-Einstellungen muessen bleiben.
SETTINGS = {
    "resolution", "aspect", "display_mode", "picture_fps", "vsync", "show_fps", "smaa", "fsr1",
    "sharpness", "hd_textures", "own_textures", "gamepad_layout", "keyboard_bindings",
    "gamepad_shown", "gamepad_modern", "audio_master", "audio_music", "audio_sound_effects",
    "audio_ui", "audio_voices", "audio_remote_speaker", "audio_mute", "cheat_health",
    "cheat_lives", "cheat_saw", "cheat_weak", "start_menu", "skip_strap_screen", "menu_language",
    "game_language",
}
CHEATS = {
    "cheat_health": "--cheat-health",
    "cheat_lives": "--cheat-lives",
    "cheat_saw": "--cheat-saw",
    "cheat_weak": "--cheat-weak",
}
BINDINGS = ("keyboard_bindings", "gamepad_shown", "gamepad_modern")
GROUPS = {"Audio", "Cheats", "Controls", "Frame rate", "Language", "Picture", "Startup", "Textures"}


class CheckError(Exception):
    pass


def require(condition, message):
    if not condition:
        raise CheckError(message)


def newer_than_014(version):
    if not version:
        return True
    match = re.match(r"^v?(\d+)\.(\d+)\.(\d+)", version.strip())
    return not match or tuple(map(int, match.groups())) >= (0, 1, 5)


def load_schema(manifest, schema_file):
    if schema_file:
        return json.loads(Path(schema_file).read_text(encoding="utf-8"))
    url = manifest.get("$schema")
    require(isinstance(url, str) and url, "recomplauncher.json nennt kein $schema")
    request = urllib.request.Request(url, headers={"User-Agent": "MadWorldRecomp-Paketpruefung"})
    try:
        with urllib.request.urlopen(request, timeout=30) as response:
            return json.loads(response.read().decode("utf-8"))
    except Exception as error:
        raise CheckError(f"Schema {url} laesst sich nicht laden: {error}")


def validate_schema(manifest, schema_file):
    try:
        import jsonschema
    except ImportError as error:
        raise CheckError("Python-Modul jsonschema fehlt (python -m pip install jsonschema)") from error
    schema = load_schema(manifest, schema_file)
    validator = jsonschema.validators.validator_for(schema)(schema)
    validator.check_schema(schema)
    errors = sorted(validator.iter_errors(manifest), key=lambda item: list(item.path))
    for error in errors[:10]:
        where = "/".join(str(part) for part in error.path) or "(Wurzel)"
        print(f"Schema-Fehler {where}: {error.message}")
    require(not errors, f"{len(errors)} Schema-Fehler im RecompLauncher-Manifest")


def load_actions(package):
    path = package / "quellen/engine/wiicompiled/runtime/include/control_logic.h"
    require(path.is_file(), f"control_logic.h fehlt im Paket: {path}")
    text = path.read_text(encoding="utf-8")
    block = re.search(r"inline constexpr std::array<Action,\s*(\d+)>\s+kActions\s*=\s*\{\{(.*?)\}\};", text, re.S)
    require(block, "kActions in control_logic.h nicht gefunden")
    count = int(block.group(1))
    actions = {}
    for line in block.group(2).splitlines():
        line = line.strip()
        if not line.startswith("{"):
            continue
        fields = next(csv.reader([line[1:].rsplit("}", 1)[0].strip().rstrip(",")], quotechar='"', skipinitialspace=True))
        require(len(fields) == 6, f"kActions-Zeile hat {len(fields)} Felder: {line}")
        key, label, _control, shown, modern, keyboard = (field.strip() for field in fields)
        actions[key] = (label, shown, modern, keyboard)
    require(len(actions) == count, f"kActions: {len(actions)} statt {count} Aktionen gelesen")
    return actions


def check_manifest(manifest, package):
    require(manifest.get("format") == 1, "Manifest hat nicht Format 1")
    require(manifest.get("name") == "MadWorld Recomp", "Manifest hat nicht den Namen MadWorld Recomp")
    require(manifest.get("repo") == "Taktloss/MadWorldRecomp", "Manifest nennt nicht Taktloss/MadWorldRecomp")

    inputs = {item.get("id"): item for item in manifest.get("inputs", [])}
    require("game" in inputs, "Manifest hat keine Spiel-Eingabe")
    require("RZZP8P" in (inputs.get("game", {}).get("check", {}).get("ids") or []), "Spiel-Eingabe prueft nicht auf RZZP8P")
    require("keys" in inputs and inputs["keys"].get("role") == "key" and inputs["keys"].get("optional") is True,
            "optionale Schluessel-Eingabe fehlt")

    prepare, start = manifest.get("prepare", {}), manifest.get("start", {})
    programs = {"MadWorld.exe", "MadWorld-x86_64.AppImage"}
    require(programs <= set(prepare.get("program", [])), "prepare.program kennt die Windows-/Linux-Programme nicht")
    require(programs <= set(start.get("program", [])), "start.program kennt die Windows-/Linux-Programme nicht")
    require(set(prepare.get("args", [])) >= {"--prepare", "--game={input:game}", "--keys={input:keys}", "--data={data}"},
            "prepare.args passt nicht zu RecompLauncher")
    require(prepare.get("keeps_copy") is True, "prepare.keeps_copy fehlt")
    require(set(prepare.get("done", [])) >= {"{data}/spiel/fassung.txt", "{data}/work/disc/sys/main.dol"},
            "prepare.done kennt die fertigen Dateien nicht")
    require(start.get("args") == ["--data={data}"] and start.get("opens") == "game",
            "start.args/opens passt nicht zu RecompLauncher")

    settings = {item.get("id"): item for item in manifest.get("settings", [])}
    missing = sorted(SETTINGS - set(settings))
    require(not missing, "Einstellungen fehlen: " + ", ".join(missing))
    groups = {item.get("group") for item in settings.values()}
    require(GROUPS <= groups, "Einstellungsgruppen fehlen: " + ", ".join(sorted(GROUPS - groups)))

    layout = {choice.get("set", {}).get("controls/layout") for choice in settings["gamepad_layout"].get("choices", [])}
    require({'"shown"', '"modern"'} <= layout, "Gamepad-Layout kennt nicht 'shown' und 'modern'")
    require(settings["gamepad_layout"].get("defaults", {}).get("controls/layout") == '"shown"',
            "Gamepad-Layout startet nicht mit 'shown'")

    for name, when in (("gamepad_shown", '"shown"'), ("gamepad_modern", '"modern"')):
        require(settings[name].get("when") == {"controls/layout": when}, f"{name} haengt nicht am Gamepad-Layout {when}")
    require(not settings["keyboard_bindings"].get("when"), "keyboard_bindings haengt unerwartet am Gamepad-Layout")

    actions = load_actions(package)
    for name, column in (("keyboard_bindings", 3), ("gamepad_shown", 1), ("gamepad_modern", 2)):
        bindings = settings[name].get("bindings", {})
        rows = bindings.get("actions", [])
        require(len(rows) == len(actions), f"{name} hat {len(rows)} statt {len(actions)} Aktionen")
        defaults = settings[name].get("defaults", {})
        for row in rows:
            key = (row.get("key") or "").split("_", 1)[-1]
            require(key in actions, f"{name} nennt unbekannte Aktion {row.get('key')}")
            label = actions[key][0]
            require(row.get("label") == label, f"{name}.{key}: Beschriftung passt nicht zu control_logic.h")
            require(defaults.get(row.get("key")) == actions[key][column],
                    f"{name}.{key}: Vorgabe {defaults.get(row.get('key'))!r} != {actions[key][column]!r}")

    for name, flag in CHEATS.items():
        item = settings[name]
        require(item.get("in") == "args", f"{name} laeuft nicht ueber Argumente")
        choices = item.get("choices", [])
        require(choices and choices[0].get("label") == "Off" and choices[0].get("args") == [],
                f"{name} ist nicht standardmaessig aus")
        on = [choice for choice in choices if choice.get("label") == "On"]
        require(len(on) == 1 and on[0].get("args") == [flag], f"{name} uebergibt nicht {flag}")
        require(not item.get("defaults"), f"{name} hat eine Vorgabe")

    folders = manifest.get("folders", {})
    require({"game", "logs", "mods", "textures"} <= set(folders), "Ordner game/logs/mods/textures fehlen")
    action_ids = {item.get("id") for item in manifest.get("actions", [])}
    require({"mods", "textures"} <= action_ids, "Knoepfe fuer Mods/Texturen fehlen")

    library = package / "lib"
    require(library.is_dir(), "lib-Ordner mit den Laufzeitobjekten fehlt")
    objects = [path for path in sorted(library.iterdir()) if path.suffix in (".obj", ".o")]
    blobs = [path.read_bytes() for path in objects]
    require(blobs, "keine Laufzeitobjekte in lib")
    tokens = [*CHEATS.values(), "Wheel Up", "Wheel Down"]
    absent = [token for token in tokens if not any(token.encode() in blob for blob in blobs)]
    require(not absent, "neue Laufzeitfunktionen fehlen in den Objekten: " + ", ".join(absent))

    return len(manifest.get("settings", [])), len(actions), len(CHEATS)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("paket", type=Path, help="entpacktes Paket")
    parser.add_argument("--version", default="", help="Paketfassung, z.B. v0.1.5")
    parser.add_argument("--schema-file", type=Path, help="Schema aus einer Datei statt aus dem Netz")
    args = parser.parse_args()

    if not newer_than_014(args.version):
        print(f"RecompLauncher-Pruefung uebersprungen: {args.version} ist aelter als v0.1.5")
        return 0
    package = args.paket.resolve()
    manifest_path = package / "recomplauncher.json"
    if not manifest_path.is_file():
        raise CheckError(f"RecompLauncher-Manifest fehlt: {manifest_path}")
    try:
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as error:
        raise CheckError(f"recomplauncher.json ist kein gueltiges JSON: {error}") from error

    validate_schema(manifest, args.schema_file)
    settings, actions, cheats = check_manifest(manifest, package)
    print(f"RecompLauncher-Manifest in Ordnung: {settings} Einstellungen, {actions} Aktionen, {cheats} Cheats")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except CheckError as error:
        print(f"FEHLER: {error}", file=sys.stderr)
        sys.exit(1)
