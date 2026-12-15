// The current pattern as a ladder or causal diagram (jm_layout_diagram) along the bottom of the juggler or down one
// side, scrolling past a "now" line (Apple: DiagramStrip.swift, web: DiagramStrip.tsx). Clicking a throw pauses
// when it is made; clicking while paused plays on.
#pragma once

#include <gtk/gtk.h>
#include <gtkmm/drawingarea.h>

#include <optional>
#include <string>

#include "core/json.h"

class Model;

class DiagramStrip : public Gtk::DrawingArea {
public:
  explicit DiagramStrip(Model& model);

  // What goes into the juggler's overlay: the strip, at most so long, on its side
  GtkWidget* placed() const { return clamp_; }
  // Shows the model's diagram choices and the pattern's diagram again
  void sync();
  // Where the strip starts and stops: along the bottom, `bottom` above the edge; down a side, `top` below the top
  // edge and `side_bottom` above the bottom one
  void place(int top, int bottom, int side_bottom);

private:
  void draw(const Cairo::RefPtr<Cairo::Context>& cr, int width, int height);
  bool on_tick(const Glib::RefPtr<Gdk::FrameClock>& clock);
  void on_pressed(double x, double y);
  void check_pause();

  Model& model_;
  GtkWidget* clamp_ = nullptr;
  std::string mode_;
  std::string diagram_;
  double period_ = 0;
  int jugglers_ = 1;
  double thickness_ = 0;
  bool vertical_ = false;
  // The throw the animation pauses at, on the diagram's clock
  std::optional<double> pause_target_;
  double last_time_ = 0;
  // The model's pattern_starts the pause target was set in
  int starts_ = 0;
};
