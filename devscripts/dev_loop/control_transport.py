"""Newline-framed JSON for the local dev-loop control socket."""
from __future__ import annotations

import json

MAX_CONTROL_MESSAGE_BYTES = 16 * 1024 * 1024


def receive_control_message(connection, metrics=None):
    """Read one complete message, including when TCP splits the response."""
    data = bytearray()
    while True:
        chunk = connection.recv(65536)
        if metrics is not None:
            metrics["response_bytes"] = metrics.get("response_bytes", 0) + len(chunk)
        if not chunk:
            raise ValueError("control connection closed before the message terminator")
        newline = chunk.find(b"\n")
        data.extend(chunk if newline < 0 else chunk[:newline])
        if len(data) > MAX_CONTROL_MESSAGE_BYTES:
            raise ValueError("control message exceeds the size limit")
        if newline >= 0:
            message = json.loads(data.decode("utf-8"))
            if not isinstance(message, dict):
                raise ValueError("control message must be a JSON object")
            return message
