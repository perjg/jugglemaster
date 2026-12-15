// Connecting std::function callbacks to GObject signals of the C API (libadwaita has no C++ bindings)
#pragma once

#include <glib-object.h>

#include <functional>

using Callback = std::function<void()>;

// Runs `callback` on a signal that passes nothing but its instance
void on(gpointer instance, const char* signal, Callback callback);
// Runs `callback` when the property changes
void on_notify(gpointer instance, const char* property, Callback callback);
