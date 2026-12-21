# issue-737b46cb593c: Allow watcher restarts while a game is running

## Human report (verbatim, immutable)

> restart gui = restarts the whole dev loop ? how to restart it?  
> and add a option like 
> 
> more > behavior > allow restarting dev loop watcher if game running true/false, set default to true, u can restart it while a process si runnniing
> 
> can u do that and u restart and u do the builds like u u make ti build and do things


## Agent suggestion

### 2026-12-20T16:10:39.622Z — editor-watcher-restart

Implemented default-on Behavior setting, verified watcher restart CLI and managed-client handoff for upgraded daemons. 63 focused tests pass. Live --restart-watcher returned process PID 26776 not found in this session. Legacy daemon lacks handoff support, so source replacement is deferred while its game runs. The prior build request remains queued; no build attempt was observed.
