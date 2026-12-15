#include "diagram_strip.h"

#include <adwaita.h>
#include <gtkmm/gestureclick.h>
#include <pangomm/layout.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <vector>

#include "jm_capi.h"
#include "jm_core.h"
#include "model.h"
#include "strings.h"

namespace {
// Where the strip goes, as the Mac app places it: the longest it gets, and its margins
constexpr int kBottomLength = 900;
constexpr int kSideLength = 760;
constexpr int kMargin = 10;
// A click picks the nearest throw within this many points
constexpr double kReach = 16;

struct Rgba {
  double r, g, b, a;
};

Rgba rgb(int value, double alpha = 1) {
  return {((value >> 16) & 0xff) / 255.0, ((value >> 8) & 0xff) / 255.0, (value & 0xff) / 255.0, alpha};
}

// The Apple apps' colours (DiagramStrip.swift, SharedViews.swift)
const Rgba kBackground{0, 0, 0, 0.45};
const Rgba kRail{1, 1, 1, 0.45};
const Rgba kRung{1, 1, 1, 0.12};
const Rgba kPlainThrow{1, 1, 1, 0.75};
const Rgba kWhite{1, 1, 1, 1};
const Rgba kPass = rgb(0x7dd3fc);
// The throw being made, as the siteswap overlay highlights it
const Rgba kActive = rgb(0xff4444);

jmcore::Json parse(const char* text) {
  jmcore::Json value;
  jmcore::ParseJson(text ? text : "null", &value);
  return value;
}

struct Point {
  double x = 0;
  double y = 0;
};

Point point(const jmcore::Json* value) { return value ? Point{value->num("x"), value->num("y")} : Point{}; }

std::optional<int> color_of(const jmcore::Json& item) {
  const jmcore::Json* value = item.get("objectColor");
  if (!value || value->kind != jmcore::Json::Number) return std::nullopt;
  return static_cast<int>(value->n);
}

// The narrowest gap between neighbouring rows, or all of `across` for a single row
double row_gap(const std::vector<double>& ys, double across) {
  const std::set<double> sorted(ys.begin(), ys.end());
  double gap = across;
  for (auto it = sorted.begin(); it != sorted.end() && std::next(it) != sorted.end(); ++it) {
    gap = std::min(gap, *std::next(it) - *it);
  }
  return gap;
}

// Draws a layout, which runs time along x and the rows along y in `width` x `height`; a vertical strip draws it
// with the axes swapped
class Drawing {
public:
  Drawing(Gtk::Widget& widget, const Cairo::RefPtr<Cairo::Context>& cr, double width, double height, int jugglers,
          const std::string& coloring, bool vertical)
      : widget_(widget), cr_(cr), width_(width), height_(height), jugglers_(jugglers), coloring_(coloring),
        vertical_(vertical) {}

  std::vector<Rgba> colors;
  // Across a vertical strip, the room each row's labels have before they reach the next row's
  double label_room = std::numeric_limits<double>::infinity();

  void ladder(const jmcore::Json& layout) {
    const auto& rails = items(layout, "rails");
    for (size_t i = 0; i + 1 < rails.size(); i += 2) {
      for (const jmcore::Json& x : items(layout, "rungs")) {
        line({x.n, rails[i].num("y")}, {x.n, rails[i + 1].num("y")}, kRung, 1);
      }
    }
    for (const jmcore::Json& rail : rails) {
      line({gutter(), rail.num("y")}, {width_, rail.num("y")}, kRail, 1);
      row_label(static_cast<int>(rail.num("juggler")), rail.num("hand") == 0 ? "R" : "L", rail.num("y"));
    }
    for (const jmcore::Json& curve : items(layout, "curves")) {
      const std::string kind = curve.str("kind");
      set(throw_color(curve.num("beats"), kind == "pass", color_of(curve)));
      quad_curve(point(curve.get("from")), point(curve.get("control")), point(curve.get("to")));
      cr_->set_line_width(1.5);
      if (kind == "hold") cr_->set_dash(std::vector<double>{3, 3}, 0);
      cr_->stroke();
      cr_->unset_dash();
    }
    for (const jmcore::Json& curve : items(layout, "curves")) {
      const jmcore::Json* object = curve.get("object");
      if (!object || object->kind != jmcore::Json::Object) continue;
      set(coloring_ == "plain" ? kWhite : throw_color(curve.num("beats"), false, color_of(curve)));
      dot(at(point(object)), 3.5);
      cr_->fill();
    }
    nodes(layout);
    now_line(layout.num("nowX"));
  }

