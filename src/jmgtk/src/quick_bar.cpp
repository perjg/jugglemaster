#include "quick_bar.h"

#include <adwaita.h>
#include <glibmm/main.h>
#include <sigc++/adaptors/track_obj.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/eventcontrollermotion.h>
#include <gtkmm/gestureclick.h>
#include <gtkmm/flowbox.h>
#include <gtkmm/flowboxchild.h>
#include <gtkmm/grid.h>
#include <gtkmm/image.h>
#include <gtkmm/label.h>
#include <gtkmm/popover.h>
#include <gtkmm/scale.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/togglebutton.h>

#include <algorithm>
#include <cmath>

#include "jm_capi.h"
#include "model.h"
#include "object_picker.h"
#include "strings.h"

namespace {
constexpr int kPanelSpacing = 12;
// Between the controls in the bar
constexpr int kSpacing = 2;
// More's popover: its width, and the height it scrolls beyond (as the Mac app's)
constexpr int kMoreWidth = 300;
constexpr int kMoreHeight = 520;

Gtk::Label* heading(const char* title) {
  auto* label = Gtk::make_managed<Gtk::Label>(title);
  label->set_xalign(0);
  label->add_css_class("caption-heading");
  label->add_css_class("dim-label");
  return label;
}

Gtk::Box* vbox(int spacing) { return Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, spacing); }

// The name screen readers give a control whose face is an icon, a symbol or a value; its tooltip adds the key
void set_accessible_label(Gtk::Widget& widget, const char* label) {
  gtk_accessible_update_property(GTK_ACCESSIBLE(widget.gobj()), GTK_ACCESSIBLE_PROPERTY_LABEL, label, -1);
}

const char* engine_name(int engine) {
  return engine == JM_ENGINE_JUGGLESAVER ? str::engineJuggleSaver() : str::engineJuggleMaster();
}

bool is_panel(QuickControl control) {
  return control == QuickControl::speed || control == QuickControl::objects || control == QuickControl::scene ||
         control == QuickControl::view;
}

// Controls with a button of their own, which More shows after the others' commands
bool is_setting(QuickControl control) {
  return control == QuickControl::mode || control == QuickControl::engine ||
         control == QuickControl::trails || control == QuickControl::settings;
}

// The commands of a control that is neither a panel nor a setting, one button each
std::vector<Command> commands_of(QuickControl control) {
  switch (control) {
    case QuickControl::category: return {Command::previousCategory, Command::nextCategory};
    case QuickControl::pattern: return {Command::previousPattern, Command::nextPattern};
    case QuickControl::info: return {Command::info};
    case QuickControl::share: return {Command::share};
    case QuickControl::randomize: return {Command::randomize};
    case QuickControl::pause: return {Command::pause};
    case QuickControl::diagram: return {Command::nextDiagram};
    case QuickControl::siteswap: return {Command::siteswapOverlay};
    case QuickControl::fullScreen: return {Command::fullScreen};
    case QuickControl::help: return {Command::help};
    default: return {};
  }
}

// A popover that opens above its button, its choices styled as the apps' (style.css)
Gtk::Popover* panel_popover(Gtk::Widget& child) {
  auto* popover = Gtk::make_managed<Gtk::Popover>();
  popover->set_position(Gtk::PositionType::TOP);
  popover->add_css_class("jm-panel");
  popover->set_child(child);
  return popover;
}

// Pointer input inside a popover, which is a surface of its own
void watch_input(Gtk::Popover& popover, const std::function<void()>& note) {
  auto motion = Gtk::EventControllerMotion::create();
  motion->signal_motion().connect([note](double, double) { note(); });
  popover.add_controller(motion);
  auto press = Gtk::GestureClick::create();
  press->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
  press->signal_pressed().connect([note](int, double, double) { note(); });
  popover.add_controller(press);
}
}  // namespace

QuickBar::QuickBar(Model& model, std::vector<QuickControl> pinned)
    : Glib::ObjectBase("JmQuickBar"), model_(model), pinned_(std::move(pinned)) {
  add_css_class("osd");
  add_css_class("jm-quick-bar");
  for (QuickControl control : all_quick_controls()) {
    Gtk::Widget* widget = bar_control(control);
    widget->set_parent(*this);
    bar_[control] = widget;
  }
  more_ = more_button();
  more_->set_parent(*this);
  update_more();
  sync();
}

