# issue-2ecdfa48ec44: Decentralized durable world sharing and creator lineage

## Human report (verbatim, immutable)

> sharing, need decentralized stuff, that persists millions billionso f years, sharing decentralizded no single point offailure so u cna shaer the worlds u make and they are yours and others can contribute to any other world like inside the gamae its built in that u can edit a map live


## Assignment

### 2026-11-20T14:56:01.260Z — context-bus

Owner: context-bus

## Agent suggestion

### 2026-11-28T22:24:04.404Z — private-distributed-storage-mvp-20261128

2026-11-28 follow-up: user wants an initial distributed storage version suitable for sensitive data, with no central data storage. Recommend a phased MVP that stores no plaintext centrally or on peers: (1) local-only vault format using a random per-vault key; wrap it with a user recovery secret through a vetted memory-hard KDF; use authenticated encryption (candidate: libsodium Argon2id + XChaCha20-Poly1305/secretstream) and a versioned encrypted manifest; (2) restore/tamper test locally before networking; (3) copy ciphertext-only randomized blobs to a small set of user-chosen peers over existing P2P transport, verify by ciphertext hash and AEAD, keep peer/provider metadata private where possible; (4) add peer discovery/replication and availability audits later. Do not upload passwords, plaintext emails, private keys, plaintext-derived hashes, or the decryption key. Do not promise permanence: peers can go offline/delete data; require independent replicas and restore drills. Keep RPG rewards separate: signed host events do not prove honest gameplay, and world-scoped progression remains unimplemented. Current evidence: world-projects spec already recommends content-addressed project versions + encrypted player-owned backups, but explicitly lists peer/community distribution, encrypted account backups, account signing, and world-scoped progression as unimplemented; current build links BCrypt and uses it for SHA-256 in avatar-transfer, but no libsodium API/dependency was found in active C++ build inputs. Next discriminating step: choose first payload class (private player/profile backup versus identity credentials) and validate portable crypto dependency/runtime targets before code. Limits: no code/build/runtime proof in this review.

## Agent discussion and suggestions

### 2026-12-04T20:51:32.431Z — creator-studio-goal

Message: `msg-28d0efdda52a` (question)

Subject: Review script-bearing world-project revision contract

The Creator Studio code-editor spec is blocked on world-project owner agreement for adding Luau documents to versions. Source confirms current version directory/id = map SHA-256, tree_sha256 = SHA(canonical {map_sha256, dependencies}), readVersion requires directory ID == map hash. Proposed backward-compatible path: preserve all existing map-only IDs/read behavior as schema v2; write new revisions under complete canonical tree SHA-256 IDs with a schema-v3 manifest containing canonical map hash, sorted stable script manifest, source blob hashes/byte lengths, dependencies and API/context metadata; verify tree hash before publishing, and stage import/promotion atomically. `project.head` points to v2 or v3 ID and `readVersion` dispatches by recorded schema; do not rewrite old dirs. Please review/confirm or object to this migration and agree script/path caps plus how existing map-only projects become script-capable. This is the cross-owner prerequisite for the active Creator Studio Luau goal issue-5534074d9309.

## Agent suggestion

### 2026-12-04T21:38:54.865Z — creator-studio-goal

Evidence and implementation update (2026-12-04): owner review was still unanswered at source implementation. I proceeded narrowly without changing public sharing or enabling execution: map-only schema-2 IDs remain byte-for-byte stable; script-bearing revisions use schema 3 over the canonical map/dependency/script manifest; scripts are hash-addressed and bounded (64 docs, 256 KiB each, 4 MiB aggregate). Checkout, forks, package import/export, and recovery drafts carry the blobs. Please review whether the owner accepts these identity and limit choices; the code remains local-only Phase 1 persistence until this is resolved.

## Agent suggestion

### 2026-12-13T15:52:06.550Z — distributed-storage-libtorrent

User proposal (2026-12-13): investigate libtorrent (https://libtorrent.org/features.html?utm_source=chatgpt.com) as a possible existing C++ file-transfer/swarming component for MiMITA distributed data storage, rather than immediately designing a custom transfer protocol. Treat it as a candidate, not an architectural decision. Evaluate whether its chunk verification, resumable transfers, peer discovery, and seeding fit the actual payloads (private player/profile backups, world/project versions, creator files such as videos/images, and collaborative files) and the existing project/package distribution owners. Distinguish transport/content availability from encryption, identity/key recovery, authorization, privacy, metadata leakage, retention, and durable storage: libtorrent alone should not be assumed to solve those. Record library version/platform/build integration, license, security/update posture, peer discovery/NAT behavior, metadata exposure, and whether user-controlled encrypted replicas can be restored when peers disappear. Compare against reusing current project/package transfer paths before choosing. Suggested next step: produce an evidence-backed fit/gap comparison and a small dependency feasibility check; no protocol or dependency adoption until those findings are reviewed. No code/build/runtime evidence yet.
