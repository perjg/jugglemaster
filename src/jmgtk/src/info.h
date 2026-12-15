// The pattern info dialog.
#pragma once

#include <gtk/gtk.h>

class Model;

// The pattern being juggled: its name, category, credits, engine, sites and style (Apple: PatternInfoView)
void show_pattern_info(GtkWidget* parent, const Model& model);
