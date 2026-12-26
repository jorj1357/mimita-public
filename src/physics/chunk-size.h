#pragma once

// Shared world chunk extent owned by physics/config.h. Kept separate so
// world.h can carry its CHUNK_SIZE default without including all physics
// tuning globals into every World consumer.
inline float CHUNK_SIZE = 3.0f;