  void causal(const jmcore::Json& layout) {
    for (const jmcore::Json& row : items(layout, "rows")) {
      line({gutter(), row.num("y")}, {width_, row.num("y")}, kRung, 1);
      const jmcore::Json* hand = row.get("hand");
      const std::string label = !hand || hand->kind != jmcore::Json::Number ? "" : hand->n == 0 ? "R" : "L";
      row_label(static_cast<int>(row.num("juggler")), label, row.num("y"));
    }
    for (const jmcore::Json& arrow : items(layout, "arrows")) {
      const Rgba color = arrow.flag("current") ? kActive
                                               : throw_color(arrow.num("beats"), arrow.flag("pass"), color_of(arrow));
      set(color);
      const Point control = point(arrow.get("control"));
      const Point to = point(arrow.get("to"));
      quad_curve(point(arrow.get("from")), control, to);
      cr_->set_line_width(1.5);
      cr_->stroke();
      arrow_head(at(control), at(to));
      cr_->fill();
    }
    nodes(layout);
    now_line(layout.num("nowX"));
  }

  // A ring around the throws the animation will pause at
  void ring(const jmcore::Json& layout, std::optional<double> target) {
    if (!target) return;
    for (const jmcore::Json& node : items(layout, "nodes")) {
      if (std::abs(node.num("time") - *target) >= 1e-3) continue;
      set(kActive);
      dot(at(point(node.get("at"))), 7);
      cr_->set_line_width(1.5);
      cr_->stroke();
    }
  }

private:
  static const std::vector<jmcore::Json>& items(const jmcore::Json& layout, const char* key) {
    static const std::vector<jmcore::Json> none;
    const jmcore::Json* list = layout.get(key);
    return list ? list->items : none;
  }

  Point at(Point p) const { return vertical_ ? Point{p.y, p.x} : p; }

  // Room for the row labels before the rows start: at the left, or at the top of a vertical strip
  double gutter() const { return vertical_ ? 16 : jugglers_ > 1 ? 26 : 14; }

  void set(const Rgba& c) { cr_->set_source_rgba(c.r, c.g, c.b, c.a); }

  Rgba throw_color(double beats, bool pass, std::optional<int> object) const {
    if (coloring_ == "throw") return rgb(jm_layout_value_color(beats));
    if (coloring_ == "object" && object) return rgb(*object);
    return pass ? kPass : kPlainThrow;
  }

  void line(Point from, Point to, const Rgba& color, double width) {
    const Point a = at(from);
    const Point b = at(to);
    cr_->move_to(a.x, a.y);
    cr_->line_to(b.x, b.y);
    set(color);
    cr_->set_line_width(width);
    cr_->stroke();
  }

  void quad_curve(Point from, Point control, Point to) {
    const Point a = at(from);
    const Point c = at(control);
    const Point b = at(to);
    cr_->move_to(a.x, a.y);
    cr_->curve_to(a.x + 2.0 / 3 * (c.x - a.x), a.y + 2.0 / 3 * (c.y - a.y), b.x + 2.0 / 3 * (c.x - b.x),
                  b.y + 2.0 / 3 * (c.y - b.y), b.x, b.y);
  }

  void dot(Point p, double radius) {
    cr_->begin_new_sub_path();
    cr_->arc(p.x, p.y, radius, 0, 2 * M_PI);
  }

  // A head at `to`, pointing along the curve's last direction and stopping short of the node there
  void arrow_head(Point control, Point to) {
    const double angle = std::atan2(to.y - control.y, to.x - control.x);
    const Point tip{to.x - 4 * std::cos(angle), to.y - 4 * std::sin(angle)};
    cr_->move_to(tip.x, tip.y);
    for (double side : {-0.4, 0.4}) {
      cr_->line_to(tip.x - 7 * std::cos(angle + side), tip.y - 7 * std::sin(angle + side));
    }
    cr_->close_path();
  }

  Glib::RefPtr<Pango::Layout> text(const std::string& label, double size = 11) {
    auto layout = widget_.create_pango_layout(label);
    Pango::FontDescription font("Monospace");
    font.set_absolute_size(size * PANGO_SCALE);
    layout->set_font_description(font);
    return layout;
  }

  double text_width(const Glib::RefPtr<Pango::Layout>& layout) {
    int w = 0, h = 0;
    layout->get_pixel_size(w, h);
    return w;
  }

  // Draws text with its left edge (or centre) at x and its middle at y
  void show(const Glib::RefPtr<Pango::Layout>& layout, double x, double y, bool centered, const Rgba& color) {
    int w = 0, h = 0;
    layout->get_pixel_size(w, h);
    set(color);
    cr_->move_to(centered ? x - w / 2.0 : x, y - h / 2.0);
    layout->show_in_cairo_context(cr_);
  }

