"""Canonical release manifest signing and verification helpers.

Canonical signed bytes are the UTF-8 encoding of the JSON manifest with the
single value ``signing.signature`` removed. All object keys are sorted
recursively, separators are compact, no trailing newline is added, and Unicode
is emitted as UTF-8 without ASCII escaping. Array order is preserved.
"""

from __future__ import annotations

import base64
import copy
import hashlib
import json
from typing import Any, Mapping

from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec

SIGNATURE_ALGORITHM = "ecdsa-p256-sha256"


class ManifestError(ValueError):
    """Raised when a release manifest is malformed or fails verification."""


def _unsigned_copy(manifest: Mapping[str, Any]) -> dict[str, Any]:
    value = copy.deepcopy(dict(manifest))
    signing = value.get("signing")
    if isinstance(signing, dict):
        signing.pop("signature", None)
    value.pop("signature", None)
    return value


def canonical_signed_bytes(manifest: Mapping[str, Any]) -> bytes:
    """Return the exact bytes covered by the publisher signature."""
    return json.dumps(
        _unsigned_copy(manifest),
        sort_keys=True,
        separators=(",", ":"),
        ensure_ascii=False,
    ).encode("utf-8")


def manifest_hash(manifest: Mapping[str, Any]) -> str:
    """Stable manifest identity independent of the ECDSA signature value."""
    return hashlib.sha256(canonical_signed_bytes(manifest)).hexdigest()


def manifest_bytes(manifest: Mapping[str, Any]) -> bytes:
    """Pretty-printed manifest file bytes (not the signed byte sequence)."""
    return (json.dumps(manifest, indent=2, sort_keys=True, ensure_ascii=False) + "\n").encode("utf-8")


def _load_private_key(private_key_pem: str | bytes) -> ec.EllipticCurvePrivateKey:
    if isinstance(private_key_pem, str):
        private_key_pem = private_key_pem.encode("utf-8")
    key = serialization.load_pem_private_key(private_key_pem, password=None)
    if not isinstance(key, ec.EllipticCurvePrivateKey) or not isinstance(key.curve, ec.SECP256R1):
        raise ManifestError("signing key must be an ECDSA P-256 private key")
    return key


def _load_public_key(public_key_pem: str | bytes) -> ec.EllipticCurvePublicKey:
    if isinstance(public_key_pem, str):
        public_key_pem = public_key_pem.encode("utf-8")
    key = serialization.load_pem_public_key(public_key_pem)
    if not isinstance(key, ec.EllipticCurvePublicKey) or not isinstance(key.curve, ec.SECP256R1):
        raise ManifestError("trusted key must be an ECDSA P-256 public key")
    return key


def sign_manifest(
    manifest: Mapping[str, Any],
    private_key_pem: str | bytes,
    key_id: str,
    *,
    algorithm: str = SIGNATURE_ALGORITHM,
) -> dict[str, Any]:
    """Return a copy of manifest carrying an ECDSA P-256 signature."""
    if algorithm != SIGNATURE_ALGORITHM:
        raise ManifestError(f"unsupported signing algorithm: {algorithm}")
    if not key_id:
        raise ManifestError("key_id is required")
    key = _load_private_key(private_key_pem)
    signed = copy.deepcopy(dict(manifest))
    signing = signed.get("signing")
    if not isinstance(signing, dict):
        signing = {}
        signed["signing"] = signing
    signing["algorithm"] = algorithm
    signing["key_id"] = key_id
    signing.pop("signature", None)
    signature = key.sign(canonical_signed_bytes(signed), ec.ECDSA(hashes.SHA256()))
    signing["signature"] = base64.b64encode(signature).decode("ascii")
    return signed


