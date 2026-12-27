#!/usr/bin/env python3
"""Provision the MiMITA encrypted Drive remote from secrets on stdin."""
# Owner rule R-MIMITA-DB-BACKUP-01

import configparser
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import sys
import tempfile
import urllib.request


def run(command, data=None):
    result = subprocess.run(command, input=data, capture_output=True, text=True,
                            timeout=60, check=False)
    if result.returncode:
        raise RuntimeError("command_failed")
    return result.stdout


def verify_drive():
    run(["rclone", "about", "gdrive:", "--json"])
    config = json.loads(run(["rclone", "config", "dump"]))
    token = json.loads(config["gdrive"]["token"])["access_token"]
    request = urllib.request.Request(
        "https://www.googleapis.com/drive/v3/about?fields=user(emailAddress)",
        headers={"Authorization": "Bearer " + token})
    with urllib.request.urlopen(request, timeout=15) as response:
        identity = json.load(response).get("user", {}).get("emailAddress", "")
    if identity.lower() != "contact@ravgrowth.com":
        raise RuntimeError("drive_identity_mismatch")


def provision(keys):
    if os.geteuid() != 0:
        raise RuntimeError("root_required")
    if set(keys) != {"password", "salt"} or any(
        not isinstance(value, str) or not re.fullmatch(r"[A-Za-z0-9_-]{40,64}", value)
        for value in keys.values()
    ):
        raise RuntimeError("invalid_keys")
    config_path = Path(run(["rclone", "config", "file"]).splitlines()[-1])
    info = config_path.lstat()
    if (not config_path.is_absolute() or not stat.S_ISREG(info.st_mode)
            or info.st_uid != 0 or stat.S_IMODE(info.st_mode) != 0o600):
        raise RuntimeError("unsafe_config_permissions")
    verify_drive()
    # Token refresh may update the file, so inspect it after verification.
    info = config_path.lstat()
    if (not stat.S_ISREG(info.st_mode) or info.st_uid != 0
            or stat.S_IMODE(info.st_mode) != 0o600):
        raise RuntimeError("unsafe_config_permissions")
    original = config_path.read_bytes()
    parser = configparser.ConfigParser(interpolation=None)
    parser.read_string(original.decode("utf-8"))
    if "gdrive" not in parser or "gdrive-crypt" in parser:
        raise RuntimeError("remote_missing_or_already_present")
    obscured = {name: run(["rclone", "obscure", "-"], value + "\n").strip()
                for name, value in keys.items()}
    if any(not re.fullmatch(r"[A-Za-z0-9_-]+", value) for value in obscured.values()):
        raise RuntimeError("obscure_failed")
    addition = ("\n[gdrive-crypt]\ntype = crypt\nremote = gdrive:mimita-encrypted-backups\n"
                "filename_encryption = standard\ndirectory_name_encryption = true\n"
                f"password = {obscured['password']}\npassword2 = {obscured['salt']}\n")
    fd, temporary = tempfile.mkstemp(prefix=".mimita-rclone-", dir=config_path.parent)
    try:
        with os.fdopen(fd, "wb") as stream:
            stream.write(original + addition.encode("utf-8"))
            stream.flush()
            os.fsync(stream.fileno())
        os.chmod(temporary, 0o600)
        current = config_path.lstat()
        if (current.st_dev, current.st_ino, current.st_mtime_ns, current.st_size) != (
                info.st_dev, info.st_ino, info.st_mtime_ns, info.st_size):
            raise RuntimeError("config_changed")
        os.replace(temporary, config_path)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)


if __name__ == "__main__":
    try:
        provision(json.load(sys.stdin))
        print("encrypted_remote_configured")
    except Exception as error:
        print("backup_configuration_failed", type(error).__name__, file=sys.stderr)
        sys.exit(1)
