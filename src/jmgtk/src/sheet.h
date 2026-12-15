// The share sheet: the pattern's start, throws, passing names and causal diagram, with its link, a QR code of the
// link, Copy link and Print (Apple: PatternSheetView.swift, web: PatternSheet.tsx and ShareSheet.tsx).
#pragma once

#include <gtk/gtk.h>

class Model;

// Shows the sheet of the pattern being juggled; false, showing nothing, when the engine has none
bool show_pattern_sheet(GtkWidget* parent, const Model& model);