QuickBar::~QuickBar() {
  while (Gtk::Widget* child = get_first_child()) child->unparent();
}

void QuickBar::sync() { updates_.sync(); }

// MARK: Layout

Gtk::SizeRequestMode QuickBar::get_request_mode_vfunc() const { return Gtk::SizeRequestMode::CONSTANT_SIZE; }

void QuickBar::measure_vfunc(Gtk::Orientation orientation, int, int& minimum, int& natural, int& minimum_baseline,
                             int& natural_baseline) const {
  minimum_baseline = natural_baseline = -1;
  int more_minimum = 0, more_natural = 0, unused = 0;
  more_->measure(orientation, -1, more_minimum, more_natural, unused, unused);
  if (orientation == Gtk::Orientation::VERTICAL) {
    minimum = more_minimum;
    natural = more_natural;
    for (const auto& [control, widget] : bar_) {
      int child_minimum = 0, child_natural = 0;
      widget->measure(orientation, -1, child_minimum, child_natural, unused, unused);
      minimum = std::max(minimum, child_minimum);
      natural = std::max(natural, child_natural);
    }
    return;
  }
  // as narrow as More alone: pinned controls that do not fit go under it
  minimum = more_natural;
  natural = more_natural;
  for (QuickControl control : pinned_) {
    int child_minimum = 0, child_natural = 0;
    bar_.at(control)->measure(orientation, -1, child_minimum, child_natural, unused, unused);
    natural += child_natural + kSpacing;
  }
}

void QuickBar::size_allocate_vfunc(int width, int height, int) {
  int unused = 0, more_width = 0;
  more_->measure(Gtk::Orientation::HORIZONTAL, -1, unused, more_width, unused, unused);
  // the pinned controls that fit beside More, in order
  std::vector<std::pair<QuickControl, int>> fitting;
  int used = 0;
  for (QuickControl control : pinned_) {
    int child_width = 0;
    bar_.at(control)->measure(Gtk::Orientation::HORIZONTAL, -1, unused, child_width, unused, unused);
    if (used + child_width + kSpacing + more_width > width) break;
    used += child_width + kSpacing;
    fitting.emplace_back(control, child_width);
  }
  std::vector<QuickControl> shown;
  for (const auto& [control, child_width] : fitting) shown.push_back(control);
  for (const auto& [control, widget] : bar_) {
    widget->set_child_visible(std::find(shown.begin(), shown.end(), control) != shown.end());
  }

  int x = std::max(0, (width - used - more_width) / 2);
  for (const auto& [control, child_width] : fitting) {
    bar_.at(control)->size_allocate(Gtk::Allocation(x, 0, child_width, height), -1);
    x += child_width + kSpacing;
  }
  more_->size_allocate(Gtk::Allocation(x, 0, more_width, height), -1);

  if (shown != shown_) {
    shown_ = std::move(shown);
    // More's contents change outside the allocation
    if (!more_pending_) {
      more_pending_ = true;
      // tracked by the bar, so it does not run after the bar is gone
      Glib::signal_idle().connect_once(sigc::track_obj(
          [this] {
            more_pending_ = false;
            update_more();
          },
          *this));
    }
  }
}

// MARK: Controls

Gtk::Widget* QuickBar::command_button(Command command, const char* icon, bool toggle) {
  Gtk::Button* button = toggle ? Gtk::make_managed<Gtk::ToggleButton>() : Gtk::make_managed<Gtk::Button>();
  button->set_icon_name(icon);
  button->add_css_class("flat");
  button->set_action_name(command_action(command));
  button->set_tooltip_text(command_tooltip(command));
  set_accessible_label(*button, command_info(command).title());
  return button;
}

