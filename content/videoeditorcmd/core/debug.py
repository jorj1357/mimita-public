from __future__ import annotations


def debug(message: str, category: str = "info") -> None:
    print(f"[ClipForge][{category.upper()}] {message}")


def warn(message: str) -> None:
    debug(message, "warn")


def error(message: str) -> None:
    debug(message, "error")
