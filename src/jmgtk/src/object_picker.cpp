#include "object_picker.h"

#include <gtkmm/grid.h>
#include <gtkmm/image.h>
#include <gtkmm/label.h>
#include <gtkmm/togglebutton.h>

#include <algorithm>
#include <utility>

#include "model.h"
#include "strings.h"

namespace {
bool includes(const std::vector<std::string>& values, const std::string& value) {
  return std::find(values.begin(), values.end(), value) != values.end();
}
}  // namespace

void Updates::sync() {
  syncing = true;
  for (const auto& update : updates) update();
  syncing = false;
}

std::vector<std::string> random_last(std::vector<std::string> values) {
  if (!values.empty() && values.front() == "random") std::rotate(values.begin(), values.begin() + 1, values.end());
  return values;
}

const char* object_icon(const std::string& object, bool fish) {
  if (object == "ball") return "jm-ball-symbolic";
  if (object == "club") return fish ? "jm-fish-symbolic" : "jm-club-symbolic";
  if (object == "ring") return "jm-ring-symbolic";
  return "jm-objects-symbolic";
}

Gtk::Widget* choice_row(Model& model, Updates& updates, const char* title, const std::string& setting,
                        const std::vector<std::string>& values, std::function<void()> chosen, int columns) {
  auto* grid = Gtk::make_managed<Gtk::Grid>();
  grid->set_column_homogeneous(true);
  grid->set_row_spacing(4);
  grid->set_column_spacing(4);
  if (columns <= 0) columns = values.size() > 4 ? 3 : std::max(1, static_cast<int>(values.size()));
  for (size_t i = 0; i < values.size(); ++i) {
    const std::string value = values[i];
    const char* label = str::choiceTitle(setting, value);
    auto* button = Gtk::make_managed<Gtk::ToggleButton>(label ? label : value);
    button->set_tooltip_text(label ? label : value);
    if (auto* text = dynamic_cast<Gtk::Label*>(button->get_child())) text->set_ellipsize(Pango::EllipsizeMode::END);
    button->signal_toggled().connect([&model, &updates, setting, value, chosen] {
      if (updates.syncing) return;
      model.set_choice(setting, value);
      if (chosen) chosen();
    });
    updates.updates.push_back([&model, button, setting, value] { button->set_active(model.choice(setting) == value); });
    grid->attach(*button, static_cast<int>(i) % columns, static_cast<int>(i) / columns);
  }
  auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
  auto* heading = Gtk::make_managed<Gtk::Label>(title);
  heading->set_xalign(0);
  heading->add_css_class("caption-heading");
  heading->add_css_class("dim-label");
  row->append(*heading);
  row->append(*grid);
  return row;
}

ObjectPicker::ObjectPicker(Model& model, bool styles_first, int icon_size) : model_(model) {
  box_ = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 8);
  box_->add_css_class("jm-object-picker");
  const auto resync = [this] { sync(); };

  // The kinds, the pattern's own objects first where it has them
  auto* kinds = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
  kinds->set_homogeneous(true);
  for (const std::string& value : model_.choices("object")) {
    auto* button = Gtk::make_managed<Gtk::ToggleButton>();
    auto* icon = Gtk::make_managed<Gtk::Image>();
    icon->set_pixel_size(icon_size);
    icon->set_from_icon_name(object_icon(value));
    button->set_child(*icon);
    const char* label = str::choiceTitle("object", value);
    button->set_tooltip_text(label ? label : value);
    gtk_accessible_update_property(GTK_ACCESSIBLE(button->gobj()), GTK_ACCESSIBLE_PROPERTY_LABEL,
                                   label ? label : value.c_str(), -1);
    button->signal_toggled().connect([this, value] {
      if (updates_.syncing) return;
      model_.choose_object(value);
      sync();
    });
    updates_.updates.push_back([this, button, value] {
      button->set_visible(includes(model_.objects_offered(), value));
      button->set_active(model_.displayed_object() == value);
    });
    kinds->append(*button);
  }

  // The styles of each kind juggled, in the order the kinds are offered, a club's decorations after its styles;
  // reversed above the kinds, so a club's decorations come first
  std::vector<Gtk::Widget*> styles;
  const std::pair<const char*, const char*> looks[] = {
      {"ball", str::objectLookBalls()}, {"club", str::objectLookClubs()}, {"ring", str::objectLookRings()}};
  for (const auto& [kind, title] : looks) {
    const std::string setting = Model::look_setting(kind);
    Gtk::Widget* row = choice_row(model_, updates_, title, setting, random_last(model_.choices(setting)), resync, 3);
    updates_.updates.push_back(
        [this, row, kind = std::string(kind)] { row->set_visible(includes(model_.look_kinds(), kind)); });
    styles.push_back(row);
    if (std::string(kind) == "club") {
      Gtk::Widget* decoration =
          choice_row(model_, updates_, str::objectDecoration(), "decoration", model_.choices("decoration"), resync, 3);
      updates_.updates.push_back(
          [this, decoration] { decoration->set_visible(includes(model_.look_kinds(), "club")); });
      styles.push_back(decoration);
    }
  }

  if (styles_first) {
    std::reverse(styles.begin(), styles.end());
    for (Gtk::Widget* row : styles) box_->append(*row);
    box_->append(*kinds);
  } else {
    box_->append(*kinds);
    for (Gtk::Widget* row : styles) box_->append(*row);
  }
  sync();
}
