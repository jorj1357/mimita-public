# VPS swap and database review

- Session ID: session-107b36c3f2b0
- Owner: codex-vps-storage-review
- Status: completed read-only investigation
- User context: ctx-22bfbb230299

# Findings

The live VPS has approximately 952 MiB RAM and 4 GiB swap. At 15:31 UTC,
347549696 bytes of RAM were available and 1294995456 bytes of swap were used.
A two-second interval sample showed no active swap I/O. This does not establish
peak memory requirements. Removing swap now could exhaust memory.

PostgreSQL reports /var/lib/postgresql/14/main as its data directory. The
website connection selects mimita_db, which occupied 249785691 bytes.
The public.users table occupied 229376 bytes including indexes. The
analytics_events table occupied 221184000 bytes. Only table names and sizes
were queried through the website connection.

The root filesystem had 2828193792 bytes available at 15:31 UTC. Logs remain
the largest identified cleanup opportunity. Other candidates for review include
managed APT indexes and disabled Snap revisions. The active swap file, database,
and backups require preservation.

# Decision record

The user asked whether storage can be reclaimed and where website accounts
live. Read-only inspection established the active swap usage and exact database
location. No cleanup was performed. Review specific retention and package
ownership before authorizing removal. The existing deployment issue
issue-260667351e04 contains the resource evidence.

# Verification

Live SSH checks used /proc/swaps, free, vmstat, PostgreSQL metadata queries,
directory sizes, and journal usage. The website database connection was used
for metadata only. No service was restarted.
