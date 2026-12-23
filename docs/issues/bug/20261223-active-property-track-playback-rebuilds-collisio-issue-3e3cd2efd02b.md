# issue-3e3cd2efd02b: Active property track playback rebuilds collision and floods static-union logs every tick

## Human report (verbatim, immutable)

> Observed in gen1521 run 20261223_021714: after authoring a rotation PropertyTrack on col_block and entering playtest, client journal rotated twice (events-0001/0002, ~100MB each) within about one minute; 4,639 map.collision.static-solid-union and static-face-removal rows appeared in 11.5s, with map-editor.property.collision.synced synchronous=true every tick (e.g. rotation value 8.1067 at t930.1 while interpolating).

