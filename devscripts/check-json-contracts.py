#!/usr/bin/env python3
"""Repository-wide JSON/JSONC configuration contract checker.

Static checking is the default. It discovers JSON/JSONC files, classifies each
file with the explicit registry under config/contracts/, and compares observed
nested paths against explicit field contracts. It never reads C++ key literals
to infer contracts and never executes runtime mutation tests during static
checking or builds.

Runtime mutation tests declared in contract ``runtimeTests`` are separate. Use
``--runtime-plan`` to inspect them without executing anything, or the
``RuntimeMutationDriver`` extension point for a future runtime executor.
"""

from __future__ import annotations

import argparse
import functools
import json
import math
import os
import re
import shlex
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Iterable

SCRIPT_DIR = Path(__file__).resolve().parent
REPO_ROOT = SCRIPT_DIR.parent
sys.path.insert(0, str(SCRIPT_DIR))

from jsonc import strip_comments  # noqa: E402

REGISTRY_DIR = "config/contracts"
DEFAULT_EXTENSIONS = (".json", ".jsonc")
VALID_CLASSIFICATIONS = {
    "LIVE",
    "RECONFIGURE",
    "UNSUPPORTED",
    "DISCONNECTED",
    "METADATA",
}
VALID_CONSUMER_STATUSES = {"verified", "pending", "unverified", "none"}
VALID_TYPES = {"number", "integer", "boolean", "string", "array", "object", "null"}
REQUIRED_FIELD_KEYS = (
    "type",
    "units",
    "range",
    "validation",
    "runtimeConsumer",
    "observableEffect",
    "reloadMechanism",
    "classification",
    "consumerStatus",
)
VALID_RANGE_KEYS = {
    "min",
    "max",
    "exclusiveMin",
    "exclusiveMax",
    "values",
    "length",
    "minLength",
    "maxLength",
    "minItems",
    "maxItems",
    "itemType",
    "itemLength",
    "itemRange",
}


@dataclass
class ObservedField:
    path: str
    display_path: str
    value: Any
    tokens: tuple[str, ...] = ()


def path_from_tokens(tokens: Iterable[str]) -> str:
    text = ""
    for token in tokens:
        if token == "[]":
            text += "[]"
        elif text:
            text += "." + token
        else:
            text = token
    return text


def parse_field_path(path: str) -> tuple[str, ...]:
    """Parse dotted contract path into key/array tokens.

    ``[]`` suffixes become separate array tokens. A ``*`` segment is a
    conservative single-key wildcard (it never matches ``[]`` or multiple
    path segments)."""
    if not isinstance(path, str) or not path:
        raise ValueError("empty field path")
    tokens: list[str] = []
    for segment in path.split("."):
        if not segment:
            raise ValueError("empty path segment")
        if "*" in segment and segment != "*":
            raise ValueError("wildcard * must be its own path segment")
        if "[" in segment or "]" in segment:
            if not segment.endswith("[]"):
                raise ValueError("only [] array suffixes are supported")
            base = segment
            array_count = 0
            while base.endswith("[]"):
                base = base[:-2]
                array_count += 1
            if not base:
                raise ValueError("[] must follow a field name")
            tokens.append(base)
            tokens.extend(["[]"] * array_count)
            continue
        if segment == "[]":
            raise ValueError("[] must follow a field name")
        tokens.append(segment)
    return tuple(tokens)


def field_pattern_matches(
    pattern: tuple[str, ...], observed_tokens: tuple[str, ...]
) -> bool:
    if len(pattern) != len(observed_tokens):
        return False
    for pattern_token, observed_token in zip(pattern, observed_tokens):
        if pattern_token == "*":
            if observed_token == "[]" or observed_token == "":
                return False
            continue
        if pattern_token != observed_token:
            return False
    return True


def wildcard_bindings(
    pattern: tuple[str, ...], observed_tokens: list[tuple[str, ...]]
) -> set[tuple[str, ...]]:
    """Enumerate concrete token tuples for a wildcard contract pattern.

    Concrete bindings are derived from observed paths under the wildcard
    prefix, so a missing field still produces a missing-field diagnostic for
    every dynamic map entry even though the missing field itself was never
    observed."""
    wildcard_positions = [index for index, token in enumerate(pattern) if token == "*"]
    if not wildcard_positions:
        return {pattern}
    results: set[tuple[str, ...]] = set()

    def walk(position: int, bindings: dict[int, str]) -> None:
        if position >= len(wildcard_positions):
            results.add(
                tuple(bindings.get(index, token) for index, token in enumerate(pattern))
            )
            return
        wildcard_index = wildcard_positions[position]
        prefix = tuple(
            bindings.get(index, token)
            for index, token in enumerate(pattern[:wildcard_index])
        )
        for observed in observed_tokens:
            if len(observed) <= wildcard_index:
                continue
            if observed[:wildcard_index] != prefix:
                continue
            candidate = observed[wildcard_index]
            if candidate == "[]" or candidate == "":
                continue
            next_bindings = dict(bindings)
            next_bindings[wildcard_index] = candidate
            walk(position + 1, next_bindings)

    walk(0, {})
    return results


def relpath(root: Path, path: Path) -> str:
    return path.resolve().relative_to(root.resolve()).as_posix()


def add_diag(
    diagnostics: list[dict[str, Any]],
    code: str,
    message: str,
    *,
    severity: str = "error",
    file: str | None = None,
    field: str | None = None,
    contract: str | None = None,
    source: str | None = None,
    classification: str | None = None,
) -> dict[str, Any]:
    entry: dict[str, Any] = {
        "code": code,
        "severity": severity,
        "message": message,
    }
    if file is not None:
        entry["file"] = file
    if field is not None:
        entry["field"] = field
    if contract is not None:
        entry["contract"] = contract
    if source is not None:
        entry["source"] = source
    if classification is not None:
        entry["classification"] = classification
    diagnostics.append(entry)
    return entry


@functools.lru_cache(maxsize=2048)
def _glob_regex(pattern: str) -> re.Pattern[str]:
    parts: list[str] = []
    index = 0
    while index < len(pattern):
        if pattern.startswith("**/", index):
            parts.append("(?:.*/)?")
            index += 3
        elif pattern.startswith("**", index):
            parts.append(".*")
            index += 2
        elif pattern[index] == "*":
            parts.append("[^/]*")
            index += 1
        elif pattern[index] == "?":
            parts.append("[^/]")
            index += 1
        else:
            parts.append(re.escape(pattern[index]))
            index += 1
    return re.compile("^" + "".join(parts) + "$")


def glob_match(path: str, pattern: str) -> bool:
    """Match POSIX relative paths. ``*`` does not cross '/', ``**`` does."""
    return bool(_glob_regex(pattern).match(path))


def json_type_name(value: Any) -> str:
    if value is None:
        return "null"
    if isinstance(value, bool):
        return "boolean"
    if isinstance(value, int):
        return "integer"
    if isinstance(value, float):
        return "number"
    if isinstance(value, str):
        return "string"
    if isinstance(value, list):
        return "array"
    if isinstance(value, dict):
        return "object"
    return type(value).__name__


def value_matches_type(value: Any, type_name: str) -> bool:
    if type_name == "number":
        if isinstance(value, bool) or not isinstance(value, (int, float)):
            return False
        return math.isfinite(float(value))
    if type_name == "integer":
        return isinstance(value, int) and not isinstance(value, bool)
    if type_name == "boolean":
        return isinstance(value, bool)
    if type_name == "string":
        return isinstance(value, str)
    if type_name == "array":
        return isinstance(value, list)
    if type_name == "object":
        return isinstance(value, dict)
    if type_name == "null":
        return value is None
    return False


def type_matches(value: Any, expected: Any, nullable: bool) -> bool:
    if value is None and nullable:
        return True
    if isinstance(expected, str):
        expected_types = [expected]
    elif isinstance(expected, list):
        expected_types = expected
    else:
        return False
    return any(value_matches_type(value, name) for name in expected_types)


def _reject_json_constant(value: str) -> None:
    raise ValueError(f"invalid JSON constant {value}")


def read_json_document(path: Path) -> Any:
    text = path.read_text(encoding="utf-8-sig")
    stripped = strip_comments(text)
    return json.loads(stripped, parse_constant=_reject_json_constant)


def _normalise_paths_in_exclusion(rule: dict[str, Any], source: str) -> dict[str, Any]:
    out = {
        "pattern": rule["pattern"],
        "category": rule["category"],
        "reason": rule["reason"],
        "source": source,
    }
    if "enabled" in rule:
        out["enabled"] = rule["enabled"]
    return out


def _validate_range_contract(
    spec: Any,
    where: str,
    diagnostics: list[dict[str, Any]],
    *,
    contract_id: str | None,
    source: str,
    field: str | None,
) -> bool:
    if spec is None:
        return True
    if not isinstance(spec, dict):
        add_diag(
            diagnostics,
            "invalid-contract",
            f"{where}: range must be null or an object",
            contract=contract_id,
            source=source,
            field=field,
        )
        return False
    ok = True
    for key in spec:
        if key not in VALID_RANGE_KEYS:
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{where}: unknown range key {key!r}",
                contract=contract_id,
                source=source,
                field=field,
            )
            ok = False
    for key in ("min", "max", "exclusiveMin", "exclusiveMax"):
        if key in spec and not (
            isinstance(spec[key], (int, float)) and not isinstance(spec[key], bool)
        ):
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{where}: range.{key} must be a number",
                contract=contract_id,
                source=source,
                field=field,
            )
            ok = False
    if "values" in spec and not isinstance(spec["values"], list):
        add_diag(
            diagnostics,
            "invalid-contract",
            f"{where}: range.values must be a list",
            contract=contract_id,
            source=source,
            field=field,
        )
        ok = False
    for key in ("length", "minLength", "maxLength", "minItems", "maxItems", "itemLength"):
        if key in spec and not (
            isinstance(spec[key], int) and not isinstance(spec[key], bool) and spec[key] >= 0
        ):
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{where}: range.{key} must be a non-negative integer",
                contract=contract_id,
                source=source,
                field=field,
            )
            ok = False
    if "itemType" in spec:
        item_types = spec["itemType"] if isinstance(spec["itemType"], list) else [spec["itemType"]]
        if not item_types or any(t not in VALID_TYPES for t in item_types):
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{where}: range.itemType contains an unknown type",
                contract=contract_id,
                source=source,
                field=field,
            )
            ok = False
    if "itemRange" in spec:
        ok = _validate_range_contract(
            spec["itemRange"],
            f"{where}[].itemRange",
            diagnostics,
            contract_id=contract_id,
            source=source,
            field=field,
        ) and ok
    return ok


