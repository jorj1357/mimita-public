# issue-0fd0831c05af: Arena ball trail: always-on 10-tick history fading alpha 0.5 to 0

## Human report (verbatim, immutable)

> We should have like a trail too. Like at like the past, I think it should be always on and the past like 10 ticks where the ball position was, it should be like start at alpha 0.5 and then end at alpha 0. So it's 50% opaque to 0% opaque. And every tick show like a trail like linearly, linearly decreasing the transparency of where the ball was so you can see if there's a lot of distance between each like past tick, it's going fast. If there's a little bit of distance, it's going slow.


## Agent suggestion

### 2026-12-09T20:38:06.640Z — payload-cart-contact-probe

Cross-link from payload-cart-contact-probe ctx-e2a98978485b ball audit: in the same pinned rl_arena freeplay run that measures corrections (issue-2ba48bb85d4a suggestion: every soft_correct/resync attributable, no soft_correct >0.25m outside reset per spec 2026-12-06), record which pose source the trail renders (client rendered ball vs authoritative) and whether trail spacing jumps at corrections. That makes the trail itself the correction diagnostic the user asked for: track every server correction and why the ball snaps. Trail spec from report: always on, past 10 ticks, alpha 0.5 newest -> 0 oldest linear.