// The button of one of a control's commands, as the bar and More show it
Gtk::Widget* QuickBar::bar_command(Command command) {
  switch (command) {
    case Command::previousCategory: return command_button(command, "jm-category-previous-symbolic");
    case Command::nextCategory: return command_button(command, "jm-category-next-symbolic");
    case Command::previousPattern: return command_button(command, "go-previous-symbolic");
    case Command::nextPattern: return command_button(command, "go-next-symbolic");
    case Command::info: return command_button(command, "info-outline-symbolic");
    case Command::share: return command_button(command, "jm-share-symbolic");
    case Command::randomize: return randomize_button();
    case Command::pause: {
      auto* button = static_cast<Gtk::Button*>(command_button(command, "media-playback-pause-symbolic", true));
      updates_.updates.push_back([this, button] {
        button->set_icon_name(model_.is_paused() ? "media-playback-start-symbolic" : "media-playback-pause-symbolic");
      });
      return button;
    }
    case Command::nextDiagram: return diagram_button();
    case Command::siteswapOverlay: return command_button(command, "jm-keyboard-symbolic", true);
    case Command::fullScreen: return command_button(command, "view-fullscreen-symbolic");
    case Command::help: return command_button(command, "dialog-question-symbolic");
    default: return Gtk::make_managed<Gtk::Box>();
  }
}

Gtk::Widget* QuickBar::bar_control(QuickControl control) {
  if (is_panel(control)) return panel_button(control, *panel(control));
  switch (control) {
    case QuickControl::mode: return mode_button();
    case QuickControl::engine: return engine_button();
    case QuickControl::trails: return trails_button();
    case QuickControl::settings: {
      auto* button = Gtk::make_managed<Gtk::Button>();
      button->set_icon_name("emblem-system-symbolic");
      button->add_css_class("flat");
      button->set_tooltip_text(str::settings());
      set_accessible_label(*button, str::settings());
      button->signal_clicked().connect([this] {
        more_->popdown();
        settings_.emit();
      });
      return button;
    }
    default: break;
  }
  auto* box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 0);
  for (Command command : commands_of(control)) box->append(*bar_command(command));
  return box;
}

Gtk::Widget* QuickBar::panel(QuickControl control) {
  switch (control) {
    case QuickControl::speed: return speed_panel();
    case QuickControl::objects: return objects_panel();
    case QuickControl::scene: return scene_panel();
    default: return view_panel();
  }
}

Gtk::MenuButton* QuickBar::panel_button(QuickControl control, Gtk::Widget& panel) {
  auto* box = vbox(8);
  box->set_margin(6);
  box->append(*heading(quick_control_title(control)));
  box->append(panel);
  auto* button = Gtk::make_managed<Gtk::MenuButton>();
  button->set_direction(Gtk::ArrowType::UP);
  auto* popover = panel_popover(*box);
  watch_input(*popover, [this] { input_.emit(); });
  button->set_popover(*popover);
  button->set_has_frame(false);
  switch (control) {
    case QuickControl::speed: {
      auto* label = Gtk::make_managed<Gtk::Label>();
      label->add_css_class("monospace");
      button->add_css_class("jm-speed");
      button->set_child(*label);
      updates_.updates.push_back([this, button, label] {
        const std::string shown = Model::speed_label(model_.speed_multiple());
        label->set_label(shown);
        const std::string title = std::string(str::speed()) + " " + shown;
        button->set_tooltip_text(title);
        set_accessible_label(*button, title.c_str());
      });
      break;
    }
    case QuickControl::objects: {
      auto* icon = Gtk::make_managed<Gtk::Image>();
      button->set_child(*icon);
      button->set_tooltip_text(std::string(str::objects()) + " (" + command_key_label(Command::nextObject) + ")");
      set_accessible_label(*button, str::objects());
      updates_.updates.push_back([this, icon] {
        icon->set_from_icon_name(object_icon(model_.displayed_object(), model_.juggles_fish()));
      });
      break;
    }
    case QuickControl::scene:
      button->set_icon_name("jm-scene-symbolic");
      button->set_tooltip_text(str::scene());
      set_accessible_label(*button, str::scene());
      break;
    default:
      button->set_icon_name("jm-camera-symbolic");
      button->set_tooltip_text(str::view());
      set_accessible_label(*button, str::view());
      break;
  }
  return button;
}

Gtk::Widget* QuickBar::mode_button() {
  auto* button = Gtk::make_managed<Gtk::Button>();
  button->add_css_class("flat");
  button->add_css_class("monospace");
  button->signal_clicked().connect(
      [this] { model_.set_choice("mode", model_.choice("mode") == "2d" ? "3d" : "2d"); });
  updates_.updates.push_back([this, button] {
    const char* name = str::choiceTitle("mode", model_.choice("mode"));
    button->set_label(name ? name : "");
    // after set_label, which names the button by its text
    const std::string title = std::string(str::mode()) + ": " + (name ? name : "");
    button->set_tooltip_text(title);
    set_accessible_label(*button, title.c_str());
  });
  return button;
}

