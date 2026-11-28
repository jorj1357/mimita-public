# issue-2ecdfa48ec44: Decentralized durable world sharing and creator lineage

## Human report (verbatim, immutable)

> sharing, need decentralized stuff, that persists millions billionso f years, sharing decentralizded no single point offailure so u cna shaer the worlds u make and they are yours and others can contribute to any other world like inside the gamae its built in that u can edit a map live


## Assignment

### 2026-11-20T14:56:01.260Z — context-bus

Owner: context-bus

## Agent suggestion

### 2026-11-28T22:24:04.404Z — private-distributed-storage-mvp-20261128

2026-11-28 follow-up: user wants an initial distributed storage version suitable for sensitive data, with no central data storage. Recommend a phased MVP that stores no plaintext centrally or on peers: (1) local-only vault format using a random per-vault key; wrap it with a user recovery secret through a vetted memory-hard KDF; use authenticated encryption (candidate: libsodium Argon2id + XChaCha20-Poly1305/secretstream) and a versioned encrypted manifest; (2) restore/tamper test locally before networking; (3) copy ciphertext-only randomized blobs to a small set of user-chosen peers over existing P2P transport, verify by ciphertext hash and AEAD, keep peer/provider metadata private where possible; (4) add peer discovery/replication and availability audits later. Do not upload passwords, plaintext emails, private keys, plaintext-derived hashes, or the decryption key. Do not promise permanence: peers can go offline/delete data; require independent replicas and restore drills. Keep RPG rewards separate: signed host events do not prove honest gameplay, and world-scoped progression remains unimplemented. Current evidence: world-projects spec already recommends content-addressed project versions + encrypted player-owned backups, but explicitly lists peer/community distribution, encrypted account backups, account signing, and world-scoped progression as unimplemented; current build links BCrypt and uses it for SHA-256 in avatar-transfer, but no libsodium API/dependency was found in active C++ build inputs. Next discriminating step: choose first payload class (private player/profile backup versus identity credentials) and validate portable crypto dependency/runtime targets before code. Limits: no code/build/runtime proof in this review.
