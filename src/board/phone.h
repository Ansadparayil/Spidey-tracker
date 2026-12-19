// Wi-Fi, the phone page and the weather. All of it runs in its own task on the
// chip's other core, so a slow network never makes the picture stutter.
#pragma once
#include "../app/app.h"

void phoneBegin(const Settings& settings);
// Call every frame: hands the app the latest weather and phone details, and passes
// settings both ways. Returns true if a setting was changed from the phone.
bool phoneSync(App& app);
