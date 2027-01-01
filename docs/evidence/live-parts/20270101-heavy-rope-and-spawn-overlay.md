# Heavy rope and spawn overlay proof

## Heavy rope

User report: “i cant putu a part and rope it to a anchored part and see it hanging and bouncing”.

The live rpg2012 journal showed a dynamic sphere on a 20 m rope exceeding
43.34 m. Its authored diameter was 9.559 m and its density 1000 kg/m³.
The saved project was left untouched. A clone reproduced the failure on
generation 1794. The constraint solver rejected a positive inverse effective
mass below its geometric epsilon. The generation 1795 fix accepts finite
positive inverse effective mass.

Run `20270101_145240` on generation 1795 reopened the clone and entered
Play Test. 75 unpaused active samples of `rope1` reached a maximum of
20.2188625 m, then settled near 20.014 m. The dynamic body mass was
3,658,651.75 kg and its position and velocity changed. The tolerance is
20.25 m. Raw events are under
`logs/2027-01-01/20270101_145240/client-01/events.jsonl` and its rotated segments.
Build request `build-request-77f27c9c5434`, attempt
`game-dll-20270101T145155457556Z-3cf0a3`.

## Spawn overlay

Run `20270101_144535` on generation 1794 deleted inherited spawn entries in
an isolated project, saved and reopened it. Play Test selected the remaining
authored player spawn with inherited count zero. The debug overlay now reads
the complete manifest rather than raw GLB spawn points. The screenshot
`logs/2027-01-01/20270101_144535/client-01/screenshots/spawn-marker-after.png`
shows the Explorer state. The camera did not face the deleted marker, so
direct visual confirmation of the overlay remains open. Build request
`build-request-e8a87f0286af`.

## Live playground

The isolated `rope_playground_live_1795` project contains a support, a rope
and bob, a heavy cube and a light ball. Run `20270101_145240` was left open
in editor simulation for viewing. The working project is separate from the
user's project. `rope-wide.png` and `rope-editor-live.png` are editor
screenshots under the run's client-01/screenshots directory.

The editor exposes density and the measured masses were 12,500 kg and
26.808 kg. A controlled player-hit or heavy-versus-light collision outcome
was not proven. The Play Test camera did not provide a usable view in the
attempted gameplay capture. Human visual acceptance remains open.
