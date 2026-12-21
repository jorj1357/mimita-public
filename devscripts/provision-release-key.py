"""Provision release-signing key material without storing private keys in Git.

Commands:
  generate   Create an ECDSA P-256 keypair outside the repository (for the
             approved build host secret store or HSM staging path).
  trust      Add a reviewed public key to config/distribution/trusted-keys.json
             keyed by key_id.
  check      Validate the trusted-keys JSON contains only public P-256 keys.

Only public keys enter the repository. Private keys are never printed or
written under the repository root. Use devscripts/embed-trusted-key.py to emit
launcher/trusted_keys.generated.h from the reviewed JSON after authorization.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[1]
if str(REPO_ROOT / "devscripts") not in sys.path:
    sys.path.insert(0, str(REPO_ROOT / "devscripts"))

from cryptography.hazmat.primitives import serialization  # noqa: E402
from cryptography.hazmat.primitives.asymmetric import ec  # noqa: E402

PRIVATE_MARKERS = ("PRIVATE KEY",)
DEFAULT_CONFIG = REPO_ROOT / "config" / "distribution" / "trusted-keys.json"


def _is_within(path: Path, parent: Path) -> bool:
    try:
        path.resolve().relative_to(parent.resolve())
        return True
    except ValueError:
        return False


def _validate_key_id(key_id: str) -> str:
    value = str(key_id or "").strip()
    if not value or any(c not in "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-" for c in value):
        raise ValueError("key_id must use only letters, digits, '.', '_' or '-'")
    return value


def _load_public_pem(path: Path) -> str:
    pem = path.read_text(encoding="utf-8")
    if any(marker in pem for marker in PRIVATE_MARKERS):
        raise ValueError("public key file contains private key material")
    key = serialization.load_pem_public_key(pem.encode("utf-8"))
    if not isinstance(key, ec.EllipticCurvePublicKey) or not isinstance(key.curve, ec.SECP256R1):
        raise ValueError("trusted key must be an ECDSA P-256 public key")
    return pem.strip() + "\n"


def _write_atomic(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_name(path.name + ".tmp")
    tmp.write_text(text, encoding="utf-8", newline="\n")
    os.replace(tmp, path)


def load_trust_config(path: Path) -> dict:
    data = json.loads(Path(path).read_text(encoding="utf-8"))
    if not isinstance(data, dict):
        raise ValueError("trusted-keys config must be a JSON object")
    keys = data.get("trusted_keys")
    if not isinstance(keys, dict):
        raise ValueError("trusted-keys config requires a trusted_keys object")
    for key_id, pem in keys.items():
        _validate_key_id(key_id)
        if not isinstance(pem, str) or not pem.strip():
            raise ValueError(f"trusted key {key_id} has no public PEM")
        if any(marker in pem for marker in PRIVATE_MARKERS):
            raise ValueError(f"trusted key {key_id} contains private key material")
        try:
            key = serialization.load_pem_public_key(pem.encode("utf-8"))
        except Exception as exc:
            raise ValueError(f"trusted key {key_id} is not a valid public key") from exc
        if not isinstance(key, ec.EllipticCurvePublicKey) or not isinstance(key.curve, ec.SECP256R1):
            raise ValueError(f"trusted key {key_id} must be an ECDSA P-256 public key")
    return {"schema": 1, "trusted_keys": dict(sorted(keys.items()))}


def generate(args: argparse.Namespace) -> int:
    key_id = _validate_key_id(args.key_id)
    private_path = Path(args.private_key).resolve()
    public_path = Path(args.public_key).resolve()
    for path in (private_path, public_path):
        if _is_within(path, args.repo_root):
            raise ValueError(f"release key material must stay outside the repository: {path}")
        if path.exists() and not args.force:
            raise ValueError(f"refusing to overwrite existing file: {path}")
    private_key = ec.generate_private_key(ec.SECP256R1())
    private_pem = private_key.private_bytes(
        serialization.Encoding.PEM,
        serialization.PrivateFormat.PKCS8,
        serialization.NoEncryption(),
    )
    public_pem = private_key.public_key().public_bytes(
        serialization.Encoding.PEM,
        serialization.PublicFormat.SubjectPublicKeyInfo,
    )
    _write_atomic(private_path, private_pem.decode("ascii"))
    _write_atomic(public_path, public_pem.decode("ascii"))
    print(json.dumps({
        "key_id": key_id,
        "algorithm": "ecdsa-p256-sha256",
        "public_key_path": str(public_path),
        "public_key_sha256": hashlib.sha256(public_pem).hexdigest(),
        "private_key_path": str(private_path),
        "stored_outside_repository": True,
    }, indent=2))
    return 0


def trust(args: argparse.Namespace) -> int:
    key_id = _validate_key_id(args.key_id)
    config_path = Path(args.config).resolve()
    data = load_trust_config(config_path) if config_path.exists() else {"schema": 1, "trusted_keys": {}}
    data["trusted_keys"][key_id] = _load_public_pem(Path(args.public_key).resolve())
    data["trusted_keys"] = dict(sorted(data["trusted_keys"].items()))
    _write_atomic(config_path, json.dumps(data, indent=2, sort_keys=True) + "\n")
    print(f"trusted key recorded: key_id={key_id} config={config_path}")
    return 0


def check(args: argparse.Namespace) -> int:
    data = load_trust_config(Path(args.config).resolve())
    print(json.dumps({"status": "ok", "schema": data["schema"], "key_ids": sorted(data["trusted_keys"])}, indent=2))
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo-root", type=Path, default=REPO_ROOT)
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("generate")
    p.add_argument("--key-id", required=True)
    p.add_argument("--private-key", required=True)
    p.add_argument("--public-key", required=True)
    p.add_argument("--force", action="store_true")
    p.set_defaults(handler=generate)
    p = sub.add_parser("trust")
    p.add_argument("--key-id", required=True)
    p.add_argument("--public-key", required=True)
    p.add_argument("--config", type=Path, default=DEFAULT_CONFIG)
    p.set_defaults(handler=trust)
    p = sub.add_parser("check")
    p.add_argument("--config", type=Path, default=DEFAULT_CONFIG)
    p.set_defaults(handler=check)
    args = parser.parse_args()
    try:
        return int(args.handler(args) or 0)
    except Exception as error:
        print(f"provision-release-key: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