def verify_manifest(
    manifest: Mapping[str, Any],
    trusted_keys: Mapping[str, str | bytes],
) -> bool:
    """Verify the publisher signature and raise ManifestError on failure."""
    if not isinstance(manifest, Mapping):
        raise ManifestError("manifest must be a JSON object")
    signing = manifest.get("signing")
    if not isinstance(signing, Mapping):
        raise ManifestError("manifest is unsigned")
    algorithm = signing.get("algorithm")
    if algorithm != SIGNATURE_ALGORITHM:
        raise ManifestError(f"unsupported signing algorithm: {algorithm!r}")
    key_id = signing.get("key_id")
    if not isinstance(key_id, str) or not key_id:
        raise ManifestError("manifest signer key_id is missing")
    trusted = trusted_keys.get(key_id)
    if trusted is None:
        raise ManifestError(f"untrusted signer key_id: {key_id}")
    signature_text = signing.get("signature")
    if not isinstance(signature_text, str) or not signature_text:
        raise ManifestError("manifest signature is missing")
    try:
        signature = base64.b64decode(signature_text, validate=True)
    except Exception as exc:
        raise ManifestError("manifest signature is not valid base64") from exc
    try:
        _load_public_key(trusted).verify(
            signature,
            canonical_signed_bytes(manifest),
            ec.ECDSA(hashes.SHA256()),
        )
    except InvalidSignature as exc:
        raise ManifestError("manifest signature verification failed") from exc
    except Exception as exc:
        raise ManifestError(f"manifest signature verification error: {exc}") from exc
    return True


def generate_test_keypair() -> tuple[bytes, bytes]:
    """Generate an ephemeral P-256 keypair for tests and local mocks."""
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
    return private_pem, public_pem


def validate_manifest_shape(manifest: Mapping[str, Any], *, require_signature: bool = True) -> None:
    """Validate required release-manifest fields without trusting them."""
    required = (
        "schema",
        "channel",
        "build_id",
        "commit",
        "build_utc",
        "publisher",
        "channel_sequence",
        "platform",
        "compatibility",
        "notes",
        "archive",
        "files",
    )
    for field in required:
        if field not in manifest:
            raise ManifestError(f"manifest is missing required field: {field}")
    if manifest.get("schema") != 1:
        raise ManifestError(f"unsupported manifest schema: {manifest.get('schema')!r}")
    channel = manifest.get("channel")
    if channel not in ("stable", "unstable"):
        raise ManifestError(f"unsupported channel: {channel!r}")
    if not isinstance(manifest.get("commit"), str) or len(manifest["commit"]) != 40:
        raise ManifestError("manifest commit must be a full 40-character SHA")
    try:
        int(manifest["commit"], 16)
    except (TypeError, ValueError) as exc:
        raise ManifestError("manifest commit must be hexadecimal") from exc
    sequence = manifest.get("channel_sequence")
    if not isinstance(sequence, int) or sequence < 1:
        raise ManifestError("channel_sequence must be a positive integer")
    archive = manifest.get("archive")
    if not isinstance(archive, Mapping) or not archive.get("sha256") or not isinstance(archive.get("size"), int):
        raise ManifestError("archive metadata is incomplete")
    files = manifest.get("files")
    if not isinstance(files, list) or not files:
        raise ManifestError("file inventory must not be empty")
    seen = set()
    for entry in files:
        if not isinstance(entry, Mapping):
            raise ManifestError("file inventory entry must be an object")
        path = entry.get("path")
        if not isinstance(path, str) or not path:
            raise ManifestError("file inventory path is missing")
        if path in seen:
            raise ManifestError(f"duplicate file inventory path: {path}")
        seen.add(path)
        digest = entry.get("sha256")
        if not isinstance(digest, str) or len(digest) != 64:
            raise ManifestError(f"invalid file sha256 for {path}")
        if not isinstance(entry.get("size"), int) or entry["size"] < 0:
            raise ManifestError(f"invalid file size for {path}")
    if require_signature and not isinstance(manifest.get("signing"), Mapping):
        raise ManifestError("manifest is unsigned")