def _validate_field_contract(
    field_path: str,
    field_contract: Any,
    contract_id: str,
    source: str,
    diagnostics: list[dict[str, Any]],
) -> bool:
    where = f"{contract_id}.{field_path}"
    if not isinstance(field_contract, dict):
        add_diag(
            diagnostics,
            "invalid-contract",
            f"{where}: field contract must be an object",
            contract=contract_id,
            source=source,
            field=field_path,
        )
        return False
    ok = True
    for key in REQUIRED_FIELD_KEYS:
        if key not in field_contract:
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{where}: missing required field contract key {key!r}",
                contract=contract_id,
                source=source,
                field=field_path,
            )
            ok = False
    expected_type = field_contract.get("type")
    if isinstance(expected_type, str):
        if expected_type not in VALID_TYPES:
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{where}: unknown type {expected_type!r}",
                contract=contract_id,
                source=source,
                field=field_path,
            )
            ok = False
    elif isinstance(expected_type, list):
        if not expected_type or any(t not in VALID_TYPES for t in expected_type):
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{where}: type list contains an unknown type",
                contract=contract_id,
                source=source,
                field=field_path,
            )
            ok = False
    elif "type" in field_contract:
        add_diag(
            diagnostics,
            "invalid-contract",
            f"{where}: type must be a type name or list of type names",
            contract=contract_id,
            source=source,
            field=field_path,
        )
        ok = False
    if "units" in field_contract and not (
        field_contract["units"] is None or isinstance(field_contract["units"], str)
    ):
        add_diag(
            diagnostics,
            "invalid-contract",
            f"{where}: units must be a string or null",
            contract=contract_id,
            source=source,
            field=field_path,
        )
        ok = False
    if "range" in field_contract:
        ok = _validate_range_contract(
            field_contract["range"],
            where,
            diagnostics,
            contract_id=contract_id,
            source=source,
            field=field_path,
        ) and ok
    if "validation" in field_contract and not isinstance(field_contract["validation"], str):
        add_diag(
            diagnostics,
            "invalid-contract",
            f"{where}: validation must be a string",
            contract=contract_id,
            source=source,
            field=field_path,
        )
        ok = False
    if "runtimeConsumer" in field_contract and not (
        field_contract["runtimeConsumer"] is None
        or isinstance(field_contract["runtimeConsumer"], str)
    ):
        add_diag(
            diagnostics,
            "invalid-contract",
            f"{where}: runtimeConsumer must be a string or null",
            contract=contract_id,
            source=source,
            field=field_path,
        )
        ok = False
    if "observableEffect" in field_contract and not isinstance(
        field_contract["observableEffect"], str
    ):
        add_diag(
            diagnostics,
            "invalid-contract",
            f"{where}: observableEffect must be a string",
            contract=contract_id,
            source=source,
            field=field_path,
        )
        ok = False
    if "reloadMechanism" in field_contract and not isinstance(
        field_contract["reloadMechanism"], str
    ):
        add_diag(
            diagnostics,
            "invalid-contract",
            f"{where}: reloadMechanism must be a string",
            contract=contract_id,
            source=source,
            field=field_path,
        )
        ok = False
    classification = field_contract.get("classification")
    if classification not in VALID_CLASSIFICATIONS:
        add_diag(
            diagnostics,
            "invalid-contract",
            f"{where}: classification must be one of {sorted(VALID_CLASSIFICATIONS)}",
            contract=contract_id,
            source=source,
            field=field_path,
        )
        ok = False
    consumer_status = field_contract.get("consumerStatus")
    if consumer_status not in VALID_CONSUMER_STATUSES:
        add_diag(
            diagnostics,
            "invalid-contract",
            f"{where}: consumerStatus must be one of {sorted(VALID_CONSUMER_STATUSES)}",
            contract=contract_id,
            source=source,
            field=field_path,
        )
        ok = False
    if classification in ("LIVE", "RECONFIGURE") and consumer_status in (
        "verified",
        "pending",
        "unverified",
    ):
        consumer = field_contract.get("runtimeConsumer")
        if not isinstance(consumer, str) or not consumer.strip():
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{where}: {classification} field needs runtimeConsumer or a non-consumer status",
                contract=contract_id,
                source=source,
                field=field_path,
            )
            ok = False
    if "required" in field_contract and not isinstance(field_contract["required"], bool):
        add_diag(
            diagnostics,
            "invalid-contract",
            f"{where}: required must be a boolean",
            contract=contract_id,
            source=source,
            field=field_path,
        )
        ok = False
    if "deprecated" in field_contract and not isinstance(
        field_contract["deprecated"], (bool, str)
    ):
        add_diag(
            diagnostics,
            "invalid-contract",
            f"{where}: deprecated must be a boolean or string",
            contract=contract_id,
            source=source,
            field=field_path,
        )
        ok = False
    if "aliases" in field_contract:
        aliases = field_contract["aliases"]
        if not isinstance(aliases, list) or any(
            not isinstance(alias, str) or not alias for alias in aliases
        ):
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{where}: aliases must be a list of non-empty strings",
                contract=contract_id,
                source=source,
                field=field_path,
            )
            ok = False
    return ok


def load_registry(root: Path) -> tuple[dict[str, Any], list[dict[str, Any]]]:
    diagnostics: list[dict[str, Any]] = []
    registry: dict[str, Any] = {
        "extensions": set(DEFAULT_EXTENSIONS),
        "ignore_dirs": {},
        "exclusions": [],
        "contracts": [],
        "sources": [],
    }
    registry_dir = root / REGISTRY_DIR
    if not registry_dir.is_dir():
        add_diag(
            diagnostics,
            "invalid-registry",
            f"missing contract registry directory {REGISTRY_DIR}",
        )
        return registry, diagnostics
    files = sorted(registry_dir.glob("*.json"))
    if not files:
        add_diag(
            diagnostics,
            "invalid-registry",
            f"no registry JSON files found under {REGISTRY_DIR}",
        )
        return registry, diagnostics

    for path in files:
        source = relpath(root, path)
        registry["sources"].append(source)
        try:
            data = read_json_document(path)
        except Exception as exc:  # noqa: BLE001 - report malformed registry
            add_diag(
                diagnostics,
                "invalid-registry-json",
                f"{source}: cannot parse registry JSON: {exc}",
                source=source,
            )
            continue
        if not isinstance(data, dict):
            add_diag(
                diagnostics,
                "invalid-registry",
                f"{source}: registry root must be an object",
                source=source,
            )
            continue
        if data.get("schemaVersion") != 1:
            add_diag(
                diagnostics,
                "invalid-registry",
                f"{source}: schemaVersion must be 1",
                source=source,
            )
        allowed_top = {
            "schemaVersion",
            "description",
            "discovery",
            "exclusions",
            "contracts",
            "$schema",
        }
        for key in data:
            if key not in allowed_top:
                add_diag(
                    diagnostics,
                    "invalid-registry",
                    f"{source}: unknown registry key {key!r}",
                    source=source,
                )
        discovery = data.get("discovery")
        if discovery is not None:
            if not isinstance(discovery, dict):
                add_diag(
                    diagnostics,
                    "invalid-registry",
                    f"{source}: discovery must be an object",
                    source=source,
                )
            else:
                for key in discovery:
                    if key not in ("extensions", "ignoreDirectories"):
                        add_diag(
                            diagnostics,
                            "invalid-registry",
                            f"{source}: unknown discovery key {key!r}",
                            source=source,
                        )
                extensions = discovery.get("extensions")
                if extensions is not None:
                    if not isinstance(extensions, list) or any(
                        not isinstance(ext, str) or not ext.startswith(".")
                        for ext in extensions
                    ):
                        add_diag(
                            diagnostics,
                            "invalid-registry",
                            f"{source}: discovery.extensions must be a list of dot extensions",
                            source=source,
                        )
                    else:
                        registry["extensions"].update(ext.lower() for ext in extensions)
                ignored = discovery.get("ignoreDirectories", [])
                if not isinstance(ignored, list):
                    add_diag(
                        diagnostics,
                        "invalid-registry",
                        f"{source}: discovery.ignoreDirectories must be a list",
                        source=source,
                    )
                else:
                    for index, entry in enumerate(ignored):
                        if isinstance(entry, str):
                            name, reason = entry, "declared discovery ignore"
                        elif isinstance(entry, dict) and isinstance(entry.get("name"), str):
                            name = entry["name"]
                            reason = entry.get("reason", "declared discovery ignore")
                        else:
                            add_diag(
                                diagnostics,
                                "invalid-registry",
                                f"{source}: discovery.ignoreDirectories[{index}] needs a name",
                                source=source,
                            )
                            continue
                        if not name or "/" in name or "\\" in name:
                            add_diag(
                                diagnostics,
                                "invalid-registry",
                                f"{source}: discovery.ignoreDirectories[{index}] must be a directory name",
                                source=source,
                            )
                            continue
                        registry["ignore_dirs"][name.lower()] = {
                            "name": name,
                            "reason": reason,
                            "source": source,
                        }

        exclusions = data.get("exclusions")
        if exclusions is not None:
            if not isinstance(exclusions, list):
                add_diag(
                    diagnostics,
                    "invalid-registry",
                    f"{source}: exclusions must be a list",
                    source=source,
                )
            else:
                for index, rule in enumerate(exclusions):
                    if not isinstance(rule, dict):
                        add_diag(
                            diagnostics,
                            "invalid-registry",
                            f"{source}: exclusions[{index}] must be an object",
                            source=source,
                        )
                        continue
                    missing = [
                        key
                        for key in ("pattern", "category", "reason")
                        if not isinstance(rule.get(key), str) or not rule.get(key, "").strip()
                    ]
                    if missing:
                        add_diag(
                            diagnostics,
                            "invalid-registry",
                            f"{source}: exclusions[{index}] missing non-empty {', '.join(missing)}",
                            source=source,
                        )
                        continue
                    if "enabled" in rule and not isinstance(rule["enabled"], bool):
                        add_diag(
                            diagnostics,
                            "invalid-registry",
                            f"{source}: exclusions[{index}].enabled must be boolean",
                            source=source,
                        )
                        continue
                    registry["exclusions"].append(
                        _normalise_paths_in_exclusion(rule, source)
                    )

        contracts = data.get("contracts")
        if contracts is not None:
            if not isinstance(contracts, list):
                add_diag(
                    diagnostics,
                    "invalid-registry",
                    f"{source}: contracts must be a list",
                    source=source,
                )
            else:
                for index, contract in enumerate(contracts):
                    normalised = _validate_contract(
                        contract,
                        index,
                        source,
                        diagnostics,
                    )
                    if normalised is not None:
                        registry["contracts"].append(normalised)

    ids: dict[str, str] = {}
    for contract in registry["contracts"]:
        previous = ids.get(contract["id"])
        if previous is not None:
            add_diag(
                diagnostics,
                "invalid-contract",
                f"duplicate contract id {contract['id']!r} in {contract['source']} and {previous}",
                contract=contract["id"],
                source=contract["source"],
            )
        ids[contract["id"]] = contract["source"]

    return registry, diagnostics


