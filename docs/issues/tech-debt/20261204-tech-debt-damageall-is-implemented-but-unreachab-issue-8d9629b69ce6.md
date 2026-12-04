# issue-8d9629b69ce6: Tech debt: damageall is implemented but unreachable from the client terminal path

## Human report (verbatim, immutable)

> The server damageall handler exists, but the client terminal does not register it; zero-actor proof used npc_void + explode instead.

