// Single translation unit for the miniaudio implementation.
//
// Why this file exists
// --------------------
// miniaudio.h is a 4.2 MB single-header library. Compiling its implementation
// cost ~35-39 s inside audio.cpp, so every edit to audio behaviour (or to any
// file that pulled the implementation in) paid that cost. The implementation
// changes far less often than the game audio code, so it lives here alone:
//
//   * editing audio.cpp / music-manager.cpp no longer recompiles miniaudio;
//   * this file recompiles only when the header itself changes.
//
// Invariant: exactly ONE translation unit in the program may define
// MINIAUDIO_IMPLEMENTATION. That is this file. Do not add the define anywhere
// else, and do not include this file from a header.

#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
