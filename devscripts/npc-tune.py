#!/usr/bin/env python3
"""Comment-preserving NPC tuning editor.

Examples:
    python devscripts/npc-tune.py show tdm_ultra
    python devscripts/npc-tune.py set tdm_ultra techniques.bhop.start_chance_per_tick 0.03
    python devscripts/npc-tune.py set tier:ultra_elite dash_cooldown_ticks 300
    python devscripts/npc-tune.py set global techniques.dash.optional_chance 0.15
    python devscripts/npc-tune.py validate
    python devscripts/npc-tune.py --self-test

The writer replaces a scalar token or inserts a scalar key, creating missing
parent object blocks when needed. It never reorders keys, removes comments, or
rewrites the whole file.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BEHAVIOR = ROOT / "config" / "behavior-profiles.json"
DIFFICULTY = ROOT / "config" / "npc-difficulty.json"

sys.path.insert(0, str(ROOT / "devscripts"))
from jsonc import strip_comments  # noqa: E402


class TuneError(Exception):
    pass


def read_raw(path: Path) -> str:
    with open(path, "r", encoding="utf-8", newline="") as handle:
        return handle.read()


def write_raw(path: Path, text: str) -> None:
    fd, temp = tempfile.mkstemp(prefix=path.name + ".", suffix=".tmp", dir=str(path.parent))
    try:
        with os.fdopen(fd, "w", encoding="utf-8", newline="") as handle:
            handle.write(text)
        os.replace(temp, path)
    finally:
        if os.path.exists(temp):
            os.unlink(temp)


def load_jsonc(path: Path):
    return json.loads(strip_comments(read_raw(path)))


def split_lines(text: str):
    raw = text.splitlines(keepends=True)
    clean = strip_comments(text).splitlines(keepends=True)
    if len(raw) != len(clean):
        # strip_comments preserves newlines; a mismatch means the file has an
        # unusual comment form. Refuse rather than edit the wrong line.
        raise TuneError("cannot map comment-stripped lines back to the source")
    return raw, clean


def _brace_delta(line: str) -> tuple[int, int]:
    depth = 0
    bracket = 0
    in_string = False
    escaped = False
    for char in line:
        if in_string:
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == '"':
                in_string = False
            continue
        if char == '"':
            in_string = True
        elif char == "{":
            depth += 1
        elif char == "}":
            depth -= 1
        elif char == "[":
            bracket += 1
        elif char == "]":
            bracket -= 1
    return depth, bracket


def find_matching_brace(clean, start: int) -> int:
    depth = 0
    seen = False
    for index in range(start, len(clean)):
        in_string = False
        escaped = False
        for char in clean[index]:
            if in_string:
                if escaped:
                    escaped = False
                elif char == "\\":
                    escaped = True
                elif char == '"':
                    in_string = False
                continue
            if char == '"':
                in_string = True
            elif char == "{":
                depth += 1
                seen = True
            elif char == "}":
                depth -= 1
                if seen and depth == 0:
                    return index
    raise TuneError("unterminated object")


def find_matching_bracket(clean, start: int) -> int:
    depth = 0
    seen = False
    for index in range(start, len(clean)):
        _, delta = _brace_delta(clean[index])
        if delta:
            seen = True
        depth += delta
        if seen and depth == 0:
            return index
    raise TuneError("unterminated array")


def find_key_line(clean, start: int, end: int, key: str) -> int | None:
    """Find an immediate child key line in the object spanning start..end."""
    depth = 0
    for index in range(start, end + 1):
        before = depth
        depth += _brace_delta(clean[index])[0]
        if index == start:
            continue
        # Immediate children are at depth 1 after the opening brace.
        if before == 1 and re.match(r'^\s*"' + re.escape(key) + r'"\s*:', clean[index]):
            return index
    return None


def value_span(line: str) -> tuple[int, int]:
    colon = line.find(":")
    if colon < 0:
        raise TuneError("line has no value")
    start = colon + 1
    while start < len(line) and line[start] in " \t":
        start += 1
    in_string = False
    escaped = False
    index = start
    while index < len(line):
        char = line[index]
        if in_string:
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == '"':
                in_string = False
                index += 1
                break
        else:
            if char == '"':
                in_string = True
            elif char in ",}]\r\n":
                break
        index += 1
    return start, index


def json_scalar(raw: str):
    try:
        return json.loads(raw)
    except json.JSONDecodeError:
        return raw


def encoded_value(value) -> str:
    if isinstance(value, str):
        return json.dumps(value)
    if isinstance(value, bool):
        return "true" if value else "false"
    if isinstance(value, (int, float)):
        return json.dumps(value)
    if value is None:
        return "null"
    raise TuneError("only scalar values can be written")


def object_ranges(clean, array_start: int, array_end: int):
    index = array_start + 1
    while index < array_end:
        if "{" in clean[index]:
            end = find_matching_brace(clean, index)
            yield index, end
            index = end + 1
        else:
            index += 1


def find_named_object(clean, array_start: int, array_end: int, name: str):
    for start, end in object_ranges(clean, array_start, array_end):
        text = "".join(clean[start:end + 1])
        # Array elements other than the last carry a trailing comma after the
        # closing brace; strip it so the isolated object is valid JSON.
        text = strip_comments(text).rstrip()
        if text.endswith(","):
            text = text[:-1].rstrip()
        try:
            data = json.loads(text)
        except json.JSONDecodeError:
            continue
        if data.get("id") == name:
            return start, end
    return None


def find_profile_range(clean, name: str):
    for index, line in enumerate(clean):
        if re.match(r'^\s*"profiles"\s*:\s*\[', line):
            end = find_matching_bracket(clean, index)
            found = find_named_object(clean, index, end, name)
            if found:
                return found
            raise TuneError(f"profile '{name}' not found")
    raise TuneError("profiles array not found")


def find_tier_range(clean, name: str):
    for index, line in enumerate(clean):
        if re.match(r'^\s*"skill_tiers"\s*:\s*\{', line):
            end = find_matching_brace(clean, index)
            key_line = find_key_line(clean, index, end, name)
            if key_line is None:
                raise TuneError(f"skill tier '{name}' not found")
            return key_line, find_matching_brace(clean, key_line)
    raise TuneError("skill_tiers object not found")


def find_root_range(raw, clean):
    return 0, len(clean) - 1


def resolve_child(clean, raw, start: int, end: int, key: str):
    line = find_key_line(clean, start, end, key)
    if line is None:
        return None
    value_start, _ = value_span(clean[line])
    if value_start < len(clean[line]) and clean[line][value_start] == "{":
        return line, find_matching_brace(clean, line)
    return line, line


def line_indent(line: str) -> int:
    return len(line) - len(line.lstrip(" \t"))


def last_content_line(clean, start: int, end: int) -> int | None:
    for index in range(end - 1, start, -1):
        stripped = clean[index].strip()
        if stripped and not stripped.startswith("//"):
            return index
    return None


def ensure_trailing_comma(raw, index: int) -> None:
    content = raw[index]
    if content.rstrip().endswith(","):
        return
    newline = "\r\n" if content.endswith("\r\n") else "\n"
    raw[index] = content.rstrip("\r\n") + "," + newline


def insert_child_object(raw, clean, start: int, end: int, key: str):
    """Insert an empty object child, returning its new (start, end) range."""
    parent_indent = line_indent(raw[start])
    child_indent = " " * (parent_indent + 2)
    newline = "\r\n" if raw[start].endswith("\r\n") else "\n"
    last = last_content_line(clean, start, end)
    if last is not None:
        ensure_trailing_comma(raw, last)
    # Two lines, so the next insertion can put a child before the closing brace.
    raw.insert(end, child_indent + f'"{key}": {{' + newline)
    raw.insert(end + 1, child_indent + "}" + newline)
    _, clean = split_lines("".join(raw))
    return end, end + 1, clean


def expand_one_line_object(raw, line: int):
    """Expand a one-line empty object into two lines so children can be added."""
    text = raw[line]
    colon = text.find(":")
    open_brace = text.find("{", colon + 1)
    close_brace = text.rfind("}")
    if colon < 0 or open_brace < 0 or close_brace <= open_brace:
        return None
    if text[open_brace + 1:close_brace].strip():
        return None
    indent = " " * line_indent(text)
    newline = "\r\n" if text.endswith("\r\n") else "\n"
    suffix = text[close_brace:]  # starts with '}'
    raw[line] = text[:open_brace + 1] + newline
    raw.insert(line + 1, indent + "}" + suffix[1:])
    _, clean = split_lines("".join(raw))
    return line, line + 1, clean


def set_path(path: Path, range_start: int, range_end: int, keys: list[str], value) -> None:
    text = read_raw(path)
    raw, clean = split_lines(text)
    if not keys:
        raise TuneError("empty key path")
    start, end = range_start, range_end
    for key in keys[:-1]:
        child = resolve_child(clean, raw, start, end, key)
        if child is None:
            start, end, clean = insert_child_object(raw, clean, start, end, key)
        else:
            start, end = child
        if start == end:
            expanded = expand_one_line_object(raw, start)
            if expanded is None:
                raise TuneError(f"'{key}' is not an object")
            start, end, clean = expanded

    leaf = keys[-1]
    line = find_key_line(clean, start, end, leaf)
    encoded = encoded_value(value)
    if line is not None:
        vstart, vend = value_span(raw[line])
        raw[line] = raw[line][:vstart] + encoded + raw[line][vend:]
    elif start == end:
        # Expand a one-line empty object in place so the new child is inside it.
        line_text = raw[start]
        colon = line_text.find(":")
        open_brace = line_text.find("{", colon + 1)
        close_brace = line_text.rfind("}")
        if colon < 0 or open_brace < 0 or close_brace <= open_brace:
            raise TuneError(f"'{leaf}' parent is not an object")
        parent_indent = line_indent(line_text)
        child_indent = " " * (parent_indent + 2)
        newline = "\r\n" if line_text.endswith("\r\n") else "\n"
        suffix = line_text[close_brace:]  # starts with '}'
        raw[start] = (
            line_text[:open_brace + 1] + newline +
            child_indent + f'"{leaf}": {encoded}' + newline +
            " " * parent_indent + "}" + suffix[1:])
    else:
        # Insert as the last child of the multi-line parent object.
        parent_indent = line_indent(raw[start])
        child_indent = " " * (parent_indent + 2)
        insert_at = end
        last_content = last_content_line(clean, start, end)
        if last_content is not None:
            ensure_trailing_comma(raw, last_content)
        newline = "\r\n" if raw[start].endswith("\r\n") else "\n"
        raw.insert(insert_at, child_indent + f'"{leaf}": {encoded}' + newline)

    patched = "".join(raw)
    try:
        json.loads(strip_comments(patched))
    except json.JSONDecodeError as exc:
        raise TuneError(f"patched file would be invalid: {exc}") from exc
    write_raw(path, patched)


def deep_merge(base: dict, overlay: dict) -> dict:
    result = dict(base)
    for key, value in overlay.items():
        if isinstance(value, dict) and isinstance(result.get(key), dict):
            result[key] = deep_merge(result[key], value)
        else:
            result[key] = value
    return result


def tier_techniques(behavior: dict, name: str | None, seen=None) -> dict:
    if not name:
        return {}
    tiers = behavior.get("skill_tiers", {})
    if name not in tiers:
        return {}
    seen = set() if seen is None else seen
    if name in seen:
        return {}
    seen.add(name)
    item = tiers[name]
    base = tier_techniques(behavior, item.get("inherits"), seen)
    return deep_merge(base, item.get("techniques", {}))


def profile_data(name: str):
    behavior = load_jsonc(BEHAVIOR)
    for item in behavior.get("profiles", []):
        if item.get("id") == name:
            return behavior, item
    raise TuneError(f"profile '{name}' not found")


def tier_data(name: str):
    behavior = load_jsonc(BEHAVIOR)
    tiers = behavior.get("skill_tiers", {})
    if name not in tiers:
        raise TuneError(f"skill tier '{name}' not found")
    return behavior, tiers[name]


def show(name: str) -> None:
    difficulty = load_jsonc(DIFFICULTY)
    global_tech = difficulty.get("techniques", {})
    if name == "global":
        print(json.dumps(global_tech, indent=2, sort_keys=True))
        return
    behavior = load_jsonc(BEHAVIOR)
    profile = None
    for item in behavior.get("profiles", []):
        if item.get("id") == name:
            profile = item
            break
    if profile is None:
        raise TuneError(f"profile '{name}' not found")
    tier_name = profile.get("skill_tier")
    tier_tech = tier_techniques(behavior, tier_name)
    resolved = deep_merge(global_tech, tier_tech)
    resolved = deep_merge(resolved, profile.get("techniques", {}))
    print(json.dumps({
        "profile": name,
        "skill_tier": tier_name,
        "resolved_techniques": resolved,
        "profile_techniques": profile.get("techniques", {})
    }, indent=2, sort_keys=True))


def cmd_set(args) -> None:
    if args.target == "global":
        path = DIFFICULTY
        text = read_raw(path)
        _, clean = split_lines(text)
        start, end = find_root_range(text, clean)
    elif args.target.startswith("tier:"):
        path = BEHAVIOR
        text = read_raw(path)
        _, clean = split_lines(text)
        start, end = find_tier_range(clean, args.target.split(":", 1)[1])
    else:
        path = BEHAVIOR
        text = read_raw(path)
        _, clean = split_lines(text)
        start, end = find_profile_range(clean, args.target)
    set_path(path, start, end, args.path.split("."), json_scalar(args.value))
    print(f"updated {path} [{args.target}] {args.path} = {args.value}")


def cmd_validate(_args) -> None:
    for path in (BEHAVIOR, DIFFICULTY):
        load_jsonc(path)
        print(f"ok {path}")


def self_test() -> int:
    sample = """// keep this header
{
  // tier comment
  "skill_tiers": {
    "ultra_elite": {
      "dash_cooldown_ticks": 3, // inline comment
      "techniques": {
        "bhop": { "start_chance_per_tick": 0.03 }
      }
    }
  },
  "profiles": [
    {
      "id": "tdm_ultra",
      "dash_chance": 0.15,
      // nested comment
      "awareness_radius_m": 50.0
    },
    {
      "id": "tdm_second",
      "dash_chance": 0.25,
      "techniques": {}
    }
  ]
}
"""
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "sample.json"
        path.write_text(sample, encoding="utf-8")
        text = read_raw(path)
        _, clean = split_lines(text)
        start, end = find_profile_range(clean, "tdm_ultra")
        set_path(path, start, end, ["dash_chance"], 0.2)
        updated = read_raw(path)
        if "// keep this header" not in updated or "// nested comment" not in updated:
            print("FAIL: comment removed")
            return 1
        if json.loads(strip_comments(updated))["profiles"][0]["dash_chance"] != 0.2:
            print("FAIL: value not updated")
            return 1
        # Nested path through a missing parent block: insert the parent objects.
        text = read_raw(path)
        _, clean = split_lines(text)
        start, end = find_profile_range(clean, "tdm_ultra")
        set_path(path, start, end, ["techniques", "dash", "optional_chance"], 0.12)
        updated = read_raw(path)
        if json.loads(strip_comments(updated))["profiles"][0]["techniques"]["dash"]["optional_chance"] != 0.12:
            print("FAIL: nested value not inserted")
            return 1
        if "// nested comment" not in updated:
            print("FAIL: nested comment removed")
            return 1
        # One-line empty object expansion in the second profile.
        text = read_raw(path)
        _, clean = split_lines(text)
        start, end = find_profile_range(clean, "tdm_second")
        set_path(path, start, end, ["techniques", "bhop", "start_chance_per_tick"], 0.04)
        updated = read_raw(path)
        if json.loads(strip_comments(updated))["profiles"][1]["techniques"]["bhop"]["start_chance_per_tick"] != 0.04:
            print("FAIL: one-line object child not inserted")
            return 1
        text = read_raw(path)
        _, clean = split_lines(text)
        start, end = find_tier_range(clean, "ultra_elite")
        set_path(path, start, end, ["dash_cooldown_ticks"], 300)
        updated = read_raw(path)
        if json.loads(strip_comments(updated))["skill_tiers"]["ultra_elite"]["dash_cooldown_ticks"] != 300:
            print("FAIL: tier value not updated")
            return 1
        if "// inline comment" not in updated:
            print("FAIL: inline comment removed")
            return 1
    print("PASS")
    return 0


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command")
    show_parser = sub.add_parser("show")
    show_parser.add_argument("profile", nargs="?", default="global")
    set_parser = sub.add_parser("set")
    set_parser.add_argument("target")
    set_parser.add_argument("path")
    set_parser.add_argument("value")
    sub.add_parser("validate")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args(argv)
    try:
        if args.self_test:
            return self_test()
        if args.command == "show":
            show(args.profile)
            return 0
        if args.command == "set":
            cmd_set(args)
            return 0
        if args.command == "validate":
            cmd_validate(args)
            return 0
        parser.print_help()
        return 1
    except TuneError as exc:
        print(f"npc-tune: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