  // The row's letters: at the left of a row, or across the top of a vertical strip above it
  void row_label(int juggler, const std::string& hand, double y) {
    const bool lettered = jugglers_ > 1;
    double x = vertical_ ? y - (lettered ? 3.5 : 0) : 3;
    const double top = vertical_ ? 8 : y;
    if (lettered) {
      const Rgba color = juggler >= 0 && juggler < static_cast<int>(colors.size()) ? colors[juggler] : kWhite;
      show(text(std::string(1, static_cast<char>('A' + juggler))), x, top, vertical_, color);
      x += vertical_ ? 7 : 11;
    }
    show(text(hand), x, top, vertical_, kRail);
  }

  void nodes(const jmcore::Json& layout) {
    for (const jmcore::Json& node : items(layout, "nodes")) {
      const bool current = node.flag("current");
      const Rgba color = current ? kActive : kWhite;
      const Point p = at(point(node.get("at")));
      set(color);
      dot(p, current ? 4 : 2.5);
      cr_->fill();
      label(p, node.str("label"), color, node.num("labelSide"));
    }
  }

  // A vertical strip's rows are too close for labels beside them, so its labels go just before the throw, below
  // the row labels and inside the strip, smaller if wider than it
  void label(Point p, const std::string& label, const Rgba& color, double side) {
    if (!vertical_) {
      show(text(label), p.x, p.y + side * 10, true, color);
      return;
    }
    if (p.y - 9 < gutter() + 6) return;
    const double across = height_;
    const double room = std::min(across, label_room) - 4;
    auto layout = text(label);
    double width = text_width(layout);
    if (width > room && width > 0) {
      layout = text(label, std::max(6.0, std::floor(11 * room / width)));
      width = text_width(layout);
    }
    const double half = std::min(width, room) / 2 + 2;
    show(layout, std::min(std::max(p.x, half), across - half), p.y - 9, true, color);
  }

  void now_line(double x) { line({x, 0}, {x, height_}, kActive, 1.5); }

  Gtk::Widget& widget_;
  const Cairo::RefPtr<Cairo::Context>& cr_;
  // The layout's size: along time, then across the rows
  double width_;
  double height_;
  int jugglers_;
  std::string coloring_;
  bool vertical_;
};
}  // namespace

DiagramStrip::DiagramStrip(Model& model) : model_(model) {
  clamp_ = adw_clamp_new();
  adw_clamp_set_unit(ADW_CLAMP(clamp_), ADW_LENGTH_UNIT_PX);
  // all the room up to the longest, as the Mac app's strip
  adw_clamp_set_tightening_threshold(ADW_CLAMP(clamp_), std::max(kBottomLength, kSideLength));
  adw_clamp_set_child(ADW_CLAMP(clamp_), Gtk::Widget::gobj());
  gtk_widget_set_margin_start(clamp_, kMargin);
  gtk_widget_set_margin_end(clamp_, kMargin);
  gtk_widget_set_margin_bottom(clamp_, kMargin);
  gtk_widget_set_margin_top(clamp_, kMargin);
  gtk_widget_set_visible(clamp_, FALSE);
  set_draw_func(sigc::mem_fun(*this, &DiagramStrip::draw));
  add_tick_callback(sigc::mem_fun(*this, &DiagramStrip::on_tick));
  auto click = Gtk::GestureClick::create();
  click->signal_pressed().connect([this](int, double x, double y) { on_pressed(x, y); });
  add_controller(click);
  gtk_accessible_update_property(GTK_ACCESSIBLE(Gtk::Widget::gobj()), GTK_ACCESSIBLE_PROPERTY_LABEL, str::diagram(), -1);
}

void DiagramStrip::sync() {
  const std::string mode = model_.is_started() ? model_.choice("diagram") : "";
  std::string diagram = mode.empty() ? "{}" : jm_get_diagram();
  const jmcore::Json parsed = parse(diagram.c_str());
  const jmcore::Json* throws = parsed.get("throws");
  const bool shown = !mode.empty() && throws && !throws->items.empty() && parsed.num("period") > 0;
  if (diagram != diagram_ || model_.pattern_starts() != starts_) pause_target_.reset();
  starts_ = model_.pattern_starts();
  mode_ = mode;
  diagram_ = std::move(diagram);
  period_ = parsed.num("period");
  jugglers_ = std::max(1, static_cast<int>(parsed.num("jugglers", 1)));
  gtk_widget_set_visible(clamp_, shown);
  if (!shown) return;

  const std::string side = model_.choice("diagramSide");
  vertical_ = side == "left" || side == "right";
  thickness_ = jm_layout_strip_height(mode_.c_str(), diagram_.c_str());
  gtk_orientable_set_orientation(GTK_ORIENTABLE(clamp_), vertical_ ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL);
  adw_clamp_set_maximum_size(ADW_CLAMP(clamp_), vertical_ ? kSideLength : kBottomLength);
  gtk_widget_set_halign(clamp_, !vertical_ ? GTK_ALIGN_FILL : side == "left" ? GTK_ALIGN_START : GTK_ALIGN_END);
  gtk_widget_set_valign(clamp_, vertical_ ? GTK_ALIGN_FILL : GTK_ALIGN_END);
  set_content_width(vertical_ ? static_cast<int>(thickness_) : 0);
  set_content_height(vertical_ ? 0 : static_cast<int>(thickness_));
  queue_draw();
}

