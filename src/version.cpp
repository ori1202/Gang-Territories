// F11 shows which Gang Territories build is loaded.
#include "common.hpp"

#include <cstdio>

void tickVersionKey() {
    static bool down = false;
    bool now = (GetAsyncKeyState(VK_F11) & 0x8000) != 0;
    if (now && !down) {
        char line[160];
        std::snprintf(line, sizeof(line), "Gang Territories %s", modVersion());
        showNotification(line);
        logf("version: %s", modVersion());
    }
    down = now;
}
