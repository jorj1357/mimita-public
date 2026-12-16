#!/usr/bin/env python3
"""Regression guard for issue-6647edf90f72.

Protocol 56 DuelStatePacket is 2166 packed bytes (2022 before the mode HUD
fields). UdpTransport::poll used a hardcoded 2048-byte receive buffer, so the
client silently lost every packet 55 and never ACKed it. Keep the receive
buffer tied to the shared maximum packet size and verify the mutation is caught.
"""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TRANSPORT = ROOT / "src/network/udp-transport.h"
PACKET_COMMON = ROOT / "src/network/schema/packet-common.h"


def check(transport: str, packet_common: str) -> list[str]:
    issues: list[str] = []
    match = re.search(r"MAX_RECEIVE_PACKET_BYTES\s*=\s*(\d+)", packet_common)
    if not match or int(match.group(1)) < 4096:
        issues.append("MAX_RECEIVE_PACKET_BYTES is missing or too small")
    if not re.search(r"char\s+buffer\s*\[\s*MAX_RECEIVE_PACKET_BYTES\s*\]", transport):
        issues.append("UdpTransport::poll receive buffer is not MAX_RECEIVE_PACKET_BYTES")
    if re.search(r"char\s+buffer\s*\[\s*\d+\s*\]", transport):
        issues.append("UdpTransport::poll has a hardcoded receive buffer size")
    if "recvFromSocket(mSock, buffer, sizeof(buffer)" not in transport:
        issues.append("UdpTransport::poll no longer passes sizeof(buffer) to recvFromSocket")
    return issues


def main() -> int:
    transport = TRANSPORT.read_text(encoding="utf-8")
    packet_common = PACKET_COMMON.read_text(encoding="utf-8")
    issues = check(transport, packet_common)
    if issues:
        for issue in issues:
            print("FAIL:", issue)
        return 1
    mutated = transport.replace("char buffer[MAX_RECEIVE_PACKET_BYTES];",
                                "char buffer[2048];", 1)
    if mutated == transport or not check(mutated, packet_common):
        print("FAIL: 2048-byte receive buffer mutation was not detected")
        return 1
    print("PASS: UdpTransport receive buffer covers MAX_RECEIVE_PACKET_BYTES "
          "(2048-byte mutation detected)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
