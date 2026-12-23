"""Check the real client and dedicated-server journals from a listen audio run."""

import argparse
import json
from pathlib import Path


def events(directory):
    current = directory / "events.jsonl"
    if not current.is_file():
        raise ValueError(f"Missing journal {current}")
    for path in [*sorted(directory.glob("events-*.jsonl")), current]:
        with path.open(encoding="utf-8") as stream:
            for line in stream:
                yield json.loads(line)


def check(run):
    before = set()
    after = set()
    hosting = False
    for row in events(run / "client-01"):
        event, fields = row.get("event"), row.get("fields") or {}
        if event == "runtime.objects.cleared" and fields.get("reason") == "listen-server-start":
            hosting = True
        if event == "audio.probe_result" and fields.get("started") and not fields.get("rejected"):
            (after if hosting else before).add(fields.get("sound"))
        if hosting and event == "audio.command_rejected" and fields.get("stage") == "audio engine unavailable":
            raise ValueError("Client audio engine became unavailable after hosting")
    if not hosting or not (before & after):
        raise ValueError("Need the same successful audio probe before and after listen startup")

    server_ready = False
    for row in events(run / "server-01"):
        event, fields = row.get("event"), row.get("fields") or {}
        server_ready |= event == "network.server.transport.ready"
        if event == "audio.device_status" and fields.get("ok"):
            raise ValueError("Dedicated server opened an audio device")
    if not server_ready:
        raise ValueError("Missing dedicated server transport readiness evidence")
    return sorted(before & after)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path, help="isolated dev-loop run directory")
    args = parser.parse_args()
    try:
        print("PASS: listen audio preserved; dedicated server silent:", ", ".join(check(args.run)))
    except (ValueError, OSError) as error:
        parser.exit(1, f"FAIL: {error}\n")