void DiagramStrip::place(int top, int bottom, int side_bottom) {
  const int margin_top = vertical_ ? top : kMargin;
  const int margin_bottom = vertical_ ? side_bottom : bottom;
  if (gtk_widget_get_margin_top(clamp_) != margin_top) gtk_widget_set_margin_top(clamp_, margin_top);
  if (gtk_widget_get_margin_bottom(clamp_) != margin_bottom) gtk_widget_set_margin_bottom(clamp_, margin_bottom);
}

bool DiagramStrip::on_tick(const Glib::RefPtr<Gdk::FrameClock>&) {
  if (get_mapped()) {
    check_pause();
    queue_draw();
  }
  return true;
}

void DiagramStrip::draw(const Cairo::RefPtr<Cairo::Context>& cr, int width, int height) {
  if (mode_.empty() || width <= 0 || height <= 0) return;
  const double radius = 4;
  cr->begin_new_sub_path();
  cr->arc(width - radius, radius, radius, -M_PI / 2, 0);
  cr->arc(width - radius, height - radius, radius, 0, M_PI / 2);
  cr->arc(radius, height - radius, radius, M_PI / 2, M_PI);
  cr->arc(radius, radius, radius, M_PI, 3 * M_PI / 2);
  cr->close_path();
  cr->set_source_rgba(kBackground.r, kBackground.g, kBackground.b, kBackground.a);
  cr->fill_preserve();
  cr->clip();

  // the layout's size: along time, then across the rows
  const double along = vertical_ ? height : width;
  const double across = vertical_ ? width : height;
  const std::string coloring = model_.choice("diagramColoring");
  const std::string objects = coloring == "object" ? jm_get_diagram_objects() : "";
  const jmcore::Json layout = parse(jm_layout_diagram(mode_.c_str(), diagram_.c_str(),
                                                      objects.empty() ? nullptr : objects.c_str(),
                                                      jm_get_diagram_time(), along, across));
  if (layout.kind != jmcore::Json::Object) return;

  Drawing drawing(*this, cr, along, across, jugglers_, coloring, vertical_);
  for (int j = 0; j < jugglers_; ++j) {
    drawing.colors.push_back(model_.flag("colorJugglers") ? rgb(jm_get_juggler_color(j)) : kWhite);
  }
  std::vector<double> ys;
  const jmcore::Json* rows = layout.get(mode_ == "ladder" ? "rails" : "rows");
  for (const jmcore::Json& row : rows ? rows->items : std::vector<jmcore::Json>{}) ys.push_back(row.num("y"));
  drawing.label_room = row_gap(ys, across);
  if (mode_ == "ladder") drawing.ladder(layout);
  else drawing.causal(layout);
  drawing.ring(layout, pause_target_);
}

void DiagramStrip::on_pressed(double x, double y) {
  if (model_.is_paused()) {
    pause_target_.reset();
    model_.set_paused(false);
    return;
  }
  // layouts run time along x; a vertical strip has it along y
  const double px = vertical_ ? y : x;
  const double py = vertical_ ? x : y;
  const double along = vertical_ ? get_height() : get_width();
  const double across = vertical_ ? get_width() : get_height();
  const double now = jm_get_diagram_time();
  const jmcore::Json layout =
      parse(jm_layout_diagram(mode_.c_str(), diagram_.c_str(), nullptr, now, along, across));
  const jmcore::Json* nodes = layout.get("nodes");
  std::optional<double> time;
  double nearest = kReach;
  for (const jmcore::Json& node : nodes ? nodes->items : std::vector<jmcore::Json>{}) {
    const Point at = point(node.get("at"));
    const double distance = std::hypot(at.x - px, at.y - py);
    if (distance <= nearest) {
      nearest = distance;
      time = node.num("time");
    }
  }
  if (!time || period_ <= 0) return;
  pause_target_ = *time < now ? *time + std::ceil((now - *time) / period_) * period_ : *time;
  last_time_ = now;
}

void DiagramStrip::check_pause() {
  if (!pause_target_ || period_ <= 0) return;
  const double now = jm_get_diagram_time();
  if (now < last_time_) *pause_target_ -= period_;
  last_time_ = now;
  if (now >= *pause_target_) {
    pause_target_.reset();
    model_.set_paused(true);
  }
}
