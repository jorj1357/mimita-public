# RPG local profile restart proof and sync status

Date: 2026-11-29
Issue: `issue-29115dfd03db`

## Change and evidence

Completed runtime proof of editable local RPG profile persistence across a full game process restart. An isolated `MIMITA_WORLD_PROJECTS` root prevented changes to the pre-existing user profile. Pinned EXE build ID `2026-11-29T19:17:11.153767Z:927ff3f426316d4bf805fa98fc3732b97f90cb1647df5e1378b3c46668b19a81` and game DLL generation 896 were used for both runs.

Run `20261129_200149` applied and saved gold 24,680, XP 1,357, playtime 987,654 ticks, 3 wooden swords and 7 health potions. The client journal records `rpg.profile.save.complete` success at revision 5. After stopping that process, fresh run `20261129_200436` initially inspected revision 0, loaded the same profile (`rpg.profile.load.complete`, success/applied, revision 5), and inspected the exact same balances and two item types. The on-disk JSON confirms both item quantities.

- Save journal: `logs/2026-11-29/20261129_200149/client-01/events.jsonl`
- Reload journal: `logs/2026-11-29/20261129_200436/client-01/events.jsonl`
- Isolated profile: `.dev/tmp/rpg-profile-persistence-proof-20261129/atdm/profiles/player26576.json`
- Both test runs used TDM launch mode 41, map `atdm`, profile `tdm-validation`, generation 896.
- The reload run was stopped through the dev-loop after collecting evidence. No other run was stopped.

The coordinator recorded integration evidence `evidence-94a2324ffb9f` against the load-complete event. This proves local save/restart/load only. It does not prove same-server replication or 100-player capacity.

## Same-server sync status

Reviewed `docs/specs/data-saving/rpg-world-profile-sync.md`, networking event contract, packet types, and reliable gameplay event queue. The spec requires one logical complete profile revision snapshot; position remains in the existing authoritative transform stream. `PACKET_PROFILE` and `ProfilePacket` remain unused legacy declarations. The existing per-player reliable gameplay event queue is a candidate delivery owner; no profile-specific send/receive/apply path exists. `MAX_PLAYERS` remains 32. This session made no network code changes and ran no build.

Next work: trace the packet registration/dispatch and snapshot application owners, implement profile revision snapshots through the existing reliable event owner, then secure the build request and exercise two-client and capacity scenarios. The 100-client target remains unproven.