Gtk::Widget* QuickBar::engine_button() {
  auto* button = Gtk::make_managed<Gtk::Button>();
  button->add_css_class("flat");
  button->add_css_class("monospace");
  button->signal_clicked().connect([this] {
    model_.set_engine(model_.engine() == JM_ENGINE_JUGGLESAVER ? JM_ENGINE_JUGGLEMASTER : JM_ENGINE_JUGGLESAVER);
  });
  updates_.updates.push_back([this, button] {
    const int engine = model_.engine();
    const bool can_switch = model_.can_switch_engine();
    button->set_label(engine == JM_ENGINE_JUGGLESAVER ? "JS" : "JM");
    button->set_sensitive(can_switch);
    const std::string name = engine_name(engine);
    // after set_label, which names the button by its text
    const std::string title = std::string(str::engine()) + ": " + (can_switch ? name : str::engineOnly(name));
    button->set_tooltip_text(title);
    set_accessible_label(*button, title.c_str());
  });
  return button;
}

Gtk::Widget* QuickBar::trails_button() {
  auto* button = Gtk::make_managed<Gtk::ToggleButton>();
  button->set_icon_name("jm-trails-symbolic");
  button->add_css_class("flat");
  button->signal_toggled().connect([this] {
    if (updates_.syncing) return;
    model_.cycle("trails");
    sync();
  });
  updates_.updates.push_back([this, button] {
    const std::string trails = model_.choice("trails");
    button->set_active(trails != "off");
    const char* name = str::choiceTitle("trails", trails);
    const std::string title = std::string(str::trails()) + ": " + (name ? name : trails);
    button->set_tooltip_text(title);
    set_accessible_label(*button, title.c_str());
  });
  return button;
}

Gtk::Widget* QuickBar::diagram_button() {
  auto* button = Gtk::make_managed<Gtk::ToggleButton>();
  button->set_icon_name("jm-diagram-symbolic");
  button->add_css_class("flat");
  button->set_tooltip_text(command_tooltip(Command::nextDiagram));
  set_accessible_label(*button, command_info(Command::nextDiagram).title());
  button->signal_toggled().connect([this] {
    if (updates_.syncing) return;
    model_.cycle("diagram");
    sync();
  });
  updates_.updates.push_back([this, button] { button->set_active(!model_.choice("diagram").empty()); });
  return button;
}

// On and off, where the randomize command always picks anew
Gtk::Widget* QuickBar::randomize_button() {
  auto* button = Gtk::make_managed<Gtk::ToggleButton>();
  button->set_icon_name("jm-shuffle-symbolic");
  button->add_css_class("flat");
  button->set_tooltip_text(str::randomizeControl());
  set_accessible_label(*button, str::randomizeControl());
  button->signal_toggled().connect([this, button] {
    if (updates_.syncing) return;
    model_.set_randomizing(button->get_active());
    sync();
  });
  updates_.updates.push_back([this, button] {
    button->set_active(model_.is_randomizing());
    button->set_sensitive(model_.library() != nullptr);
  });
  return button;
}

Gtk::Widget* QuickBar::choice_row(const char* title, const std::string& setting,
                                  const std::vector<std::string>& values) {
  return ::choice_row(model_, updates_, title, setting, values, [this] { sync(); });
}

