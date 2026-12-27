# VPS storage and relay logging

Coturn remains available for multiplayer relay. Its routine session and peer
logs should be disabled. Service manager startup and failure messages may remain.
Apply configuration through the guarded storage helper, preserving a root-only
rollback copy. Restart only after checking for active relay sockets.

## Evidence

Verify the service and listener after restart. Verify new peer/session messages
stop reaching syslog and the journal. Preserve unrelated log entries. Existing
mixed active logs rotate normally.

## Decision log

- 2026-12-27, issue `issue-6ed35f7f4d87`. The user requested pausing Coturn
  logging and cleaning its old logs. Send routine output to `/dev/null`, disable
  stdout logging, and preserve the relay service and a configuration rollback.
  Removing Coturn would interrupt connectivity.
