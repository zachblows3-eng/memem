#pragma once
#include <windows.h>

namespace ui {
    bool create(HINSTANCE hi);
    void toggle_visible();
    bool pump();   // false if user asked to quit
}
