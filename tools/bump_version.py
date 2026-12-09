#!/usr/bin/env python3
"""Bump sincronizado de version: codigo + manifiesto, de un solo paso.

Uso:
  python3 tools/bump_version.py 1.7.0 --notes "Que trae la version nueva"
  python3 tools/bump_version.py 1.7.0 --notes "..." --presets-rev 2

Regla de oro: kPluginVersion (Source/PluginProcessor.h) y pluginVersion
(xv_updates.json) tienen que quedar IGUALES en cada publicacion:

  - Los plugins con la version vieja ven remote > local y muestran la
    tarjeta "Nueva version disponible" al abrir.
  - El build nuevo queda igual al manifiesto -> no se avisa a si mismo.
  - El workflow build_plugins.yml etiqueta la Release con
    v<pluginVersion> y sube los instaladores ahi.

La guarda en .github/workflows/build_plugins.yml falla si se descuadran.
"""

import argparse
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
HDR = ROOT / "Source" / "PluginProcessor.h"
MAN = ROOT / "xv_updates.json"

SEMVER = re.compile(r"^\d+\.\d+\.\d+$")
HDR_RE = re.compile(r'(kPluginVersion\s*=\s*")([^"]+)(")')
MAN_VER_RE = re.compile(r'("pluginVersion"\s*:\s*")((?:\\.|[^"\\])*)(")')
MAN_NOTES_RE = re.compile(r'("updateNotes"\s*:\s*")((?:\\.|[^"\\])*)(")')
MAN_REV_RE = re.compile(r'("presetsRevision"\s*:\s*)(\d+)')


def die(msg: str) -> None:
    print(f"ERROR: {msg}", file=sys.stderr)
    sys.exit(1)


def tuple_of(v: str):
    return tuple(int(x) for x in v.split("."))


def main() -> None:
    ap = argparse.ArgumentParser(description="Bump sincronizado de version (codigo + xv_updates.json)")
    ap.add_argument("version", help="Nueva version semver, p. ej. 1.7.0")
    ap.add_argument("--notes", default=None,
                    help="Texto nuevo de updateNotes (lo que muestra la tarjeta de aviso)")
    ap.add_argument("--presets-rev", type=int, default=None,
                    help="Nuevo presetsRevision (solo si cambiaron los presets)")
    args = ap.parse_args()

    if not SEMVER.match(args.version):
        die(f"version invalida '{args.version}' (formato X.Y.Z)")
    if args.notes is not None and not args.notes.strip():
        die("--notes no puede quedar vacio")

    hdr = HDR.read_text(encoding="utf-8")
    m = HDR_RE.search(hdr)
    if m is None:
        die(f"no encontre kPluginVersion en {HDR}")
    old_hdr = m.group(2)

    man_text = MAN.read_text(encoding="utf-8")
    mv = MAN_VER_RE.search(man_text)
    if mv is None:
        die(f"no encontre pluginVersion en {MAN}")
    old_man = bytes(mv.group(2), "utf-8").decode("unicode_escape") if "\\" in mv.group(2) else mv.group(2)

    if old_hdr != old_man:
        die(f"ya hay un descuadre previo: codigo={old_hdr} manifiesto={old_man}")
    if tuple_of(args.version) <= tuple_of(old_hdr):
        die(f"la nueva version ({args.version}) tiene que ser mayor que {old_hdr}")
    if args.version == old_hdr:
        die(f"el plugin ya esta en {old_hdr}")

    # Codigo
    HDR.write_text(hdr[: m.start(2)] + args.version + hdr[m.end(2):], encoding="utf-8")

    # Manifiesto (edicion textual para no reformatar el JSON entero)
    man_text = MAN_VER_RE.sub(lambda mm: mm.group(1) + args.version + mm.group(3), man_text, count=1)
    if args.notes is not None:
        escaped = json.dumps(args.notes, ensure_ascii=False)
        # json.dumps agrega las comillas; el grupo ya las incluye en los bordes
        man_text = MAN_NOTES_RE.sub(
            lambda mm: mm.group(1) + escaped[1:-1] + mm.group(3), man_text, count=1)
    if args.presets_rev is not None:
        man_text = MAN_REV_RE.sub(lambda mm: mm.group(1) + str(args.presets_rev), man_text, count=1)

    # Validar que el manifiesto sigue siendo JSON valido con lo editado
    try:
        json.loads(man_text)
    except Exception as e:  # noqa: BLE001
        die(f"xv_updates.json quedo invalido tras la edicion: {e}")

    MAN.write_text(man_text, encoding="utf-8")

    print(f"kPluginVersion : {old_hdr} -> {args.version}")
    print(f"pluginVersion  : {old_man} -> {args.version}  (manifiesto)")
    if args.notes is not None:
        print(f"updateNotes    : {args.notes}")
    if args.presets_rev is not None:
        print(f"presetsRevision: -> {args.presets_rev}")
    print("Listo. Commitea los tres cambios juntos (codigo + manifiesto).")


if __name__ == "__main__":
    main()