def _validate_contract(
    contract: Any,
    index: int,
    source: str,
    diagnostics: list[dict[str, Any]],
) -> dict[str, Any] | None:
    if not isinstance(contract, dict):
        add_diag(
            diagnostics,
            "invalid-contract",
            f"{source}: contracts[{index}] must be an object",
            source=source,
        )
        return None
    ok = True
    contract_id = contract.get("id")
    if not isinstance(contract_id, str) or not contract_id.strip():
        add_diag(
            diagnostics,
            "invalid-contract",
            f"{source}: contracts[{index}] needs a non-empty id",
            source=source,
        )
        ok = False
        contract_id = f"<contract-{index}>"
    allowed = {"id", "description", "files", "fields", "runtimeTests"}
    for key in contract:
        if key not in allowed:
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{contract_id}: unknown contract key {key!r}",
                contract=contract_id,
                source=source,
            )
            ok = False
    raw_files = contract.get("files")
    if isinstance(raw_files, str):
        file_patterns = [raw_files]
    elif isinstance(raw_files, list):
        file_patterns = raw_files
    else:
        file_patterns = []
    if not file_patterns or any(
        not isinstance(pattern, str) or not pattern.strip() for pattern in file_patterns
    ):
        add_diag(
            diagnostics,
            "invalid-contract",
            f"{contract_id}: files must be a non-empty string list of globs",
            contract=contract_id,
            source=source,
        )
        ok = False
        file_patterns = []
    fields = contract.get("fields")
    if not isinstance(fields, dict) or not fields:
        add_diag(
            diagnostics,
            "invalid-contract",
            f"{contract_id}: fields must be a non-empty object",
            contract=contract_id,
            source=source,
        )
        ok = False
        fields = {}
    alias_owners: dict[str, str] = {}
    for field_path, field_contract in fields.items():
        if not isinstance(field_path, str) or not field_path.strip():
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{contract_id}: field path must be a non-empty string",
                contract=contract_id,
                source=source,
            )
            ok = False
            continue
        try:
            parse_field_path(field_path)
        except ValueError as exc:
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{contract_id}: invalid field path {field_path!r}: {exc}",
                contract=contract_id,
                source=source,
                field=field_path,
            )
            ok = False
        ok = _validate_field_contract(
            field_path, field_contract, contract_id, source, diagnostics
        ) and ok
        if isinstance(field_contract, dict) and isinstance(field_contract.get("aliases"), list):
            for alias in field_contract["aliases"]:
                if not isinstance(alias, str) or not alias:
                    continue
                try:
                    parse_field_path(alias)
                except ValueError as exc:
                    add_diag(
                        diagnostics,
                        "invalid-contract",
                        f"{contract_id}: invalid alias path {alias!r} for {field_path!r}: {exc}",
                        contract=contract_id,
                        source=source,
                        field=field_path,
                    )
                    ok = False
                    continue
                if alias == field_path or alias in fields or alias in alias_owners:
                    add_diag(
                        diagnostics,
                        "invalid-contract",
                        f"{contract_id}: alias {alias!r} for {field_path!r} collides with another field or alias",
                        contract=contract_id,
                        source=source,
                        field=field_path,
                    )
                    ok = False
                alias_owners[alias] = field_path

    runtime_tests = contract.get("runtimeTests", [])
    if not isinstance(runtime_tests, list):
        add_diag(
            diagnostics,
            "invalid-contract",
            f"{contract_id}: runtimeTests must be a list",
            contract=contract_id,
            source=source,
        )
        ok = False
        runtime_tests = []
    seen_test_ids: set[str] = set()
    normalised_tests: list[dict[str, Any]] = []
    for test_index, case in enumerate(runtime_tests):
        case_error = False
        if not isinstance(case, dict):
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{contract_id}: runtimeTests[{test_index}] must be an object",
                contract=contract_id,
                source=source,
            )
            ok = False
            continue
        for key in ("id", "file", "field", "mutation", "runner"):
            if key not in case:
                add_diag(
                    diagnostics,
                    "invalid-contract",
                    f"{contract_id}: runtimeTests[{test_index}] missing {key!r}",
                    contract=contract_id,
                    source=source,
                )
                case_error = True
        test_id = case.get("id")
        if not isinstance(test_id, str) or not test_id.strip():
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{contract_id}: runtimeTests[{test_index}].id must be a non-empty string",
                contract=contract_id,
                source=source,
            )
            case_error = True
        elif test_id in seen_test_ids:
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{contract_id}: duplicate runtime test id {test_id!r}",
                contract=contract_id,
                source=source,
            )
            case_error = True
        else:
            seen_test_ids.add(test_id)
        case_file = case.get("file")
        if not isinstance(case_file, str) or not any(
            glob_match(case_file, pattern) for pattern in file_patterns
        ):
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{contract_id}: runtime test {test_id!r} file does not match the contract files",
                contract=contract_id,
                source=source,
            )
            case_error = True
        case_field = case.get("field")
        if not isinstance(case_field, str) or (
            case_field not in fields and case_field not in alias_owners
        ):
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{contract_id}: runtime test {test_id!r} field {case_field!r} is not in the contract",
                contract=contract_id,
                source=source,
            )
            case_error = True
        if not isinstance(case.get("mutation"), dict) or not case.get("mutation"):
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{contract_id}: runtime test {test_id!r} mutation must be a non-empty object",
                contract=contract_id,
                source=source,
            )
            case_error = True
        runner = case.get("runner")
        if not isinstance(runner, dict):
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{contract_id}: runtime test {test_id!r} runner must be an object",
                contract=contract_id,
                source=source,
            )
            case_error = True
        else:
            runner_path = runner.get("path")
            runner_command = runner.get("command")
            if runner_path is not None and (
                not isinstance(runner_path, str) or not runner_path.strip()
            ):
                add_diag(
                    diagnostics,
                    "invalid-contract",
                    f"{contract_id}: runtime test {test_id!r} runner.path must be a non-empty string",
                    contract=contract_id,
                    source=source,
                )
                case_error = True
            if runner_command is not None:
                if isinstance(runner_command, str):
                    valid_command = bool(runner_command.strip())
                elif isinstance(runner_command, list):
                    valid_command = bool(runner_command) and all(
                        isinstance(part, str) for part in runner_command
                    )
                else:
                    valid_command = False
                if not valid_command:
                    add_diag(
                        diagnostics,
                        "invalid-contract",
                        f"{contract_id}: runtime test {test_id!r} runner.command must be a non-empty string or string list",
                        contract=contract_id,
                        source=source,
                    )
                    case_error = True
            if not runner_path and not runner_command:
                add_diag(
                    diagnostics,
                    "invalid-contract",
                    f"{contract_id}: runtime test {test_id!r} runner needs path or command",
                    contract=contract_id,
                    source=source,
                )
                case_error = True
        if "description" in case and not isinstance(case["description"], str):
            add_diag(
                diagnostics,
                "invalid-contract",
                f"{contract_id}: runtime test {test_id!r} description must be a string",
                contract=contract_id,
                source=source,
            )
            case_error = True
        if case_error:
            ok = False
            continue
        normalised_tests.append(
            {
                "id": test_id,
                "contract": contract_id,
                "source": source,
                "file": case_file,
                "field": case_field,
                "description": case.get("description", ""),
                "mutation": case["mutation"],
                "expect": case.get("expect"),
                "runner": runner,
            }
        )
    if not ok:
        return None
    return {
        "id": contract_id,
        "description": contract.get("description", ""),
        "files": list(file_patterns),
        "fields": fields,
        "runtimeTests": normalised_tests,
        "source": source,
    }


def discover_json_files(root: Path, registry: dict[str, Any]) -> list[str]:
    ignore_dirs = set(registry.get("ignore_dirs", {}).keys())
    extensions = tuple(sorted(registry.get("extensions", set(DEFAULT_EXTENSIONS))))
    found: list[str] = []
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = sorted(
            directory
            for directory in dirnames
            if directory.lower() not in ignore_dirs
        )
        for filename in sorted(filenames):
            if filename.lower().endswith(extensions):
                path = Path(dirpath) / filename
                found.append(path.relative_to(root).as_posix())
    return sorted(found)


def observe_document(document: Any) -> list[ObservedField]:
    fields: list[ObservedField] = []

    def append(tokens: tuple[str, ...], display: str, value: Any) -> None:
        fields.append(
            ObservedField(
                path=path_from_tokens(tokens),
                display_path=display,
                value=value,
                tokens=tokens,
            )
        )

    def observe_list(value: list[Any], tokens: tuple[str, ...], display: str) -> None:
        if not value:
            append(tokens, display, value)
            return
        if any(isinstance(item, dict) for item in value):
            append(tokens, display, value)
            for index, item in enumerate(value):
                item_display = f"{display}[{index}]"
                if isinstance(item, dict):
                    if not item:
                        append(tokens + ("[]",), item_display, item)
                        continue
                    for key, child in item.items():
                        key_text = str(key)
                        child_tokens = tokens + ("[]", key_text)
                        child_display = f"{item_display}.{key_text}"
                        if isinstance(child, dict):
                            observe_dict(child, child_tokens, child_display)
                        elif isinstance(child, list):
                            observe_list(child, child_tokens, child_display)
                        else:
                            append(child_tokens, child_display, child)
                elif isinstance(item, list):
                    observe_list(item, tokens + ("[]",), item_display)
                else:
                    append(tokens + ("[]",), item_display, item)
            return
        append(tokens, display, value)

    def observe_dict(
        value: dict[str, Any], tokens: tuple[str, ...], display: str
    ) -> None:
        if not value:
            if tokens:
                append(tokens, display, value)
            return
        for key, child in value.items():
            key_text = str(key)
            child_tokens = tokens + (key_text,)
            child_display = f"{display}.{key_text}" if display else key_text
            if isinstance(child, dict):
                observe_dict(child, child_tokens, child_display)
            elif isinstance(child, list):
                observe_list(child, child_tokens, child_display)
            else:
                append(child_tokens, child_display, child)

    if isinstance(document, dict):
        observe_dict(document, (), "")
    elif isinstance(document, list):
        observe_list(document, (), "")
    else:
        fields.append(ObservedField("", "", document, ()))
    return fields


