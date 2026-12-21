// 2026-12-20
// R-EDITOR-AGENT-03: while Play Test runs, unanchored authored blocks are
// represented by authoritative dynamic PhysicalEntity bodies. The editor view
// keeps their authored static preview; Play Test geometry skips the static
// copy so it cannot collide with or ghost the dynamic owner.
#pragma once

namespace MimitaEditor {

inline bool& authoredPhysicsPreviewActive()
{
    static bool active = false;
    return active;
}

// R-MAP-EDITOR-SIM-01: authoritative simulation pause gate. While true the
// shared physical entity/constraint fixed step is skipped; transport, editor,
// chat, file transfer and saving keep running.
inline bool& simulationPausedFlag()
{
    static bool paused = false;
    return paused;
}

inline bool simulationPaused()
{
    return simulationPausedFlag();
}

inline void setSimulationPaused(bool paused)
{
    simulationPausedFlag() = paused;
}

} // namespace MimitaEditor
