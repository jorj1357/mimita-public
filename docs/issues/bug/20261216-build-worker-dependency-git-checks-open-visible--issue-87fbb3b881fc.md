# issue-87fbb3b881fc: Build worker dependency git checks open visible Windows Terminal windows

## Human report (verbatim, immutable)

> what in the normal workflow makes the git window open like when agnets do that  it opesn a temrinal and it takes over the screen how do we stop that  like ti just happens wiht opencode ... its still doing it ... yes it jsut happened again


## Agent suggestion

### 2026-12-16T05:28:40.749Z — opencode-git-window-fix

Fixed in devscripts/rocketsim_dependency.py and devscripts/rocketgpu_dependency.py: _source_identity now passes CREATE_NO_WINDOW + hidden STARTUPINFO to both git subprocess calls. Verified 2/2 git calls hidden per module via mocked subprocess.run; real pythonw invocation of both _source_identity functions under 20-second visible-window watcher produced zero new visible windows. Changelog docs/changelog/2026-12-16/20261216_052624-hide-build-worker-dependency-git-console-windows.md validated; no game build required.