Gtk::Widget* QuickBar::speed_panel() {
  auto* panel = vbox(kPanelSpacing);
  panel->set_size_request(260, -1);

  auto* choices = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
  choices->set_homogeneous(true);
  for (double multiple : Model::speed_choices()) {
    auto* button = Gtk::make_managed<Gtk::ToggleButton>(Model::speed_label(multiple));
    button->set_tooltip_text(multiple == 1 ? command_tooltip(Command::baseSpeed) : Model::speed_label(multiple));
    button->signal_toggled().connect([this, multiple] {
      if (updates_.syncing) return;
      model_.set_speed_multiple(multiple);
      sync();
    });
    updates_.updates.push_back(
        [this, button, multiple] { button->set_active(std::abs(model_.speed_multiple() - multiple) < 0.001); });
    choices->append(*button);
  }
  panel->append(*choices);

  const auto step_button = [](const char* label, Command command) {
    auto* button = Gtk::make_managed<Gtk::Button>(label);
    button->set_size_request(44, -1);
    button->set_action_name(command_action(command));
    button->set_tooltip_text(command_tooltip(command));
    set_accessible_label(*button, command_info(command).title());
    return button;
  };
  const auto& steps = Model::speed_steps();
  auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
  row->append(*step_button("\u2212", Command::slower));
  auto* scale = Gtk::make_managed<Gtk::Scale>();
  scale->set_range(0, static_cast<double>(steps.size() - 1));
  scale->set_increments(1, 1);
  scale->set_round_digits(0);
  scale->set_draw_value(false);
  scale->set_hexpand(true);
  scale->signal_value_changed().connect([this, scale] {
    if (updates_.syncing) return;
    const auto& steps = Model::speed_steps();
    const size_t index = std::min(steps.size() - 1, static_cast<size_t>(std::lround(scale->get_value())));
    model_.set_speed_multiple(steps[index]);
  });
  updates_.updates.push_back([this, scale] {
    const auto& steps = Model::speed_steps();
    const double multiple = model_.speed_multiple();
    const auto at = std::find_if(steps.begin(), steps.end(), [&](double step) { return step >= multiple - 0.001; });
    scale->set_value(static_cast<double>(at == steps.end() ? steps.size() - 1 : at - steps.begin()));
    // the slider's value is a step's index: the multiple is read out instead
    const std::string shown = Model::speed_label(multiple);
    set_accessible_label(*scale, str::speed());
    gtk_accessible_update_property(GTK_ACCESSIBLE(scale->gobj()), GTK_ACCESSIBLE_PROPERTY_VALUE_TEXT, shown.c_str(),
                                   -1);
  });
  row->append(*scale);
  row->append(*step_button("+", Command::faster));
  panel->append(*row);
  return panel;
}

// How the objects are coloured; then the styles of the kinds juggled above the kinds, so the kind is chosen nearest
// the bar (Apple: ObjectTypePicker with stylesFirst)
Gtk::Widget* QuickBar::objects_panel() {
  auto* panel = vbox(kPanelSpacing);
  panel->set_size_request(280, -1);
  panel->append(*choice_row(str::objectColors(), "objectColoring", model_.choices("objectColoring")));

  auto picker = std::make_unique<ObjectPicker>(model_, true, 32);
  panel->append(picker->widget());
  updates_.updates.push_back([picker = picker.get()] { picker->sync(); });
  pickers_.push_back(std::move(picker));
  return panel;
}

// What the juggling is shown in, the stage nearest the bar
Gtk::Widget* QuickBar::scene_panel() {
  auto* panel = vbox(kPanelSpacing);
  panel->set_size_request(280, -1);
  panel->append(*choice_row(str::trails(), "trails", model_.choices("trails")));

  const auto flag_row = [this](const char* title, const char* key) {
    auto* row = vbox(4);
    auto* label = Gtk::make_managed<Gtk::Label>(title);
    label->set_xalign(0);
    label->add_css_class("caption-heading");
    label->add_css_class("dim-label");
    row->append(*label);
    auto* toggles = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
    toggles->set_homogeneous(true);
    for (const bool on : {true, false}) {
      auto* button = Gtk::make_managed<Gtk::ToggleButton>(on ? str::on() : str::off());
      button->signal_toggled().connect([this, on, key] {
        if (updates_.syncing) return;
        model_.set_flag(key, on);
        sync();
      });
      updates_.updates.push_back([this, button, on, key] { button->set_active(model_.flag(key) == on); });
      toggles->append(*button);
    }
    row->append(*toggles);
    return row;
  };
  auto* jugglers = flag_row(str::colorJugglers(), "colorJugglers");
  updates_.updates.push_back(
      [this, jugglers] { jugglers->set_visible(model_.is_started() && jm_get_juggler_count() > 1); });
  panel->append(*jugglers);
  panel->append(*choice_row(str::body(), "body", model_.choices("body")));
  panel->append(*flag_row(str::hands(), "hands"));
  panel->append(*choice_row(str::shadows(), "shadows", model_.choices("shadows")));
  panel->append(*choice_row(str::floor(), "floor", model_.choices("floor")));
  panel->append(*choice_row(str::stage(), "stage", model_.choices("stage")));
  return panel;
}

