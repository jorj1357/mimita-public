#!/usr/bin/env python3
"""Securely stage the approved MiMITA crash webhook on the VPS."""
import getpass
import re
import subprocess
import sys

WEBHOOK = re.compile(r"https://discord(?:app)?\.com/api/webhooks/[0-9]+/[A-Za-z0-9_-]+")
REMOTE = r'''
import os, re, stat, sys
url = sys.stdin.read(2048).strip()
if os.geteuid() != 0 or not re.fullmatch(r"https://discord(?:app)?\.com/api/webhooks/[0-9]+/[A-Za-z0-9_-]+", url):
    raise SystemExit(1)
path = "/root/mimita-crash-discord.env"
data = ("MIMITA_CRASH_DISCORD_WEBHOOK_URL=" + url + "\n").encode()
try:
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600)
except FileExistsError:
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW)
    with os.fdopen(fd, "rb") as f:
        info = os.fstat(f.fileno())
        if not stat.S_ISREG(info.st_mode) or info.st_uid != 0 or stat.S_IMODE(info.st_mode) != 0o600 or f.read(2048) != data:
            raise SystemExit(1)
else:
    with os.fdopen(fd, "wb") as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
'''


def main():
    if not sys.stdin.isatty():
        print("Run from an interactive terminal.", file=sys.stderr)
        return 1
    url = getpass.getpass("Discord crash webhook URL (hidden): ").strip()
    if not WEBHOOK.fullmatch(url):
        print("Invalid Discord webhook URL.", file=sys.stderr)
        return 1
    # Encode the public helper only. The secret travels over SSH stdin.
    import base64
    encoded = base64.b64encode(REMOTE.encode()).decode()
    command = f"python3 -c 'import base64;exec(base64.b64decode(\"{encoded}\"))'"
    result = subprocess.run(["ssh", "-T", "-o", "BatchMode=yes", "mimita-vps", command],
                            input=url, text=True, capture_output=True, timeout=60)
    if result.returncode:
        print("Staging failed. Existing credentials were left unchanged.", file=sys.stderr)
        return 1
    print("Webhook staged in /root/mimita-crash-discord.env. Activation requires the website release.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