def validate_range(value: Any, spec: Any, path_label: str) -> list[str]:
    if spec is None:
        return []
    errors: list[str] = []
    if "values" in spec:
        if value not in spec["values"]:
            errors.append(
                f"{path_label}: {value!r} is not one of allowed values {spec['values']!r}"
            )
    numeric_bounds = (
        "min",
        "max",
        "exclusiveMin",
        "exclusiveMax",
    )
    if any(key in spec for key in numeric_bounds):
        if isinstance(value, bool) or not isinstance(value, (int, float)):
            errors.append(
                f"{path_label}: range expects a number, got {json_type_name(value)}"
            )
        elif not math.isfinite(float(value)):
            errors.append(f"{path_label}: value is not finite")
        else:
            number = value
            if "min" in spec and number < spec["min"]:
                errors.append(f"{path_label}: {number} < min {spec['min']}")
            if "max" in spec and number > spec["max"]:
                errors.append(f"{path_label}: {number} > max {spec['max']}")
            if "exclusiveMin" in spec and number <= spec["exclusiveMin"]:
                errors.append(
                    f"{path_label}: {number} <= exclusiveMin {spec['exclusiveMin']}"
                )
            if "exclusiveMax" in spec and number >= spec["exclusiveMax"]:
                errors.append(
                    f"{path_label}: {number} >= exclusiveMax {spec['exclusiveMax']}"
                )
    if "minLength" in spec or "maxLength" in spec:
        if not isinstance(value, (str, list)):
            errors.append(
                f"{path_label}: length range applies to string or array, got {json_type_name(value)}"
            )
        else:
            if "minLength" in spec and len(value) < spec["minLength"]:
                errors.append(
                    f"{path_label}: length {len(value)} < minLength {spec['minLength']}"
                )
            if "maxLength" in spec and len(value) > spec["maxLength"]:
                errors.append(
                    f"{path_label}: length {len(value)} > maxLength {spec['maxLength']}"
                )
    if "length" in spec:
        if not isinstance(value, (str, list)):
            errors.append(
                f"{path_label}: length check applies to string or array, got {json_type_name(value)}"
            )
        elif len(value) != spec["length"]:
            errors.append(f"{path_label}: length {len(value)} != required {spec['length']}")
    if "minItems" in spec or "maxItems" in spec:
        if not isinstance(value, list):
            errors.append(
                f"{path_label}: item count range applies to array, got {json_type_name(value)}"
            )
        else:
            if "minItems" in spec and len(value) < spec["minItems"]:
                errors.append(
                    f"{path_label}: item count {len(value)} < minItems {spec['minItems']}"
                )
            if "maxItems" in spec and len(value) > spec["maxItems"]:
                errors.append(
                    f"{path_label}: item count {len(value)} > maxItems {spec['maxItems']}"
                )
    if "itemType" in spec:
        allowed = spec["itemType"] if isinstance(spec["itemType"], list) else [spec["itemType"]]
        if not isinstance(value, list):
            errors.append(
                f"{path_label}: itemType check applies to array, got {json_type_name(value)}"
            )
        else:
            for index, item in enumerate(value):
                if not any(value_matches_type(item, name) for name in allowed):
                    errors.append(
                        f"{path_label}[{index}]: expected item type {allowed!r}, got {json_type_name(item)}"
                    )
    if "itemLength" in spec:
        if not isinstance(value, list):
            errors.append(
                f"{path_label}: itemLength check applies to array, got {json_type_name(value)}"
            )
        else:
            for index, item in enumerate(value):
                if not isinstance(item, list) or len(item) != spec["itemLength"]:
                    errors.append(
                        f"{path_label}[{index}]: expected item of length {spec['itemLength']}"
                    )
    if "itemRange" in spec:
        if not isinstance(value, list):
            errors.append(
                f"{path_label}: itemRange check applies to array, got {json_type_name(value)}"
            )
        else:
            for index, item in enumerate(value):
                errors.extend(
                    validate_range(item, spec["itemRange"], f"{path_label}[{index}]")
                )
    return errors


def build_field_matchers(
    contract: dict[str, Any],
) -> tuple[list[dict[str, Any]], list[dict[str, Any]]]:
    field_specs: list[dict[str, Any]] = []
    alias_specs: list[dict[str, Any]] = []
    for field_path, field_contract in contract["fields"].items():
        tokens = parse_field_path(field_path)
        field_specs.append(
            {
                "fieldPath": field_path,
                "tokens": tokens,
                "hasWildcard": "*" in tokens,
                "field": field_contract,
            }
        )
        aliases = field_contract.get("aliases", [])
        if isinstance(aliases, list):
            for alias in aliases:
                if not isinstance(alias, str) or not alias:
                    continue
                alias_tokens = parse_field_path(alias)
                alias_specs.append(
                    {
                        "fieldPath": field_path,
                        "alias": alias,
                        "tokens": alias_tokens,
                        "hasWildcard": "*" in alias_tokens,
                        "field": field_contract,
                    }
                )
    return field_specs, alias_specs


def check_contracted_file(
    rel: str,
    path: Path,
    contract: dict[str, Any],
    diagnostics: list[dict[str, Any]],
) -> dict[str, Any]:
    contract_id = contract["id"]
    fields_meta = contract["fields"]
    try:
        document = read_json_document(path)
    except Exception as exc:  # noqa: BLE001 - report parse failure
        add_diag(
            diagnostics,
            "invalid-json",
            f"{rel}: cannot parse JSON/JSONC: {exc}",
            file=rel,
            contract=contract_id,
            source=contract["source"],
        )
        return {
            "contract": contract_id,
            "field_count": 0,
            "fields": [],
            "observed_field_count": 0,
        }
    if not isinstance(document, dict):
        add_diag(
            diagnostics,
            "invalid-root",
            f"{rel}: root must be an object for this contract",
            file=rel,
            contract=contract_id,
            source=contract["source"],
        )
        return {
            "contract": contract_id,
            "field_count": 0,
            "fields": [],
            "observed_field_count": 0,
        }

    observed = observe_document(document)
    field_specs, alias_specs = build_field_matchers(contract)
    literal_fields = {
        spec["tokens"]: spec for spec in field_specs if not spec["hasWildcard"]
    }
    wildcard_fields = [spec for spec in field_specs if spec["hasWildcard"]]
    literal_aliases = {
        spec["tokens"]: spec for spec in alias_specs if not spec["hasWildcard"]
    }
    wildcard_aliases = [spec for spec in alias_specs if spec["hasWildcard"]]
    matched_literal_fields: set[str] = set()
    field_reports: list[dict[str, Any]] = []
    observed_tokens = [item.tokens for item in observed]
    observed_token_set = set(observed_tokens)

    for item in observed:
        canonical: str | None = None
        field_contract: dict[str, Any] | None = None
        used_alias = False
        literal_spec = literal_fields.get(item.tokens)
        if literal_spec is not None:
            canonical = literal_spec["fieldPath"]
            field_contract = literal_spec["field"]
            matched_literal_fields.add(canonical)
        else:
            wildcard_matches = [
                spec
                for spec in wildcard_fields
                if field_pattern_matches(spec["tokens"], item.tokens)
            ]
            if len(wildcard_matches) > 1:
                add_diag(
                    diagnostics,
                    "ambiguous-field-contract",
                    f"{rel}: field {item.display_path!r} matches multiple wildcard contracts: "
                    + ", ".join(sorted(spec["fieldPath"] for spec in wildcard_matches)),
                    file=rel,
                    field=item.display_path,
                    contract=contract_id,
                    source=contract["source"],
                )
                field_reports.append(
                    {
                        "path": item.display_path,
                        "status": "ambiguous",
                        "type": json_type_name(item.value),
                    }
                )
                continue
            if len(wildcard_matches) == 1:
                canonical = wildcard_matches[0]["fieldPath"]
                field_contract = wildcard_matches[0]["field"]
            else:
                alias_spec = literal_aliases.get(item.tokens)
                if alias_spec is not None:
                    canonical = alias_spec["fieldPath"]
                    field_contract = alias_spec["field"]
                    used_alias = True
                    matched_literal_fields.add(canonical)
                else:
                    wildcard_alias_matches = [
                        spec
                        for spec in wildcard_aliases
                        if field_pattern_matches(spec["tokens"], item.tokens)
                    ]
                    if len(wildcard_alias_matches) > 1:
                        add_diag(
                            diagnostics,
                            "ambiguous-field-contract",
                            f"{rel}: field {item.display_path!r} matches multiple wildcard aliases: "
                            + ", ".join(
                                sorted(spec["alias"] for spec in wildcard_alias_matches)
                            ),
                            file=rel,
                            field=item.display_path,
                            contract=contract_id,
                            source=contract["source"],
                        )
                        field_reports.append(
                            {
                                "path": item.display_path,
                                "status": "ambiguous",
                                "type": json_type_name(item.value),
                            }
                        )
                        continue
                    if len(wildcard_alias_matches) == 1:
                        canonical = wildcard_alias_matches[0]["fieldPath"]
                        field_contract = wildcard_alias_matches[0]["field"]
                        used_alias = True
        if field_contract is None or canonical is None:
            add_diag(
                diagnostics,
                "unknown-field",
                f"{rel}: unknown field {item.display_path!r}; not declared in contract {contract_id}",
                file=rel,
                field=item.display_path,
                contract=contract_id,
                source=contract["source"],
            )
            field_reports.append(
                {
                    "path": item.display_path,
                    "status": "unknown",
                    "type": json_type_name(item.value),
                }
            )
            continue
        status = "ok"
        if used_alias:
            add_diag(
                diagnostics,
                "alias-used",
                f"{rel}: field {item.display_path!r} uses alias of contract field {canonical!r}",
                severity="warning",
                file=rel,
                field=item.display_path,
                contract=contract_id,
                source=contract["source"],
            )
            status = "alias"
        expected_type = field_contract.get("type")
        nullable = bool(field_contract.get("nullable", False))
        if not type_matches(item.value, expected_type, nullable):
            expected_name = (
                expected_type
                if isinstance(expected_type, str)
                else " or ".join(str(name) for name in expected_type)
            )
            add_diag(
                diagnostics,
                "invalid-type",
                f"{rel}: {item.display_path} expected type {expected_name}, got {json_type_name(item.value)}",
                file=rel,
                field=item.display_path,
                contract=contract_id,
                source=contract["source"],
            )
            status = "invalid"
        for range_error in validate_range(
            item.value, field_contract.get("range"), item.display_path
        ):
            add_diag(
                diagnostics,
                "invalid-range",
                f"{rel}: {range_error}",
                file=rel,
                field=item.display_path,
                contract=contract_id,
                source=contract["source"],
            )
            status = "invalid"
        deprecated = field_contract.get("deprecated")
        if deprecated:
            if isinstance(deprecated, str):
                message = f"{rel}: {item.display_path} is deprecated: {deprecated}"
            else:
                message = f"{rel}: {item.display_path} is deprecated"
            add_diag(
                diagnostics,
                "deprecated-field",
                message,
                severity="warning",
                file=rel,
                field=item.display_path,
                contract=contract_id,
                source=contract["source"],
            )
        classification = field_contract.get("classification")
        consumer = field_contract.get("runtimeConsumer")
        consumer_status = field_contract.get("consumerStatus")
        if classification == "UNSUPPORTED":
            add_diag(
                diagnostics,
                "unsupported-field",
                f"{rel}: {item.display_path} is parsed but unsupported at runtime",
                severity="warning",
                file=rel,
                field=item.display_path,
                contract=contract_id,
                source=contract["source"],
                classification=classification,
            )
        elif classification == "DISCONNECTED":
            add_diag(
                diagnostics,
                "disconnected-field",
                f"{rel}: {item.display_path} is declared but disconnected from its runtime consumer",
                severity="warning",
                file=rel,
                field=item.display_path,
                contract=contract_id,
                source=contract["source"],
                classification=classification,
            )
        if (
            (consumer is None or not str(consumer).strip())
            and classification != "METADATA"
        ):
            add_diag(
                diagnostics,
                "unconsumed-field",
                f"{rel}: {item.display_path} has no runtime consumer declared",
                severity="warning",
                file=rel,
                field=item.display_path,
                contract=contract_id,
                source=contract["source"],
                classification=classification,
            )
        if consumer_status in ("pending", "unverified"):
            add_diag(
                diagnostics,
                "unverified-consumer",
                f"{rel}: {item.display_path} runtime consumer is {consumer_status}",
                severity="warning",
                file=rel,
                field=item.display_path,
                contract=contract_id,
                source=contract["source"],
                classification=classification,
            )
        field_reports.append(
            {
                "path": item.display_path,
                "contractPath": canonical,
                "observedPath": item.display_path,
                "type": json_type_name(item.value),
                "classification": classification,
                "consumerStatus": consumer_status,
                "status": status,
            }
        )

    def report_missing(
        concrete_field: str,
        contract_field: str,
        required: bool,
        wildcard: bool,
    ) -> None:
        if required:
            if wildcard and concrete_field != contract_field:
                message = (
                    f"{rel}: required field {concrete_field!r} "
                    f"(from contract pattern {contract_field!r}) is missing"
                )
            else:
                message = f"{rel}: required field {concrete_field!r} is missing from the JSON document"
        else:
            if wildcard:
                message = f"{rel}: optional wildcard contract field {contract_field!r} is absent from all matching entries"
            else:
                message = f"{rel}: optional contract field {contract_field!r} is absent"
        add_diag(
            diagnostics,
            "missing-field",
            message,
            severity="error" if required else "info",
            file=rel,
            field=concrete_field,
            contract=contract_id,
            source=contract["source"],
            classification=fields_meta[contract_field].get("classification"),
        )
        field_reports.append(
            {
                "path": concrete_field,
                "contractPath": contract_field,
                "observedPath": None,
                "type": None,
                "classification": fields_meta[contract_field].get("classification"),
                "consumerStatus": fields_meta[contract_field].get("consumerStatus"),
                "status": "missing" if required else "absent-optional",
            }
        )

    for spec in field_specs:
        field_path = spec["fieldPath"]
        field_contract = spec["field"]
        required = bool(field_contract.get("required", True))
        if not spec["hasWildcard"]:
            if field_path in matched_literal_fields:
                continue
            report_missing(field_path, field_path, required, wildcard=False)
            continue
        candidates = wildcard_bindings(spec["tokens"], observed_tokens)
        matched_any = any(
            field_pattern_matches(spec["tokens"], token) for token in observed_tokens
        )
        if required:
            if not candidates:
                report_missing(field_path, field_path, True, wildcard=True)
                continue
            for concrete in sorted(candidates):
                if concrete in observed_token_set:
                    continue
                report_missing(
                    path_from_tokens(concrete),
                    field_path,
                    True,
                    wildcard=True,
                )
        elif not matched_any:
            report_missing(field_path, field_path, False, wildcard=True)
    return {
        "contract": contract_id,
        "field_count": len(observed),
        "fields": field_reports,
        "observed_field_count": len(observed),
    }