Gtk::Widget* QuickBar::view_panel() {
  auto* panel = vbox(8);
  panel->set_size_request(270, -1);
  panel->append(*choice_row(str::mode(), "mode", model_.choices("mode")));

  auto* presets = Gtk::make_managed<Gtk::Grid>();
  presets->set_row_spacing(4);
  presets->set_column_spacing(4);
  presets->set_column_homogeneous(true);
  const auto& order = camera_presets();
  for (size_t i = 0; i < order.size(); ++i) {
    const int preset = order[i];
    auto* button = Gtk::make_managed<Gtk::ToggleButton>(camera_title(preset));
    button->set_tooltip_text(command_tooltip(static_cast<Command>(static_cast<int>(Command::camera1) + i)));
    button->signal_toggled().connect([this, preset] {
      if (updates_.syncing) return;
      model_.set_camera_preset(preset);
      sync();
    });
    updates_.updates.push_back([this, button, preset] { button->set_active(model_.camera_preset() == preset); });
    presets->attach(*button, static_cast<int>(i) % 3, static_cast<int>(i) / 3);
  }
  panel->append(*presets);

  auto* zoom = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
  zoom->set_homogeneous(true);
  const std::pair<Command, const char*> buttons[] = {{Command::zoomOut, "zoom-out-symbolic"},
                                                     {Command::zoomIn, "zoom-in-symbolic"},
                                                     {Command::zoomReset, "zoom-original-symbolic"}};
  for (const auto& [command, icon] : buttons) {
    Gtk::Widget* button = command_button(command, icon);
    button->remove_css_class("flat");
    zoom->append(*button);
  }
  panel->append(*zoom);
  panel->append(*choice_row(str::cameraMotion(), "camera", model_.choices("camera")));

  // whom the camera follows, for a pattern with several jugglers: a button per juggler, made again for another count
  auto* follow = vbox(0);
  auto follow_updates = std::make_shared<Updates>();
  auto follow_shown = std::make_shared<std::vector<std::string>>();
  updates_.updates.push_back([this, follow, follow_updates, follow_shown] {
    const auto choices = model_.follow_choices();
    if (choices != *follow_shown) {
      *follow_shown = choices;
      follow_updates->updates.clear();
      while (Gtk::Widget* child = follow->get_first_child()) follow->remove(*child);
      if (choices.size() > 1) {
        follow->append(
            *::choice_row(model_, *follow_updates, str::cameraFollow(), "follow", choices, [this] { sync(); }));
      }
    }
    follow->set_visible(choices.size() > 1);
    follow_updates->sync();
  });
  panel->append(*follow);
  return panel;
}

// MARK: More

