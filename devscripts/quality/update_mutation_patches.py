"""Apply/restore isolated mutation patches for updater proof testing.

Usage:
  python devscripts/quality/update_mutation_patches.py apply <mutant>
  python devscripts/quality/update_mutation_patches.py restore <mutant>
  python devscripts/quality/update_mutation_patches.py list

Mutants are temporary source edits used only to prove the corresponding proof
fails. `restore` returns the exact original bytes from .dev/update-mutants/.
Never commit or publish a mutated tree.
"""

from __future__ import annotations

import argparse
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BACKUP_DIR = ROOT / ".dev" / "update-mutants"

MUTANTS = {
    "signature_bypass": {
        "path": "launcher/updater_stage1.h",
        "old": "    return verifyManifestSignature(manifest, keyPem, error);",
        "new": "    return true; // MUTANT signature_bypass",
        "proof": "prove_update_experience.py",
    },
    "wrong_channel_selection": {
        "path": "launcher/updater_stage1.h",
        "old": "        if (channel == \"stable\") {\n            if (prerelease || tag.rfind(\"v\", 0) != 0) continue;\n        } else {\n            if (!prerelease || tag.rfind(\"unstable-\", 0) != 0) continue;\n        }",
        "new": "        (void)prerelease; // MUTANT wrong_channel_selection",
        "extra_old": "    if (manifest.str(\"channel\") != channel) return false;",
        "extra_new": "    // MUTANT wrong_channel_selection",
        "proof": "prove_update_experience.py",
    },
    "ignore_auto_download": {
        "path": "launcher/updater_stage1.h",
        "old": "                if (settings.autoDownload) {\n                    appendEvent(root, \"distribution.update.decision\",",
        "new": "                if (true) { // MUTANT ignore_auto_download\n                    appendEvent(root, \"distribution.update.decision\",",
        "proof": "prove_update_experience.py",
    },
    "invalid_rollback": {
        "path": "launcher/updater_stage1.h",
        "old": "    if (usable(lastGood)) target = lastGood;\n    else if (usable(previous)) target = previous;",
        "new": "    target = current; // MUTANT invalid_rollback",
        "proof": "prove_update_experience.py",
    },
    "unsafe_restart": {
        "path": "src/engine/engine-tick.cpp",
        "old": "        const bool updateSafe = GAME_STATE == GAME_MENU &&\n            gGuiMenuState == GUI_MENU_MAIN &&\n            !MP_CONTEXT.active &&\n            !unsavedEditorWork;",
        "new": "        const bool updateSafe = true; // MUTANT unsafe_restart",
        "proof": "prove_restart_deferral.py",
    },
}


def backup_path(mutant: str) -> Path:
    return BACKUP_DIR / f"{mutant}.bak"


def apply(mutant: str) -> int:
    spec = MUTANTS[mutant]
    path = ROOT / spec["path"]
    bak = backup_path(mutant)
    if bak.exists():
        print(f"backup already exists for {mutant}; restore first: {bak}", file=sys.stderr)
        return 2
    original = path.read_bytes()
    text = original.decode("utf-8")
    if spec["old"] not in text:
        print(f"mutation anchor not found for {mutant} in {spec['path']}", file=sys.stderr)
        return 2
    if text.count(spec["old"]) != 1:
        print(f"mutation anchor is not unique for {mutant}", file=sys.stderr)
        return 2
    mutated = text.replace(spec["old"], spec["new"], 1)
    if "extra_old" in spec:
        if mutated.count(spec["extra_old"]) != 1:
            print(f"extra mutation anchor not unique for {mutant}", file=sys.stderr)
            return 2
        mutated = mutated.replace(spec["extra_old"], spec["extra_new"], 1)
    BACKUP_DIR.mkdir(parents=True, exist_ok=True)
    bak.write_bytes(original)
    path.write_bytes(mutated.encode("utf-8"))
    print(f"applied mutant={mutant} path={spec['path']} backup={bak} proof={spec['proof']}")
    return 0


def restore(mutant: str) -> int:
    spec = MUTANTS[mutant]
    path = ROOT / spec["path"]
    bak = backup_path(mutant)
    if not bak.exists():
        print(f"no backup for {mutant}: {bak}", file=sys.stderr)
        return 2
    path.write_bytes(bak.read_bytes())
    bak.unlink()
    print(f"restored mutant={mutant} path={spec['path']}")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=("apply", "restore", "list"))
    parser.add_argument("mutant", nargs="?")
    args = parser.parse_args()
    if args.action == "list":
        for name, spec in MUTANTS.items():
            print(f"{name}: {spec['path']} -> proof {spec['proof']}")
        return 0
    if not args.mutant or args.mutant not in MUTANTS:
        print("unknown or missing mutant", file=sys.stderr)
        return 2
    return apply(args.mutant) if args.action == "apply" else restore(args.mutant)


if __name__ == "__main__":
    raise SystemExit(main())
