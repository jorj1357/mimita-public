from __future__ import annotations

import ast
import re
from dataclasses import dataclass
from pathlib import Path
from typing import Any


CONTENT_RESERVE_DIR = Path(r"C:\Users\guita\Videos")
HEARTBEAT_OUTPUT_DIRNAME = "heartbeat"
UPLOADER_STUFF_PATH = Path(r"C:\important\content-scripts-v2\just-upload-something-bro-v1\uploader stuff.txt")
FALLBACKS_PATH = Path(r"C:\important\content-scripts-v2\just-upload-something-bro-v1\fallbacks uploads etc.txt")
# PROJECT_PRIORITY = ("3cage", "mimita", "jorj1357")
PROJECT_PRIORITY = ("mimita", "jorj1357")
PROJECT_ALIASES = {"jorj": "jorj1357"}


@dataclass(frozen=True, slots=True)
class ProjectConfig:
    id: int
    key: str
    name: str
    chrome_profile: str
    identity_lines: tuple[str, ...]
    upload_urls: dict[str, str]


def load_projects(path: Path = UPLOADER_STUFF_PATH) -> tuple[ProjectConfig, ...]:
    raw_channels = _load_assignment(path, "CHANNELS")
    if not isinstance(raw_channels, dict):
        raise ValueError(f"CHANNELS must be a dictionary in {path}")

    projects: list[ProjectConfig] = []
    for raw_key, values in raw_channels.items():
        if not isinstance(values, dict):
            continue
        key = PROJECT_ALIASES.get(str(raw_key), str(raw_key))
        uploads = values.get("uploads", {})
        if not isinstance(uploads, dict):
            uploads = {}
        projects.append(
            ProjectConfig(
                id=_project_id(key, len(projects) + 1),
                key=key,
                name=key,
                chrome_profile=str(values.get("profile", "Default")),
                identity_lines=_split_identity(str(values.get("feeling", ""))),
                upload_urls={str(name): str(url) for name, url in uploads.items()},
            )
        )
    return tuple(sorted(projects, key=lambda project: _priority_index(project.key)))


def load_fallback_messages(path: Path = FALLBACKS_PATH) -> list[dict[str, str]]:
    raw_messages = _load_assignment(path, "RANDOM_FALLBACK_MESSAGES")
    if not isinstance(raw_messages, list):
        raise ValueError(f"RANDOM_FALLBACK_MESSAGES must be a list in {path}")
    messages: list[dict[str, str]] = []
    for item in raw_messages:
        if isinstance(item, dict):
            messages.append({"level": str(item.get("level", "OK")), "text": str(item.get("text", "")).strip()})
    return messages


def _load_assignment(path: Path, assignment_name: str) -> Any:
    if not path.exists():
        raise FileNotFoundError(f"Required heartbeat config missing: {path}")
    source = _strip_markdown_fence(path.read_text(encoding="utf-8"))
    module = ast.parse(source, filename=str(path))
    for node in module.body:
        if isinstance(node, ast.Assign):
            for target in node.targets:
                if isinstance(target, ast.Name) and target.id == assignment_name:
                    return ast.literal_eval(node.value)
    raise ValueError(f"{assignment_name} was not found in {path}")


def _strip_markdown_fence(text: str) -> str:
    stripped = text.strip()
    match = re.match(r"^```(?:python)?(?:\s+id=\"[^\"]+\")?\s*(.*?)\s*```$", stripped, re.DOTALL)
    return match.group(1) if match else stripped


def _split_identity(value: str) -> tuple[str, ...]:
    return tuple(line.strip() for line in value.splitlines() if line.strip())


def _priority_index(key: str) -> tuple[int, str]:
    try:
        return PROJECT_PRIORITY.index(key), key
    except ValueError:
        return len(PROJECT_PRIORITY), key


def _project_id(key: str, fallback: int) -> int:
    try:
        return PROJECT_PRIORITY.index(key) + 1
    except ValueError:
        return fallback