def classify_files(
    committed_paths: Iterable[str],
    registry: dict[str, Any],
    diagnostics: list[dict[str, Any]],
) -> dict[str, dict[str, Any]]:
    files: dict[str, dict[str, Any]] = {}
    contracts = registry["contracts"]
    exclusions = registry["exclusions"]
    matched_contract_paths: set[str] = set()
    for rel in committed_paths:
        matching = [
            contract
            for contract in contracts
            if any(glob_match(rel, pattern) for pattern in contract["files"])
        ]
        if matching:
            matched_contract_paths.add(rel)
            if len(matching) > 1:
                add_diag(
                    diagnostics,
                    "ambiguous-contract",
                    f"{rel}: matches multiple contracts: "
                    + ", ".join(contract["id"] for contract in matching),
                    file=rel,
                    contract=matching[0]["id"],
                )
            contract = matching[0]
            files[rel] = {
                "status": "contracted",
                "contract": contract["id"],
                "exclusion": None,
            }
            continue
        exclusion = next(
            (
                rule
                for rule in exclusions
                if rule.get("enabled", True) and glob_match(rel, rule["pattern"])
            ),
            None,
        )
        if exclusion is not None:
            files[rel] = {
                "status": "excluded",
                "contract": None,
                "exclusion": {
                    "pattern": exclusion["pattern"],
                    "category": exclusion["category"],
                    "reason": exclusion["reason"],
                    "source": exclusion["source"],
                },
            }
        else:
            files[rel] = {
                "status": "unclassified",
                "contract": None,
                "exclusion": None,
            }
    for contract in contracts:
        for pattern in contract["files"]:
            if not any(glob_match(rel, pattern) for rel in committed_paths):
                add_diag(
                    diagnostics,
                    "unmatched-contract-pattern",
                    f"{contract['id']}: file pattern {pattern!r} matched no discovered JSON/JSONC file",
                    severity="warning",
                    contract=contract["id"],
                    source=contract["source"],
                )
    return files


def collect_git_changed_paths(root: Path, base: str | None = None) -> list[str]:
    commands: list[list[str]] = []
    if base:
        commands.append(
            [
                "git",
                "-c",
                "core.quotepath=false",
                "diff",
                "--name-only",
                "-z",
                f"{base}...HEAD",
                "--",
                "*.json",
                "*.jsonc",
            ]
        )
    commands.extend(
        [
            [
                "git",
                "-c",
                "core.quotepath=false",
                "diff",
                "--name-only",
                "-z",
                "--",
                "*.json",
                "*.jsonc",
            ],
            [
                "git",
                "-c",
                "core.quotepath=false",
                "diff",
                "--cached",
                "--name-only",
                "-z",
                "--",
                "*.json",
                "*.jsonc",
            ],
            [
                "git",
                "-c",
                "core.quotepath=false",
                "ls-files",
                "--others",
                "--exclude-standard",
                "-z",
                "--",
                "*.json",
                "*.jsonc",
            ],
        ]
    )
    changed: set[str] = set()
    for command in commands:
        result = subprocess.run(
            command,
            cwd=root,
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            check=False,
        )
        if result.returncode != 0:
            raise RuntimeError(
                f"git command failed ({' '.join(command)}): {result.stderr.strip()}"
            )
        for entry in result.stdout.split("\0"):
            if entry:
                changed.add(entry.replace("\\", "/"))
    return sorted(changed)


def filter_paths_by_globs(paths: Iterable[str], patterns: Iterable[str]) -> list[str]:
    pattern_list = list(patterns)
    return [
        rel
        for rel in paths
        if any(rel == pattern or glob_match(rel, pattern) for pattern in pattern_list)
    ]