Gtk::MenuButton* QuickBar::more_button() {
  auto* buttons = Gtk::make_managed<Gtk::FlowBox>();
  buttons->set_selection_mode(Gtk::SelectionMode::NONE);
  buttons->set_homogeneous(true);
  buttons->set_max_children_per_line(8);
  buttons->set_column_spacing(4);
  buttons->set_row_spacing(4);
  buttons->add_css_class("osd");
  buttons->add_css_class("jm-more-buttons");
  const auto add_button = [this, buttons](QuickControl control, Gtk::Widget* widget) {
    auto* child = Gtk::make_managed<Gtk::FlowBoxChild>();
    child->set_focusable(false);
    child->set_child(*widget);
    buttons->append(*child);
    more_items_[control].push_back(child);
  };
  // the commands, then the settings' buttons
  for (QuickControl control : all_quick_controls()) {
    for (Command command : commands_of(control)) {
      Gtk::Widget* widget = bar_command(command);
      // More closes before a command that opens a sheet
      if (command == Command::info || command == Command::share || command == Command::help) {
        static_cast<Gtk::Button*>(widget)->signal_clicked().connect([this] { more_->popdown(); }, false);
      }
      add_button(control, widget);
    }
  }
  for (QuickControl control : all_quick_controls()) {
    if (is_setting(control)) add_button(control, bar_control(control));
  }
  more_buttons_ = buttons;

  auto* rest = vbox(kPanelSpacing);
  rest->append(*buttons);
  for (QuickControl control : all_quick_controls()) {
    if (!is_panel(control)) continue;
    auto* section = vbox(8);
    section->append(*heading(quick_control_title(control)));
    section->append(*panel(control));
    rest->append(*section);
    more_items_[control].push_back(section);
  }
  auto* edit = Gtk::make_managed<Gtk::Button>(str::editQuickBar());
  edit->set_tooltip_text(str::editQuickBar());
  edit->signal_clicked().connect([this] { gtk_stack_set_visible_child_name(GTK_STACK(more_stack_), "edit"); });
  rest->append(*edit);

  more_stack_ = gtk_stack_new();
  gtk_stack_set_vhomogeneous(GTK_STACK(more_stack_), FALSE);
  gtk_stack_set_interpolate_size(GTK_STACK(more_stack_), TRUE);
  gtk_stack_add_named(GTK_STACK(more_stack_), GTK_WIDGET(rest->gobj()), "more");
  gtk_stack_add_named(GTK_STACK(more_stack_), GTK_WIDGET(editor()->gobj()), "edit");

  auto* scrolled = Gtk::make_managed<Gtk::ScrolledWindow>();
  scrolled->set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
  scrolled->set_propagate_natural_height(true);
  scrolled->set_max_content_height(kMoreHeight);
  scrolled->set_size_request(kMoreWidth, -1);
  gtk_scrolled_window_set_child(scrolled->gobj(), more_stack_);
  auto* popover = panel_popover(*scrolled);
  watch_input(*popover, [this] { input_.emit(); });
  popover->signal_closed().connect([this] { gtk_stack_set_visible_child_name(GTK_STACK(more_stack_), "more"); });

  auto* button = Gtk::make_managed<Gtk::MenuButton>();
  button->set_direction(Gtk::ArrowType::UP);
  button->set_icon_name("view-more-symbolic");
  button->set_has_frame(false);
  button->set_tooltip_text(str::more());
  set_accessible_label(*button, str::more());
  button->set_popover(*popover);
  return button;
}

// A check per control: checked ones are in the bar
Gtk::Widget* QuickBar::editor() {
  auto* box = vbox(6);
  auto* hint = Gtk::make_managed<Gtk::Label>(str::editQuickBarHint());
  hint->set_xalign(0);
  hint->set_wrap(true);
  hint->add_css_class("caption");
  hint->add_css_class("dim-label");
  box->append(*hint);
  for (QuickControl control : all_quick_controls()) {
    auto* check = Gtk::make_managed<Gtk::CheckButton>(quick_control_title(control));
    check->set_active(is_pinned(control));
    check->signal_toggled().connect([this, control, check] { set_pinned(control, check->get_active()); });
    box->append(*check);
  }
  auto* done = Gtk::make_managed<Gtk::Button>(str::done());
  done->add_css_class("suggested-action");
  done->set_tooltip_text(str::done());
  done->set_margin_top(4);
  done->signal_clicked().connect([this] { gtk_stack_set_visible_child_name(GTK_STACK(more_stack_), "more"); });
  box->append(*done);
  return box;
}

bool QuickBar::is_pinned(QuickControl control) const {
  return std::find(pinned_.begin(), pinned_.end(), control) != pinned_.end();
}

void QuickBar::set_pinned(QuickControl control, bool pinned) {
  if (is_pinned(control) == pinned) return;
  std::vector<QuickControl> next;
  for (QuickControl each : all_quick_controls()) {
    if (each == control ? pinned : is_pinned(each)) next.push_back(each);
  }
  pinned_ = std::move(next);
  queue_resize();
  pinned_changed_.emit(saved_controls(pinned_));
}

void QuickBar::update_more() {
  bool any_button = false;
  for (const auto& [control, items] : more_items_) {
    const bool in_more = std::find(shown_.begin(), shown_.end(), control) == shown_.end();
    for (Gtk::Widget* item : items) item->set_visible(in_more);
    if (in_more && !is_panel(control)) any_button = true;
  }
  more_buttons_->set_visible(any_button);
}

