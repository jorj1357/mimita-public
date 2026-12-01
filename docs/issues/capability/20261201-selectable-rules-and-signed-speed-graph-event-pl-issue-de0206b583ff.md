# issue-de0206b583ff: Selectable rules and signed-speed graph event playback

## Human report (verbatim, immutable)

> can u make it so i can like  checkbox diffrent rules in the gui
> and then  run/pause  has a speed like
> 1.0 = current speed 10.0 = 10x fsaetr 100x = 100x faster
> support all speeds and negative, its just the events ordering so pro bjust do like 10 at once or 100 at once , but i like the speed
> i want it to do 1 a ta time but as fast aspossible and hte limit is like 999999 or huge


## Agent suggestion

### 2026-12-01T02:18:09.305Z — codex-rule-checkbox-speed

Design proposal: each checkbox maps to one immutable catalog card; applying the selection updates the current JSON rule list, with the ordered rule set frozen at run start. Signed rate is a requested event-rate multiplier relative to the current 400 ms cadence (1.0 = current, 0 = pause); positive rates advance and negative rates reverse the visible graph cursor by applying inverse recorded graph deltas. Rewind never removes journal records; returning forward replays cached events through the old tip before generating new ones. Interactive rewrite ceiling is 999,999. High rates process bounded UI chunks while every rewrite remains a separate ordered journal event. User clarified: negative speed means play backward.

## Agent suggestion

### 2026-12-01T02:34:58.291Z — codex-rule-checkbox-speed

Observed on 2026-12-01: the updated Python toy window opened with rule chooser, signed-speed, step, and 1-999999 rewrite controls; opening the chooser displayed individual catalog and custom-rule checkboxes. Python syntax compilation passed. CUA focus changed unexpectedly to another desktop window, so selection application and forward/reverse playback were not interactively verified. Changelog records this proof boundary: docs/changelog/2026-12-01/20261201_022500-rule-selection-signed-playback.md.