def build_report(
    root: Path,
    *,
    file_filters: list[str] | None = None,
    changed: bool = False,
    base: str | None = None,
    verbose: bool = False,
    collect_report: bool = True,
) -> dict[str, Any]:
    declared_diagnostics: list[dict[str, Any]] = []
    registry, registry_diagnostics = load_registry(root)
    declared_diagnostics.extend(registry_diagnostics)
    discovered = discover_json_files(root, registry)
    classification_diagnostics: list[dict[str, Any]] = []
    classifications = classify_files(discovered, registry, classification_diagnostics)
    declared_diagnostics.extend(classification_diagnostics)

    selected = list(discovered)
    changed_paths: list[str] = []
    changed_note = None
    if changed:
        try:
            changed_paths = collect_git_changed_paths(root, base)
        except RuntimeError as exc:
            add_diag(
                declared_diagnostics,
                "git-changed-failed",
                str(exc),
            )
            changed_paths = []
        registry_files = set(registry["sources"])
        registry_changed = any(path in registry_files for path in changed_paths)
        if registry_changed:
            selected = list(discovered)
            changed_note = "contract registry changed; checking all discovered files"
        else:
            changed_set = set(changed_paths)
            selected = [rel for rel in discovered if rel in changed_set]
            changed_note = (
                f"checking {len(selected)} changed JSON/JSONC file(s)"
                if selected
                else "no changed JSON/JSONC files"
            )
    if file_filters:
        filtered = filter_paths_by_globs(discovered, file_filters)
        if not filtered:
            add_diag(
                declared_diagnostics,
                "file-filter-no-match",
                "file filter matched no discovered JSON/JSONC files: "
                + ", ".join(file_filters),
            )
        selected_set = set(selected)
        selected = [rel for rel in filtered if rel in selected_set]
        if changed and not selected:
            changed_note = "no checked JSON/JSONC files after --file filter"

    selected_set = set(selected)
    diagnostics: list[dict[str, Any]] = list(declared_diagnostics)
    check_diagnostics: list[dict[str, Any]] = []
    contract_by_id = {contract["id"]: contract for contract in registry["contracts"]}
    file_reports: dict[str, dict[str, Any]] = {}
    for rel in discovered:
        info = classifications[rel]
        report_entry: dict[str, Any] = {
            "status": info["status"],
            "contract": info["contract"],
            "exclusion": info["exclusion"],
            "selected": rel in selected_set,
            "field_count": 0,
            "fields": [],
            "diagnostics": [],
        }
        if rel not in selected_set:
            file_reports[rel] = report_entry
            continue
        if info["status"] == "unclassified":
            add_diag(
                check_diagnostics,
                "unclassified-file",
                f"{rel}: JSON/JSONC file is not contracted and matches no exclusion rule; add a contract or explicit exclusion with reason",
                file=rel,
            )
        elif info["status"] == "contracted":
            contract = contract_by_id[info["contract"]]
            result = check_contracted_file(rel, root / rel, contract, check_diagnostics)
            report_entry["contract"] = result["contract"]
            report_entry["field_count"] = result["field_count"]
            report_entry["fields"] = result["fields"]
        file_reports[rel] = report_entry

    diagnostics.extend(check_diagnostics)
    for entry in diagnostics:
        if entry.get("file") in file_reports:
            file_reports[entry["file"]]["diagnostics"].append(entry)
        elif entry.get("source") in file_reports:
            file_reports[entry["source"]]["diagnostics"].append(entry)

    severity_counts = {"error": 0, "warning": 0, "info": 0}
    for entry in diagnostics:
        severity = entry.get("severity", "error")
        severity_counts[severity] = severity_counts.get(severity, 0) + 1
    status_counts = {"contracted": 0, "excluded": 0, "unclassified": 0}
    for rel in discovered:
        status_counts[classifications[rel]["status"]] += 1
    selected_status_counts = {"contracted": 0, "excluded": 0, "unclassified": 0}
    for rel in selected:
        selected_status_counts[classifications[rel]["status"]] += 1
    category_counts: dict[str, int] = {}
    for rel in discovered:
        exclusion = classifications[rel]["exclusion"]
        if exclusion:
            category_counts[exclusion["category"]] = (
                category_counts.get(exclusion["category"], 0) + 1
            )
    runtime_tests = [
        case
        for contract in registry["contracts"]
        for case in contract["runtimeTests"]
    ]
    errors = severity_counts.get("error", 0)
    report: dict[str, Any] = {
        "schemaVersion": 1,
        "mode": "static",
        "executedRuntimeTests": False,
        "root": str(root),
        "selectedFiles": selected,
        "changedPaths": changed_paths if changed else [],
        "changedNote": changed_note,
        "summary": {
            "discoveredFiles": len(discovered),
            "selectedFiles": len(selected),
            "contractedFiles": status_counts["contracted"],
            "excludedFiles": status_counts["excluded"],
            "unclassifiedFiles": status_counts["unclassified"],
            "selectedByStatus": selected_status_counts,
            "excludedByCategory": dict(sorted(category_counts.items())),
            "diagnostics": severity_counts,
            "errors": errors,
            "warnings": severity_counts.get("warning", 0),
            "infos": severity_counts.get("info", 0),
            "passed": errors == 0,
            "runtimeTestsDeclared": len(runtime_tests),
            "runtimeTestsExecuted": 0,
        },
        "registry": {
            "sources": registry["sources"],
            "contracts": [
                {
                    "id": contract["id"],
                    "source": contract["source"],
                    "files": contract["files"],
                    "fieldCount": len(contract["fields"]),
                    "runtimeTestCount": len(contract["runtimeTests"]),
                }
                for contract in registry["contracts"]
            ],
            "exclusionRuleCount": len(registry["exclusions"]),
            "ignoredDirectories": sorted(
                info["name"] for info in registry["ignore_dirs"].values()
            ),
        },
        "diagnostics": diagnostics,
        "files": (
            [{"path": rel, **file_reports[rel]} for rel in discovered]
            if collect_report
            else []
        ),
    }
    return report


def format_text_report(report: dict[str, Any], verbose: bool = False) -> str:
    summary = report["summary"]
    lines: list[str] = []
    lines.append("JSON contract check (static)")
    lines.append(f"root: {report['root']}")
    if report.get("changedNote"):
        lines.append(f"changed: {report['changedNote']}")
    lines.append(
        "discovered files: "
        f"{summary['discoveredFiles']} "
        f"(contracted {summary['contractedFiles']}, "
        f"excluded {summary['excludedFiles']}, "
        f"unclassified {summary['unclassifiedFiles']})"
    )
    lines.append(
        f"checked files: {summary['selectedFiles']}; "
        f"contracted checked: {summary['selectedByStatus']['contracted']}; "
        f"runtime tests declared: {summary['runtimeTestsDeclared']} "
        f"(executed: {summary['runtimeTestsExecuted']})"
    )
    lines.append(
        "diagnostics: "
        f"{summary['errors']} error(s), "
        f"{summary['warnings']} warning(s), "
        f"{summary['infos']} info(s)"
    )
    if summary.get("excludedByCategory"):
        lines.append("excluded by category:")
        for category, count in summary["excludedByCategory"].items():
            lines.append(f"  {category}: {count}")
    lines.append("contracts:")
    for contract in report["registry"]["contracts"]:
        lines.append(
            f"  {contract['id']}: {len(contract['files'])} file pattern(s), "
            f"{contract['fieldCount']} field contract(s), "
            f"{contract['runtimeTestCount']} runtime test(s) "
            f"[{contract['source']}]"
        )
    if report["diagnostics"]:
        lines.append("diagnostics:")
        order = {"error": 0, "warning": 1, "info": 2}
        for entry in sorted(
            report["diagnostics"],
            key=lambda item: (
                order.get(item.get("severity", "error"), 9),
                item.get("file", item.get("source", "")),
                item.get("field", ""),
                item.get("code", ""),
            ),
        ):
            location = entry.get("file") or entry.get("source") or ""
            field = entry.get("field")
            where = f"{location}:{field}" if field else location
            lines.append(
                f"  {entry.get('severity', 'error').upper()} "
                f"[{entry.get('code')}] {where} {entry.get('message', '')}"
            )
    files = report.get("files", [])
    contracted_selected = [
        entry for entry in files if entry.get("selected") and entry["status"] == "contracted"
    ]
    if contracted_selected:
        lines.append("contracted coverage:")
        for entry in contracted_selected:
            lines.append(
                f"  {entry['path']}: {entry['contract']} "
                f"({entry['field_count']} observed field(s), "
                f"{len(entry['diagnostics'])} diagnostic(s))"
            )
    unclassified = [
        entry for entry in files if entry.get("selected") and entry["status"] == "unclassified"
    ]
    if unclassified:
        lines.append("unclassified files:")
        for entry in unclassified:
            lines.append(f"  {entry['path']}")
    if verbose:
        lines.append("all discovered files:")
        for entry in files:
            if entry["status"] == "excluded" and entry.get("exclusion"):
                detail = entry["exclusion"]["category"]
            elif entry["status"] == "contracted":
                detail = entry["contract"] or ""
            else:
                detail = "unclassified"
            marker = "selected" if entry.get("selected") else "not-selected"
            lines.append(f"  {entry['path']} [{entry['status']}: {detail}] ({marker})")
    else:
        lines.append(
            "per-file coverage for excluded files: use --format json or --verbose"
        )
    lines.append("RESULT: " + ("PASS" if summary["passed"] else "FAIL"))
    return "\n".join(lines)


def build_runtime_plan(root: Path) -> tuple[dict[str, Any], int]:
    registry, diagnostics = load_registry(root)
    cases: list[dict[str, Any]] = []
    for contract in registry["contracts"]:
        for case in contract["runtimeTests"]:
            runner = case["runner"]
            runner_path = runner.get("path")
            resolved = (root / runner_path).as_posix() if runner_path else None
            cases.append(
                {
                    "id": case["id"],
                    "contract": case["contract"],
                    "source": case["source"],
                    "file": case["file"],
                    "field": case["field"],
                    "description": case.get("description", ""),
                    "mutation": case["mutation"],
                    "expect": case.get("expect"),
                    "runner": runner,
                    "resolvedRunnerPath": resolved,
                    "runnerPathExists": bool(
                        runner_path and (root / runner_path).is_file()
                    ),
                }
            )
    errors = [entry for entry in diagnostics if entry.get("severity") == "error"]
    plan = {
        "schemaVersion": 1,
        "mode": "runtime-plan",
        "executed": False,
        "root": str(root),
        "runtimeTestsDeclared": len(cases),
        "runtimeTestsExecuted": 0,
        "cases": cases,
        "diagnostics": diagnostics,
        "passed": not errors,
    }
    return plan, 0 if not errors else 1


class RuntimeMutationDriver:
    """Executes one explicitly requested declared runtime mutation runner.

    Static checks and builds never call this class. Runtime execution is only
    reachable through the separate ``--runtime-run CASE_ID`` entry point.
    """

    def plan(self, root: Path) -> tuple[dict[str, Any], int]:
        return build_runtime_plan(root)

    def run(self, root: Path, case_id: str) -> tuple[dict[str, Any], int]:
        plan, status = build_runtime_plan(root)
        if status != 0:
            return plan, status
        case = next((entry for entry in plan["cases"] if entry["id"] == case_id), None)
        if case is None:
            plan["requestedCase"] = case_id
            plan["error"] = f"runtime test case {case_id!r} not found"
            return plan, 2
        plan["mode"] = "runtime-run"
        plan["requestedCase"] = case_id
        runner = case.get("runner") or {}
        command = runner.get("command")
        if not command:
            plan["executed"] = False
            plan["runtimeTestsExecuted"] = 0
            plan["driverStatus"] = "not_configured"
            plan["message"] = "runtime case has no runner command"
            return plan, 2
        if isinstance(command, str):
            command = shlex.split(command)
        else:
            command = [str(part) for part in command]
        runner_path = runner.get("path")
        if runner_path:
            resolved = (root / runner_path).resolve()
            try:
                resolved.relative_to(root.resolve())
            except ValueError:
                plan["executed"] = False
                plan["error"] = "runner path escapes repository root"
                return plan, 2
            if not resolved.exists():
                plan["executed"] = False
                plan["runtimeTestsExecuted"] = 0
                plan["driverStatus"] = "runner_missing"
                plan["message"] = f"runner path does not exist: {runner_path}"
                return plan, 2
        try:
            completed = subprocess.run(
                command,
                cwd=str(root),
                capture_output=True,
                text=True,
                encoding="utf-8",
                errors="replace",
                timeout=900,
            )
        except (OSError, subprocess.SubprocessError) as exc:
            plan["executed"] = False
            plan["runtimeTestsExecuted"] = 0
            plan["driverStatus"] = "launch_failed"
            plan["error"] = f"{type(exc).__name__}: {exc}"
            return plan, 2
        plan["executed"] = True
        plan["runtimeTestsExecuted"] = 1
        plan["driverStatus"] = "completed"
        plan["exitCode"] = completed.returncode
        plan["stdoutTail"] = completed.stdout[-4000:]
        plan["stderrTail"] = completed.stderr[-4000:]
        plan["passed"] = completed.returncode == 0
        plan["message"] = (
            "runtime runner completed"
            if completed.returncode == 0
            else f"runtime runner exited {completed.returncode}"
        )
        return plan, 0 if completed.returncode == 0 else 1


