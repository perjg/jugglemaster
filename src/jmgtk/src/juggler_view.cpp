#include "juggler_view.h"

#include <epoxy/gl.h>
#include <gtkmm/eventcontrollerscroll.h>
#include <gtkmm/gestureclick.h>
#include <gtkmm/gesturedrag.h>

#include <iostream>

#include "config.h"
#include "jm_capi.h"
#include "model.h"

JugglerView::JugglerView(Model& model) : model_(model) {
#if JMGTK_GL_CORE
  set_allowed_apis(Gdk::GLApi::GL);
  set_required_version(3, 3);
#else
  set_allowed_apis(Gdk::GLApi::GLES);
  set_required_version(3, 0);
#endif
  set_has_depth_buffer(true);
  set_auto_render(false);
  set_hexpand(true);
  set_vexpand(true);

  model_.set_make_current([this] {
    make_current();
    return get_context() && !has_error();
  });
  add_pointer_controllers();
}

JugglerView::~JugglerView() = default;

void JugglerView::on_realize() {
  Gtk::GLArea::on_realize();

  make_current();
  try {
    throw_if_error();
  } catch (const Glib::Error& error) {
    std::cerr << "jmgtk: no GL context: " << error.what() << "\n";
    failed_.emit();
    return;
  }

  // jmlib draws without a vertex array object of its own; a core-profile context needs one bound
  glGenVertexArrays(1, &vao_);
  glBindVertexArray(vao_);

  // The engine outlives the context: a later realize gets a context in the same share group
  const int scale = get_scale_factor();
  engine_ready_ = jm_capi_init(get_width() * scale, get_height() * scale) == 1;
  if (!engine_ready_) {
    std::cerr << "jmgtk: the engine did not start\n";
    failed_.emit();
    return;
  }
  model_.engine_did_start();

  tick_id_ = add_tick_callback(sigc::mem_fun(*this, &JugglerView::on_tick));
}

void JugglerView::on_unrealize() {
  if (tick_id_) {
    remove_tick_callback(tick_id_);
    tick_id_ = 0;
  }
  make_current();
  if (!has_error() && vao_) {
    glDeleteVertexArrays(1, &vao_);
  }
  vao_ = 0;
  engine_ready_ = false;
  Gtk::GLArea::on_unrealize();
}

void JugglerView::on_resize(int width, int height) {
  Gtk::GLArea::on_resize(width, height);
  if (engine_ready_) jm_resize(width, height);
}

bool JugglerView::on_render(const Glib::RefPtr<Gdk::GLContext>&) {
  if (!engine_ready_) return false;
  glBindVertexArray(vao_);
  // The area's buffers start undefined each frame and the 2D view clears only colour
  glClear(GL_DEPTH_BUFFER_BIT);
  jm_frame();
  frame_drawn_.emit(++frames_drawn_);
  return true;
}

void JugglerView::add_pointer_controllers() {
  auto drag = Gtk::GestureDrag::create();
  drag->set_button(0);
  drag->signal_drag_begin().connect([this, drag = drag.get()](double, double) {
    drag_x_ = 0;
    drag_y_ = 0;
    const guint button = drag->get_current_button();
    const bool shift = (drag->get_current_event_state() & Gdk::ModifierType::SHIFT_MASK) != Gdk::ModifierType{};
    panning_ = button == GDK_BUTTON_SECONDARY || button == GDK_BUTTON_MIDDLE || shift;
  });
  drag->signal_drag_update().connect([this](double x, double y) {
    const double width = get_width();
    const double height = get_height();
    const double dx = x - drag_x_;
    const double dy = y - drag_y_;
    drag_x_ = x;
    drag_y_ = y;
    if (width <= 0 || height <= 0) return;
    if (panning_) {
      model_.pan(static_cast<float>(dx / height), static_cast<float>(dy / height));
    } else {
      model_.orbit(static_cast<float>(dx / width), static_cast<float>(dy / height));
    }
  });
  add_controller(drag);

  auto click = Gtk::GestureClick::create();
  click->signal_pressed().connect([this](int presses, double, double) {
    if (presses == 2) model_.set_flag("autoRotate", !model_.flag("autoRotate"));
  });
  add_controller(click);

  auto scroll = Gtk::EventControllerScroll::create();
  scroll->set_flags(Gtk::EventControllerScroll::Flags::VERTICAL);
  scroll->signal_scroll().connect(
      [this, scroll = scroll.get()](double, double dy) {
        // Wheel clicks step; a touchpad's smooth scrolling comes in pixels
        const bool wheel = scroll->get_unit() == Gdk::ScrollUnit::WHEEL;
        model_.zoom_by(static_cast<float>(-dy * (wheel ? 0.02 : 0.002)));
        return true;
      },
      false);
  add_controller(scroll);
}

bool JugglerView::on_tick(const Glib::RefPtr<Gdk::FrameClock>&) {
  queue_render();
  return true;
}
