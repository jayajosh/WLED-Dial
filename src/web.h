#pragma once

namespace web {
void begin();
bool hotspot(bool forced = false);
const char *hotspotName();
bool passwordRequired();
void stopHotspot();
bool inSetup();
const char *maintenanceCode();
void service(bool synced);
}