def format_runtime_plan_text(plan: dict[str, Any]) -> str:
    lines = [
        "JSON contract runtime mutation plan (NOT executed)",
        f"root: {plan['root']}",
        f"runtime tests declared: {plan['runtimeTestsDeclared']}",
    ]
    if plan["diagnostics"]:
        lines.append("diagnostics:")
        for entry in plan["diagnostics"]:
            lines.append(
                f"  {entry.get('severity', 'error').upper()} "
                f"[{entry.get('code')}] {entry.get('message', '')}"
            )
    if plan["cases"]:
        lines.append("cases:")
        for case in plan["cases"]:
            lines.append(
                f"  {case['id']} [{case['contract']}] "
                f"{case['file']}#{case['field']}"
            )
            if case.get("description"):
                lines.append(f"    description: {case['description']}")
            lines.append(f"    mutation: {json.dumps(case['mutation'], ensure_ascii=False)}")
            if case.get("expect") is not None:
                lines.append(f"    expect: {json.dumps(case['expect'], ensure_ascii=False)}")
            lines.append(
                f"    runner: {json.dumps(case['runner'], ensure_ascii=False)}"
            )
    else:
        lines.append("cases: none declared")
    lines.append(
        "static mode remains separate; runtime mutation tests are never run by default or by builds"
    )
    return "\n".join(lines)


