# issue-baec8078b934: Game-generation hot swap leaves the server with no authored vehicles

## Human report (verbatim, immutable)

> Run 20261130_060048: the server logged game.generation.swap_begin -> old_shutdown -> new_init -> activated in the first second, then arena.config.loaded and gamemode.match.configured vehicle_freeplay with 2 authored spawns, but zero vehicle.server.spawned, zero vehicle.state and zero arena.ball.state across 2105 events; the client connected and reported va_wall_drive success with no seated vehicle.

