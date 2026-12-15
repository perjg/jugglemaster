#include "signals.h"

#include <string>
#include <utility>

namespace {
void delete_callback(gpointer data, GClosure*) { delete static_cast<Callback*>(data); }
}  // namespace

void on(gpointer instance, const char* signal, Callback callback) {
  g_signal_connect_data(instance, signal,
                        G_CALLBACK(+[](gpointer, gpointer data) { (*static_cast<Callback*>(data))(); }),
                        new Callback(std::move(callback)), delete_callback, G_CONNECT_DEFAULT);
}

void on_notify(gpointer instance, const char* property, Callback callback) {
  const std::string signal = std::string("notify::") + property;
  g_signal_connect_data(instance, signal.c_str(),
                        G_CALLBACK(+[](GObject*, GParamSpec*, gpointer data) { (*static_cast<Callback*>(data))(); }),
                        new Callback(std::move(callback)), delete_callback, G_CONNECT_DEFAULT);
}
