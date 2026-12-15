#pragma once

#include <gtkmm/widget.h>

#include <string>

// Renders a widget as it is on screen, at the display's scale, and saves it as a PNG
bool save_widget_png(Gtk::Widget& widget, const std::string& path, std::string& error);
