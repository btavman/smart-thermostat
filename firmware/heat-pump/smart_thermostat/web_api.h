// web_api.h — the rules for what the phone page may read and change.
// Plain C++ with no Arduino calls, so the same file can be tested on a PC.
#pragma once
#include <stddef.h>
#include "ui.h"

// Applies "key=value&key=value". All or nothing: one bad part returns false and changes nothing.
bool applyForm(Settings &s, const char *form);

// Copies one decoded form value into out. False if it is missing or does not fit.
bool formValue(const char *form, const char *key, char *out, size_t n);

// Everything the page shows, as JSON. Returns the length, or 0 if it did not fit.
size_t stateJson(const Settings &s, const Live &l, char *out, size_t n);

// Writes text as a quoted JSON string. Returns false if it did not fit.
bool jsonString(const char *text, char *out, size_t n);
