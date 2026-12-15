// The juggler: a GtkGLArea that drives the jmlib engine, one frame per frame-clock tick.
#pragma once

#include <gtkmm/glarea.h>

class Model;

class JugglerView : public Gtk::GLArea {
public:
  // Dragging turns the camera (with Shift or the right or middle button, pans), scrolling zooms
  explicit JugglerView(Model& model);
  ~JugglerView() override;

  // Emitted after each frame the engine drew, with the number of frames drawn so far
  sigc::signal<void(int)>& signal_frame_drawn() { return frame_drawn_; }
  // Emitted when realizing gives no GL context or the engine does not start; nothing is drawn after it
  sigc::signal<void()>& signal_failed() { return failed_; }

protected:
  void on_realize() override;
  void on_unrealize() override;
  void on_resize(int width, int height) override;
  bool on_render(const Glib::RefPtr<Gdk::GLContext>& context) override;

private:
  bool on_tick(const Glib::RefPtr<Gdk::FrameClock>& clock);
  void add_pointer_controllers();

  Model& model_;
  double drag_x_ = 0;
  double drag_y_ = 0;
  bool panning_ = false;

  guint tick_id_ = 0;
  unsigned int vao_ = 0;
  bool engine_ready_ = false;
  int frames_drawn_ = 0;
  sigc::signal<void(int)> frame_drawn_;
  sigc::signal<void()> failed_;
};
