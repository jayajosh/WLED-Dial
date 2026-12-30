# Firmware boundaries

The loop owns LVGL, input, `Room` and `Dial`. `Room::next` produces jobs by stable controller ID. `Room::finish` accepts a matching token, keeping pending choices separate from readback. `Dial` handles pacing, coalescing and undo. The WLED adapter uses `wled.cpp` for basic commands, `lighting.cpp` for capability-dependent choices and `library.cpp` for scene translation. Metadata and state documents move to the UI owner after worker completion. No borrowed HTTP buffers cross the queue.

HTTP workers resolve names for reads, reuse confirmed addresses for writes and drop work across Wi-Fi generations. Polls are normally two seconds on screen and six seconds elsewhere. Metadata refresh runs once per minute in individual jobs. The scheduler prioritises edits. HTTP remains the sole transport: eight persistent WebSockets would add socket pressure alongside setup HTTP, and state pushes would still require discovery, catalogue reads and resynchronisation. Revisit with measured latency and memory under load.

The HTTP server serialises scene changes; physical reset runs before server startup. NVS stores a settings blob. LittleFS stores revisioned local copies. Browser imports read WLED directly. Only explicit Apply actions send browser lighting commands. Diagnostics omit hostnames, addresses, Wi-Fi identifiers, credentials, preset names and maintenance codes.
