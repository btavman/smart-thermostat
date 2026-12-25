// wifi_link.h — home Wi-Fi, first-time setup from a phone, and the web page.
// The thermostat never waits for any of this: heating and cooling work the same without Wi-Fi.
#pragma once
#include "web_api.h"

namespace wifi_link {
void begin();                                   // connects if a network was saved
void tick(uint32_t now);
void openSetup(uint32_t now);    // pass the loop's `now`
void closeSetup(uint32_t now);
const NetInfo &info();

bool takeForm(char *out, size_t n);             // a change sent by the phone (see applyForm)
void publish(const Settings &s, const Live &l); // call after every control step: this is what the phone sees
}
