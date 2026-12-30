#!/usr/bin/env python3
"""Package the Switch 2 web-builder payload (Emerald NX2).

    python switch_port/web/build_switch_payload.py \\
        --recipe switch_port/web-work/emerald3ds-it.recipe \\
        --game-nro switch_port/dist-BPEI-v060-final/switch/emerald-nx2/emerald-game.nro \\
        --loader-nro switch_port/dist-BPEI-v060-final/switch/emerald-nx2/emerald-nx2.nro \\
        --version 0.6.1-NX2-r1 --out switch_port/web-dist

Writes <out>/Emerald3DS-WebPayload.zip and <out>/web-manifest.json (the file
names the upstream web builder and website already use). It is
tools/build_web_payload.py with the Switch's executables in place of the
3DS's: the manifest's schema (webmanifest.py) is unchanged, so its two
executable slots are

    assets.threeDsx  ->  the language's game, emerald-game.nro
    assets.smdh      ->  the loader, emerald-nx2.nro (the same for every language)

and "install" lists what goes on the SD card (switch/emerald-nx2). The payload
has one variant per language: the first --lang given is the default one
(payload/), the others are subfolders (payload/<code>/).

Like upstream's payload it never holds a ROM, a data pack or anything
extracted from the game: only the NROs, the recipe (instructions that rebuild
the data pack from the player's own ROM, plus a few KiB of literal bytes that
are the port's own), the voxel generators and the builder package.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "builder"))

import build_web_payload as upstream  # noqa: E402
from emerald3ds_builder import __version__ as BUILDER_VERSION, pak  # noqa: E402
from emerald3ds_builder.recipe import Recipe  # noqa: E402
from emerald3ds_builder.rom import SUPPORTED_PROFILES, unsupported_profile  # noqa: E402
from emerald3ds_builder.webmanifest import (ENTRYPOINT, KIND, MANIFEST_NAME, PAYLOAD_NAME,  # noqa: E402
                                            SCHEMA_VERSION, validate)

GAME_NRO = "emerald-game.nro"
LOADER_NRO = "emerald-nx2.nro"
RECIPE = "emerald3ds.recipe"
INSTALL_DIR = "switch/emerald-nx2"
INSTALL_FILES = [LOADER_NRO, GAME_NRO, "emerald3ds.pak"]


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def collect(variants: list[tuple[str, Path, Path]], loader: Path, voxelgen: Path | None) -> dict[str, bytes]:
    """{zip path: bytes}. `variants` are (code, recipe, game nro); the first is
    the default variant, at payload/ itself."""
    files: dict[str, bytes] = {"payload/" + LOADER_NRO: loader.read_bytes()}
    for index, (code, recipe, game) in enumerate(variants):
        base = "payload/" if index == 0 else "payload/%s/" % code
        files[base + GAME_NRO] = game.read_bytes()
        files[base + RECIPE] = recipe.read_bytes()
        # The engine files the game opens from data/ (not in the pack): they
        # belong to this language's build, next to its NRO.
        data = game.parent / "data"
        abi_file = data / "engine" / "abi.bin"
        if not (data / "boot.txt").is_file() or not abi_file.is_file():
            raise ValueError("no engine data folder next to %s" % game)
        abi = int.from_bytes(abi_file.read_bytes(), "little")
        wanted = Recipe.from_bytes(files[base + RECIPE]).engine_abi
        if abi != wanted:
            raise ValueError("%s: data/ is ABI %08x, the recipe wants %08x" % (code, abi, wanted))
        for path in sorted(data.rglob("*")):
            if path.is_file():
                files[base + "data/" + path.relative_to(data).as_posix()] = path.read_bytes()
        if index:
            files[base + LOADER_NRO] = files["payload/" + LOADER_NRO]
    if voxelgen is not None and voxelgen.is_dir():
        for path in sorted(voxelgen.rglob("*")):
            if path.is_file() and "__pycache__" not in path.parts and path.suffix not in (".pyc", ".pyo"):
                files["payload/voxelgen/" + path.relative_to(voxelgen).as_posix()] = path.read_bytes()
    for path in sorted(upstream.PACKAGE.glob("*.py")):
        if path.name not in upstream.PACKAGE_EXCLUDE:
            files["python/emerald3ds_builder/" + path.name] = path.read_bytes()
    for src, dst in upstream.LICENSES:
        path = ROOT / src
        if not path.is_file():
            path = ROOT / "public" / src
        if path.is_file():
            files["licenses/" + dst] = path.read_bytes()
    return files


def make_manifest(files: dict[str, bytes], variants: list[tuple[str, Path, Path]], version: str) -> dict:
    def ref(path: str, release_asset: str | None = None) -> dict:
        out = {"path": path, "sha256": sha256(files[path]), "size": len(files[path])}
        if release_asset is not None:
            out["releaseAsset"] = release_asset
        return out

    def assets(code: str, index: int) -> dict:
        base = "payload/" if index == 0 else "payload/%s/" % code
        suffix = "" if index == 0 else "-" + code
        return {"threeDsx": ref(base + GAME_NRO, "emerald-game%s.nro" % suffix),
                "smdh": ref(base + LOADER_NRO, LOADER_NRO),
                "recipe": ref(base + RECIPE)}

    def rom_entry(recipe: Recipe, code: str, index: int) -> dict:
        entry = unsupported_profile(recipe.rom_sha1)
        if entry is not None:
            raise ValueError("%s is recognised but not supported" % entry.name)
        profile = next((p for p in SUPPORTED_PROFILES if p.sha1 == recipe.rom_sha1), None)
        if profile is None:
            raise ValueError("no supported ROM profile for SHA-1 %s" % recipe.rom_sha1)
        return {"sha1": profile.sha1, "name": profile.name, "code": profile.code, "region": profile.region,
                "language": code if index else profile.language}

    recipes = [Recipe.from_bytes(files[("payload/" if i == 0 else "payload/%s/" % c) + RECIPE])
               for i, (c, _, _) in enumerate(variants)]
    first = recipes[0]
    manifest = {
        "schemaVersion": SCHEMA_VERSION,
        "kind": KIND,
        "releaseVersion": version,
        "releaseTag": "v" + version,
        "recipeRelease": first.release,
        "builderVersion": BUILDER_VERSION,
        "packSchema": pak.SCHEMA,
        "dataAbi": "%08x" % first.engine_abi,
        "supportedRoms": [rom_entry(first, variants[0][0], 0)],
        "pythonRuntime": {"minimumVersion": "3.11", "packages": ["pillow"], "stdlib": ["lzma", "zlib"]},
        "pyodideCompatibility": {"inprocessGenerators": True, "subprocess": False},
        "entrypoint": dict(ENTRYPOINT),
        "install": {"directory": INSTALL_DIR, "files": list(INSTALL_FILES)},
        "assets": dict(assets(variants[0][0], 0), ciaForwarder=None),
        "files": [{"path": p, "sha256": sha256(d), "size": len(d)} for p, d in sorted(files.items())],
        "target": "switch2",
    }
    extra = []
    for index in range(1, len(variants)):
        code = variants[index][0]
        extra.append({"rom": rom_entry(recipes[index], code, index), "dataAbi": "%08x" % recipes[index].engine_abi,
                      "recipeRelease": recipes[index].release, "assets": assets(code, index)})
    if extra:
        manifest["variants"] = extra
    return validate(manifest)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--lang", action="append", default=[], metavar="CODE|RECIPE|GAME_NRO",
                    help="a language variant, e.g. 'it|emerald3ds-it.recipe|emerald-game.nro' "
                         "(first = default; '|' because Windows paths hold ':')")
    ap.add_argument("--loader-nro", type=Path, required=True)
    ap.add_argument("--voxelgen", type=Path, default=None,
                    help="the generators' folder (scripts/ and the files they read), as payload/voxelgen")
    ap.add_argument("--defaults", type=Path, default=None,
                    help="a folder whose settings.txt and resolution.txt the SD card starts with")
    ap.add_argument("--version", required=True)
    ap.add_argument("--out", type=Path, required=True)
    args = ap.parse_args()
    if not args.lang:
        ap.error("give at least one --lang")
    variants = []
    for spec in args.lang:
        code, recipe, game = spec.split("|", 2)
        variants.append((code, Path(recipe), Path(game)))
    files = collect(variants, args.loader_nro, args.voxelgen)
    if args.defaults is not None:
        for name in ("settings.txt", "resolution.txt"):
            files["payload/defaults/" + name] = (args.defaults / name).read_bytes()
    manifest = make_manifest(files, variants, args.version)
    archive = args.out / PAYLOAD_NAME
    upstream.write_zip(archive, manifest, files)
    (args.out / MANIFEST_NAME).write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n",
                                          encoding="utf-8")
    print("wrote %s (%d files) and %s" % (archive, len(files), args.out / MANIFEST_NAME))
    return 0


if __name__ == "__main__":
    sys.exit(main())