def run_self_test() -> int:
    checks = 0

    def check(condition: bool, message: str) -> None:
        nonlocal checks
        checks += 1
        if not condition:
            raise AssertionError(message)

    check(glob_match("config/a.json", "config/*.json"), "single-level glob")
    check(not glob_match("config/x/a.json", "config/*.json"), "* must not cross /")
    check(glob_match("config/x/a.json", "config/**/*.json"), "recursive glob")
    check(glob_match("config/a.json", "config/**/*.json"), "**/ should allow zero dirs")
    check(glob_match("config/a.json", "config/a.j?on"), "? glob")

    observed = observe_document(
        {
            "wheels": [
                {"hub": [1, 2, 3], "steer": True},
                {"hub": [4, 5, 6], "steer": False},
            ],
            "torqueCurve": [[900, 120], [3000, 180]],
            "speedTargets": {"topSpeedKmh": 82.8},
            "empty": {},
        }
    )
    observed_paths = [item.path for item in observed]
    check("wheels" in observed_paths, "array container observed")
    check("wheels[].hub" in observed_paths, "array item path normalised")
    check("wheels[].steer" in observed_paths, "array scalar path normalised")
    check("torqueCurve" in observed_paths, "primitive matrix stays one leaf")
    check("speedTargets.topSpeedKmh" in observed_paths, "nested object path")
    check("empty" in observed_paths, "empty object observed as leaf")

    range_errors = validate_range(
        [1, 2],
        {"length": 3, "itemType": "number", "itemRange": {"min": 0, "max": 1}},
        "vec",
    )
    check(any("length 2 != required 3" in error for error in range_errors), "length check")
    check(any("> max 1" in error for error in range_errors), "item range check")
    check(
        validate_range("welded", {"values": ["welded", "open"]}, "diff") == [],
        "allowed values",
    )
    check(
        any("not one of allowed" in e for e in validate_range("nope", {"values": ["welded"]}, "diff")),
        "rejected allowed value",
    )

    diagnostics: list[dict[str, Any]] = []
    contract = {
        "id": "sample",
        "source": "config/contracts/sample.json",
        "files": ["config/sample.json"],
        "runtimeTests": [],
        "fields": {
            "live": {
                "type": "number",
                "units": "m",
                "range": {"min": 1, "max": 5},
                "validation": "1..5",
                "runtimeConsumer": "src/sample.cpp:live",
                "observableEffect": "visible",
                "reloadMechanism": "poll",
                "classification": "LIVE",
                "consumerStatus": "verified",
            },
            "oldName": {
                "type": "string",
                "units": None,
                "range": None,
                "validation": "string",
                "runtimeConsumer": "src/sample.cpp:live",
                "observableEffect": "visible",
                "reloadMechanism": "poll",
                "classification": "LIVE",
                "consumerStatus": "verified",
                "aliases": ["legacyName"],
            },
            "deprecatedField": {
                "type": "boolean",
                "units": None,
                "range": None,
                "validation": "bool",
                "runtimeConsumer": "src/sample.cpp:deprecated",
                "observableEffect": "legacy",
                "reloadMechanism": "poll",
                "classification": "LIVE",
                "consumerStatus": "verified",
                "deprecated": "use live",
                "required": False,
            },
            "disconnectedField": {
                "type": "number",
                "units": None,
                "range": None,
                "validation": "number",
                "runtimeConsumer": "src/sample.cpp:old",
                "observableEffect": "none",
                "reloadMechanism": "poll",
                "classification": "DISCONNECTED",
                "consumerStatus": "verified",
                "required": False,
            },
            "unsupportedField": {
                "type": "number",
                "units": None,
                "range": None,
                "validation": "number",
                "runtimeConsumer": None,
                "observableEffect": "none",
                "reloadMechanism": "poll",
                "classification": "UNSUPPORTED",
                "consumerStatus": "none",
                "required": False,
            },
            "requiredMissing": {
                "type": "number",
                "units": None,
                "range": None,
                "validation": "number",
                "runtimeConsumer": "src/sample.cpp:missing",
                "observableEffect": "visible",
                "reloadMechanism": "poll",
                "classification": "LIVE",
                "consumerStatus": "verified",
            },
            "optionalMissing": {
                "type": "number",
                "units": None,
                "range": None,
                "validation": "number",
                "runtimeConsumer": "src/sample.cpp:optional",
                "observableEffect": "visible",
                "reloadMechanism": "poll",
                "classification": "LIVE",
                "consumerStatus": "verified",
                "required": False,
            },
        },
    }
    with tempfile.TemporaryDirectory() as temp_dir:
        temp_root = Path(temp_dir)
        sample = temp_root / "config/sample.json"
        sample.parent.mkdir(parents=True)
        sample.write_text(
            json.dumps(
                {
                    "live": 99,
                    "legacyName": "ok",
                    "deprecatedField": True,
                    "disconnectedField": 1,
                    "unsupportedField": 2,
                    "unknownField": 3,
                }
            ),
            encoding="utf-8",
        )
        result = check_contracted_file("config/sample.json", sample, contract, diagnostics)
        codes = {entry["code"] for entry in diagnostics}
        check("invalid-range" in codes, "range error reported")
        check("alias-used" in codes, "alias diagnostic reported")
        check("deprecated-field" in codes, "deprecated diagnostic reported")
        check("disconnected-field" in codes, "disconnected diagnostic reported")
        check("unsupported-field" in codes, "unsupported diagnostic reported")
        check("unconsumed-field" in codes, "unconsumed diagnostic reported")
        check("unknown-field" in codes, "unknown diagnostic reported")
        check("missing-field" in codes, "missing field diagnostic reported")
        check(result["field_count"] >= 1, "field report count")
        check(
            any(
                entry["code"] == "missing-field"
                and entry["severity"] == "info"
                and entry["field"] == "optionalMissing"
                for entry in diagnostics
            ),
            "optional missing is informational",
        )
        malformed = temp_root / "config/bad.json"
        malformed.write_text("{ // comment\n \"a\": 1, }", encoding="utf-8")
        bad_diags: list[dict[str, Any]] = []
        check_contracted_file("config/bad.json", malformed, contract, bad_diags)
        check(any(entry["code"] == "invalid-json" for entry in bad_diags), "invalid JSON reported")

        # Wildcard field-path parsing, matching, and validation.
        check(parse_field_path("wheels[].hub") == ("wheels", "[]", "hub"), "array path tokens")
        check(parse_field_path("effects.*.color") == ("effects", "*", "color"), "wildcard tokens")
        check(
            field_pattern_matches(
                ("effects", "*", "color"), ("effects", "boost.start", "color")
            ),
            "wildcard matches one key segment containing dots",
        )
        check(
            not field_pattern_matches(
                ("effects", "*", "color"), ("effects", "a", "b", "color")
            ),
            "wildcard does not cross path segments",
        )
        check(
            not field_pattern_matches(("effects", "*", "color"), ("effects", "[]", "color")),
            "wildcard does not match array marker",
        )

        def wild_field(required: bool = True, range_spec: Any = None) -> dict[str, Any]:
            return {
                "type": "number",
                "units": None,
                "range": range_spec,
                "validation": "wild field",
                "runtimeConsumer": "src/wild.cpp:field",
                "observableEffect": "wild effect",
                "reloadMechanism": "poll",
                "classification": "LIVE",
                "consumerStatus": "verified",
                "required": required,
            }

        color_field = {
            **wild_field(
                required=False,
                range_spec={"length": 3, "itemType": "number", "itemRange": {"min": 0, "max": 1}},
            ),
            "type": "array",
        }
        asset_field = {
            "type": "string",
            "units": None,
            "range": {"minLength": 1},
            "validation": "asset",
            "runtimeConsumer": "src/wild.cpp:asset",
            "observableEffect": "asset effect",
            "reloadMechanism": "poll",
            "classification": "LIVE",
            "consumerStatus": "verified",
        }
        wildcard_contract = {
            "id": "wild",
            "source": "config/contracts/wild.json",
            "files": ["config/wild.json"],
            "runtimeTests": [],
            "fields": {
                "effects.*.enabled": {
                    **wild_field(),
                    "type": "boolean",
                },
                "effects.*.color": color_field,
                "cues.*.asset": asset_field,
            },
        }
        wild_root = temp_root / "wild"
        wild_root.mkdir()
        wild_file = wild_root / "wild.json"
        wild_file.write_text(
            json.dumps(
                {
                    "effects": {
                        "boost.start": {"enabled": True, "color": [1.0, 0.5, 0.0]},
                        "demolition.received": {"enabled": False},
                    },
                    "cues": {"boost.loop": {"asset": "vehicle/boost"}},
                }
            ),
            encoding="utf-8",
        )
        wild_diags: list[dict[str, Any]] = []
        check_contracted_file("wild.json", wild_file, wildcard_contract, wild_diags)
        check(wild_diags == [], "valid wildcard document produces no diagnostics")

        wild_file.write_text(
            json.dumps(
                {
                    "effects": {
                        "boost.start": {"enabled": True, "color": [2.0, 0.0, 0.0]},
                        "missing.enabled": {"color": [1.0, 1.0, 1.0]},
                        "boost.bad": {"bogus": 1},
                    },
                    "cues": {"jump": {"asset": "vehicle/jump", "extra": 1}},
                }
            ),
            encoding="utf-8",
        )
        wild_diags = []
        check_contracted_file("wild.json", wild_file, wildcard_contract, wild_diags)
        check(
            any(
                entry["code"] == "invalid-range"
                and entry["field"] == "effects.boost.start.color"
                for entry in wild_diags
            ),
            "wildcard range validation reports concrete path",
        )
        check(
            any(
                entry["code"] == "missing-field"
                and entry["severity"] == "error"
                and entry["field"] == "effects.missing.enabled.enabled"
                for entry in wild_diags
            ),
            "wildcard missing required field detected per dynamic entry",
        )
        check(
            any(
                entry["code"] == "unknown-field"
                and entry["field"] == "effects.boost.bad.bogus"
                for entry in wild_diags
            ),
            "wildcard unknown field reports concrete path",
        )
        check(
            any(
                entry["code"] == "unknown-field"
                and entry["field"] == "cues.jump.extra"
                for entry in wild_diags
            ),
            "wildcard map unknown field detected",
        )
        ambiguous_contract = {
            "id": "ambiguous",
            "source": "config/contracts/ambiguous.json",
            "files": ["config/ambiguous.json"],
            "runtimeTests": [],
            "fields": {
                "a.*.c": wild_field(),
                "a.b.*": wild_field(),
            },
        }
        ambiguous_file = wild_root / "ambiguous.json"
        ambiguous_file.write_text(json.dumps({"a": {"b": {"c": 1}}}), encoding="utf-8")
        ambiguous_diags: list[dict[str, Any]] = []
        check_contracted_file("ambiguous.json", ambiguous_file, ambiguous_contract, ambiguous_diags)
        check(
            any(entry["code"] == "ambiguous-field-contract" for entry in ambiguous_diags),
            "ambiguous wildcard match is reported",
        )

        # End-to-end mini repository classification and checking.
        mini_root = temp_root / "mini"
        mini_root.mkdir()
        reg_dir = mini_root / "config/contracts"
        reg_dir.mkdir(parents=True)
        good_contract = {
            "id": "mini",
            "files": ["config/mini.json"],
            "fields": {
                "value": {
                    "type": "number",
                    "units": None,
                    "range": {"min": 1, "max": 2},
                    "validation": "1..2",
                    "runtimeConsumer": "src/mini.cpp:value",
                    "observableEffect": "mini value",
                    "reloadMechanism": "poll",
                    "classification": "LIVE",
                    "consumerStatus": "verified",
                }
            },
            "runtimeTests": [],
        }
        (reg_dir / "contracts.json").write_text(
            json.dumps({"schemaVersion": 1, "contracts": [good_contract]}),
            encoding="utf-8",
        )
        (reg_dir / "classification.json").write_text(
            json.dumps(
                {
                    "schemaVersion": 1,
                    "discovery": {
                        "ignoreDirectories": [
                            {"name": "build", "reason": "generated"},
                            {"name": ".git", "reason": "git metadata"},
                        ]
                    },
                    "exclusions": [
                        {
                            "pattern": "config/excluded/**/*.json",
                            "category": "generated",
                            "reason": "generated fixture",
                        },
                        {
                            "pattern": "config/contracts/*.json",
                            "category": "contract-registry-metadata",
                            "reason": "registry itself",
                        },
                    ],
                }
            ),
            encoding="utf-8",
        )
        (mini_root / "config/mini.json").write_text(
            json.dumps({"value": 2}), encoding="utf-8"
        )
        (mini_root / "config/excluded").mkdir(parents=True)
        (mini_root / "config/excluded/x.json").write_text("not json", encoding="utf-8")
        (mini_root / "config/unclassified.json").write_text(
            json.dumps({"x": 1}), encoding="utf-8"
        )
        (mini_root / "build").mkdir()
        (mini_root / "build/ignored.json").write_text("not json", encoding="utf-8")
        mini_report = build_report(mini_root)
        check(mini_report["summary"]["unclassifiedFiles"] == 1, "unclassified file counted")
        check(not mini_report["summary"]["passed"], "unclassified file fails check")
        check(
            any(d["code"] == "unclassified-file" for d in mini_report["diagnostics"]),
            "unclassified file diagnostic",
        )
        # Excluded invalid JSON is not parsed; classifying it completes coverage.
        (reg_dir / "classification.json").write_text(
            json.dumps(
                {
                    "schemaVersion": 1,
                    "discovery": {
                        "ignoreDirectories": [
                            {"name": "build", "reason": "generated"},
                            {"name": ".git", "reason": "git metadata"},
                        ]
                    },
                    "exclusions": [
                        {
                            "pattern": "config/contracts/*.json",
                            "category": "contract-registry-metadata",
                            "reason": "registry itself",
                        },
                        {
                            "pattern": "config/excluded/**/*.json",
                            "category": "generated",
                            "reason": "generated fixture",
                        },
                        {
                            "pattern": "config/unclassified.json",
                            "category": "excluded",
                            "reason": "test exclusion",
                        },
                    ],
                }
            ),
            encoding="utf-8",
        )
        mini_report = build_report(mini_root)
        check(mini_report["summary"]["unclassifiedFiles"] == 0, "coverage completed")
        check(mini_report["summary"]["errors"] == 0, "clean mini check passes")
        filtered = build_report(mini_root, file_filters=["config/mini.json"])
        check(filtered["summary"]["selectedFiles"] == 1, "--file filter")
        check(filtered["summary"]["passed"], "filtered check passes")

        # Runtime plan must never execute a declared runner command.
        marker = mini_root / "runtime-ran.marker"
        (mini_root / "devscripts").mkdir(parents=True, exist_ok=True)
        (mini_root / "devscripts" / "future-runtime-driver.py").write_text(
            "# test runner placeholder; command executes directly\n",
            encoding="utf-8",
        )
        runtime_contract = dict(good_contract)
        runtime_contract["runtimeTests"] = [
            {
                "id": "mutation-1",
                "file": "config/mini.json",
                "field": "value",
                "description": "Would set value to 1",
                "mutation": {"path": "value", "value": 1},
                "expect": {"event": "mini.value.changed"},
                "runner": {
                    "path": "devscripts/future-runtime-driver.py",
                    "command": ["python", "-c", f"open({str(marker)!r}, 'w').write('ran')"],
                },
            }
        ]
        (reg_dir / "contracts.json").write_text(
            json.dumps({"schemaVersion": 1, "contracts": [runtime_contract]}),
            encoding="utf-8",
        )
        plan, plan_status = RuntimeMutationDriver().plan(mini_root)
        check(plan_status == 0, "runtime plan succeeds")
        check(plan["executed"] is False, "runtime plan does not execute")
        check(plan["runtimeTestsDeclared"] == 1, "runtime case loaded")
        check(plan["cases"][0]["runner"]["path"], "runner path loaded")
        check(not marker.exists(), "runtime runner command not executed")
        run_plan, run_status = RuntimeMutationDriver().run(mini_root, "mutation-1")
        check(run_status == 0 and run_plan["executed"], "runtime driver executes explicit case")
        check(run_plan["runtimeTestsExecuted"] == 1, "runtime execution counted")
        check(marker.exists(), "runtime runner command executed")

    # Current repository must be fully classified and pass static checking.
    current_report = build_report(REPO_ROOT)
    check(current_report["summary"]["discoveredFiles"] > 0, "repo discovery")
    check(current_report["summary"]["unclassifiedFiles"] == 0, "repo fully classified")
    check(
        current_report["summary"]["contractedFiles"] >= 2,
        "repo has initial vehicle contracts",
    )
    check(current_report["summary"]["errors"] == 0, "repo static check has no errors")
    check(
        current_report["summary"]["runtimeTestsExecuted"] == 0,
        "static check never executes runtime tests",
    )
    print(f"check-json-contracts self-test: PASS ({checks} checks)")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Check repository JSON/JSONC files against explicit field contracts."
    )
    parser.add_argument("--root", default=str(REPO_ROOT), help="Repository root")
    parser.add_argument(
        "--format",
        choices=("text", "json"),
        default="text",
        help="Output format (default: text)",
    )
    parser.add_argument(
        "--changed",
        action="store_true",
        help="Check only JSON/JSONC paths changed in git (staged, unstaged, untracked)",
    )
    parser.add_argument(
        "--base",
        help="Optional git ref added to --changed (diff BASE...HEAD)",
    )
    parser.add_argument(
        "--file",
        action="append",
        default=[],
        help="Filter to a repo-relative path or glob; repeatable",
    )
    parser.add_argument(
        "--verbose",
        action="store_true",
        help="Text mode: list every discovered file and its classification",
    )
    parser.add_argument(
        "--runtime-plan",
        action="store_true",
        help="Separate runtime entry point: list runtimeTests cases without executing them",
    )
    parser.add_argument(
        "--runtime-run",
        metavar="CASE_ID",
        help="Separate runtime entry point: extension driver (not implemented yet; executes nothing)",
    )
    parser.add_argument(
        "--self-test",
        action="store_true",
        help="Run lightweight internal self-tests",
    )
    args = parser.parse_args(argv)

    if args.self_test:
        try:
            return run_self_test()
        except AssertionError as exc:
            print(f"check-json-contracts self-test: FAIL: {exc}", file=sys.stderr)
            return 1

    root = Path(args.root).resolve()
    if args.runtime_plan or args.runtime_run:
        driver = RuntimeMutationDriver()
        if args.runtime_run:
            result, status = driver.run(root, args.runtime_run)
        else:
            result, status = driver.plan(root)
        if args.format == "json":
            print(json.dumps(result, indent=2, ensure_ascii=False))
        else:
            print(format_runtime_plan_text(result))
            if result.get("message"):
                print(f"driver: {result['driverStatus']}: {result['message']}")
        return status

    report = build_report(
        root,
        file_filters=args.file,
        changed=args.changed,
        base=args.base,
        verbose=args.verbose,
    )
    if args.format == "json":
        print(json.dumps(report, indent=2, ensure_ascii=False))
    else:
        print(format_text_report(report, verbose=args.verbose))
    return 0 if report["summary"]["passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
