"""Install the pinned official Discord SDK runtime from a locally downloaded ZIP."""
import argparse
import hashlib
from pathlib import Path
import zipfile

ROOT = Path(__file__).resolve().parent.parent
SHA256 = "88f2ff9761f6534cfd2ed197c569d568331398386b0658220dde6e35364804c6"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    args = parser.parse_args()
    digest = hashlib.sha256()
    with args.archive.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    if digest.hexdigest() != SHA256:
        parser.error("archive does not match the pinned Discord SDK 1.11.25943 SHA-256")
    with zipfile.ZipFile(args.archive) as archive:
        payload = archive.read("discord_social_sdk/bin/release/discord_partner_sdk.dll")
        header = archive.read("discord_social_sdk/include/cdiscord.h")
    if header != (ROOT / "src/social/discord-sdk-c.h").read_bytes():
        parser.error("SDK header differs from the checked-in ABI")
    (ROOT / "discord_partner_sdk.dll").write_bytes(payload)
    print("Installed discord_partner_sdk.dll beside mimita.exe")


if __name__ == "__main__":
    main()
