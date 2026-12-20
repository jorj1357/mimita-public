# Runtime smoothness evidence review

## Result

Reviewed existing journals and timing diagnostics. Appended findings and a corrected count to [issue-1c71e7c4bbfa](../../issues/bug/20261219-projectile-variants-show-no-shots-or-damage-and--issue-1c71e7c4bbfa.md). No gameplay or configuration changes.

## Decision record

The reported 60 Hz rate cannot establish smoothness. The recorded sample has timing overruns and lacks a verified matching user session. Considered attributing the symptom to NPC work, but rejected that conclusion because the server and client identities do not establish a matched run. Chose to report bounded measurements and request matched stage evidence in the existing issue. A pinned capture can falsify the suspected timing relationship by showing stable motion despite overruns or jitter without overruns.

## Evidence

In run 20261219_150122, five recorded server windows contained 15/300 ticks over 16.667 ms. The worst recorded tick was 29.748 ms with 28.054 ms in NPC work. The server records were in the client-01 journal and identify a server process. The client-02 journal had 388 frame windows with maximum 70.660 ms, all focused=0. The manifest reports build identity mismatches for reused instances. These observations cannot establish the cause of the user's session.

## Review and limits

Read the server tick budget and actor motion diagnostics specifications. The documented actor.motion.window event was absent from source/config literal searches and from the sampled journals. Existing pose and frame events provide partial evidence. No build or new runtime test was performed.

## Changed paths

The existing issue file gained investigation notes through issue suggest. Its original report remains preserved. This changelog is new.
