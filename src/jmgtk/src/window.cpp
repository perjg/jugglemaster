#include "window.h"

#include <adwaita.h>
#include <glibmm/main.h>
#include <giomm/menu.h>
#include <glibmm/markup.h>
#include <gtkmm/eventcontrollerkey.h>
#include <gtkmm/eventcontrollermotion.h>
#include <gtkmm/eventcontrollerscroll.h>
#include <gtkmm/gestureclick.h>
#include <gtkmm/image.h>
#include <gtkmm/overlay.h>

#include <algorithm>
#include <cstdio>
#include <iostream>
#include <iterator>
#include <optional>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

#include "about.h"
#include "diagram_strip.h"
#include "info.h"
#include "jm_capi.h"
#include "juggler_view.h"
#include "library.h"
#include "model.h"
#include "quick_bar.h"
#include "sheet.h"
#include "store.h"
#include "strings.h"

namespace {
// How long the name of the pattern just switched to shows, as the apps' PatternTitle
constexpr unsigned int kTitleSeconds = 5;
// How long the shortcuts hint shows, the once it does
constexpr unsigned int kHintSeconds = 8;
// While Randomize runs, the quick bar hides after this long without input (JugglerModel.controlsIdleDelay)
constexpr gint64 kIdleMicroseconds = 4 * G_USEC_PER_SEC;
constexpr unsigned int kIdleCheckMilliseconds = 250;
// Where the overlays sit on the stage, as JugglerStage.swift places them
constexpr int kTopPadding = 12;
constexpr int kBadgeMargin = 10;
constexpr int kBarMargin = 6;
constexpr int kCompactBarMargin = 10;
constexpr int kStripGap = 8;
constexpr int kLeftStripTop = 58;
constexpr int kSideStripTop = 10;
constexpr int kSideStripBottom = 56;
// Below this width the menu covers the juggler instead of sitting beside it.
// GTK on macOS reads text at 72 dpi, where sp would be 0.75 of a pixel.
#ifdef __APPLE__
constexpr const char* kNarrow = "max-width: 640px";
#else
constexpr const char* kNarrow = "max-width: 640sp";
#endif
// The menu's width: a share of the window's, within these (the Mac app's sidebar column)
constexpr int kMenuMinWidth = 280;
constexpr int kMenuMaxWidth = 400;
constexpr double kMenuWidthFraction = 0.33;

// Settings with a few values that the More menu offers as "win.<setting>::<value>"
const char* const kChoiceActions[] = {"mode", "trails"};

bool is_toggle(Command command) {
  return command == Command::pause || command == Command::autoRotate || command == Command::siteswapOverlay ||
         command == Command::fullScreen;
}

// Settings are saved this long after they stop changing (Apple: JugglerModel.speedCommitDelay)
constexpr unsigned int kSaveDelayMilliseconds = 500;

// GTK reads <Primary> as Control everywhere; on the Mac the menu shortcuts use Command
Glib::ustring platform_accel(const char* accel) {
  std::string text = accel;
#ifdef __APPLE__
  const std::string primary = "<Primary>";
  if (const auto at = text.find(primary); at != std::string::npos) text.replace(at, primary.size(), "<Meta>");
#endif
  return text;
}

// The throw being made in the siteswap, and the routine's part under it (SiteswapOverlay.tsx)
constexpr const char* kThrowColor = "#ff4444";
constexpr const char* kPartAlpha = "22%";

struct Span {
  int start = 0;
  int stop = 0;
  bool contains(int at) const { return start <= at && at < stop; }
};

// A row of the siteswap as Pango markup: cut where a throw or the part starts or stops, the throws in red and the
// part on a faint red ground, after the juggler's letter in their colour for a row per juggler
std::string row_markup(const std::string& site, const std::vector<Span>& throws, std::optional<Span> part,
                       std::optional<std::pair<int, int>> juggler) {
  const int length = static_cast<int>(site.size());
  std::set<int> cuts = {0, length};
  std::vector<Span> spans = throws;
  if (part) spans.push_back(*part);
  for (const Span& span : spans) {
    cuts.insert(std::clamp(span.start, 0, length));
    cuts.insert(std::clamp(span.stop, 0, length));
  }
  std::string markup;
  if (juggler) {
    char color[8];
    std::snprintf(color, sizeof color, "#%06x", static_cast<unsigned>(juggler->second) & 0xffffffu);
    markup += std::string("<span foreground=\"") + color + "\" weight=\"bold\">" +
              std::string(1, static_cast<char>('A' + juggler->first)) + " </span>";
  }
  for (auto it = cuts.begin(); std::next(it) != cuts.end(); ++it) {
    const int start = *it;
    const std::string text = Glib::Markup::escape_text(site.substr(start, *std::next(it) - start));
    const bool thrown = std::any_of(throws.begin(), throws.end(), [start](const Span& t) { return t.contains(start); });
    const bool in_part = part && part->contains(start);
    if (!thrown && !in_part) {
      markup += text;
      continue;
    }
    markup += "<span";
    if (thrown) markup += std::string(" foreground=\"") + kThrowColor + "\"";
    if (in_part) markup += std::string(" background=\"") + kThrowColor + "\" bgalpha=\"" + kPartAlpha + "\"";
    markup += ">" + text + "</span>";
  }
  return markup;
}
}  // namespace

Window::Window(const Glib::RefPtr<Gtk::Application>& app, Store& store, const std::string& query)
    : app_(app), store_(store), model_(std::make_unique<Model>(query)) {
  std::string load_error;
  if (auto library = Library::load(Library::folder(), load_error)) model_->set_library(std::move(library));
  else std::cerr << "jmgtk: the pattern library did not load: " << load_error << "\n";
  model_->restore_recent(store_.recent_patterns(), store_.recent_siteswaps());
  model_->set_generator_options(store_.generator());

  GtkWidget* window = adw_application_window_new(app->gobj());
  window_ = Glib::wrap(GTK_APPLICATION_WINDOW(window));
  window_->set_title("JuggleMaster");
  window_->property_is_active().signal_changed().connect(sigc::mem_fun(*this, &Window::update_inhibition));
  window_->set_default_size(960, 680);
  // the breakpoint leaves the content no minimum size of its own: room for the quick bar and a juggler
  window_->set_size_request(480, 360);

  view_ = Gtk::make_managed<JugglerView>(*model_);
  auto* stage = Gtk::make_managed<Gtk::Overlay>();
  stage->set_child(*view_);

  // Along the top: the siteswap, and under it the name of a pattern just switched to
  siteswap_ = Gtk::make_managed<Gtk::Label>();
  siteswap_->add_css_class("jm-overlay");
  siteswap_->add_css_class("jm-siteswap");
  siteswap_->set_xalign(0);
  // a long row wraps at its spaces rather than running off the stage (as the Mac's text rows)
  siteswap_->set_wrap(true);
  siteswap_->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  siteswap_->set_visible(false);
  title_label_ = Gtk::make_managed<Gtk::Label>();
  title_label_->add_css_class("jm-overlay");
  title_label_->add_css_class("jm-title");
  title_label_->set_ellipsize(Pango::EllipsizeMode::END);
  title_revealer_ = Gtk::make_managed<Gtk::Revealer>();
  title_revealer_->set_transition_type(Gtk::RevealerTransitionType::CROSSFADE);
  title_revealer_->set_transition_duration(1000);
  title_revealer_->set_child(*title_label_);
  title_revealer_->set_visible(false);
  title_revealer_->property_child_revealed().signal_changed().connect([this] {
    if (!title_revealer_->get_child_revealed()) title_revealer_->set_visible(false);
  });
  top_ = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 6);
  top_->set_halign(Gtk::Align::CENTER);
  top_->set_valign(Gtk::Align::START);
  top_->set_margin_top(kTopPadding);
  top_->set_margin_start(kBadgeMargin);
  top_->set_margin_end(kBadgeMargin);
  top_->set_can_target(false);
  siteswap_->set_halign(Gtk::Align::CENTER);
  title_revealer_->set_halign(Gtk::Align::CENTER);
  top_->append(*siteswap_);
  top_->append(*title_revealer_);
  stage->add_overlay(*top_);

  diagram_ = Gtk::make_managed<DiagramStrip>(*model_);
  stage->add_overlay(*Glib::wrap(diagram_->placed()));

  auto* paused = Gtk::make_managed<Gtk::Image>();
  paused->set_from_icon_name("media-playback-pause-symbolic");
  paused->add_css_class("jm-overlay");
  paused->add_css_class("jm-badge");
  paused->set_halign(Gtk::Align::START);
  paused->set_valign(Gtk::Align::START);
  paused->set_margin(kBadgeMargin);
  paused->set_can_target(false);
  paused->set_visible(false);
  paused_ = paused;
  stage->add_overlay(*paused_);

  // Along the bottom: the quick bar, with the shortcuts hint above it the first time
  bar_ = Gtk::make_managed<QuickBar>(*model_, pinned_controls(store_.pinned(), store_.pinned_known()));
  bar_->signal_settings().connect([this] { open_menu(Menu::Field::settings); });
  bar_->signal_pinned_changed().connect([this](const std::string& pinned) {
    store_.save_pinned(pinned, saved_controls(all_quick_controls()));
  });
  bar_->set_halign(Gtk::Align::CENTER);
  bar_->signal_input().connect(sigc::mem_fun(*this, &Window::note_input));
  auto* hint = Gtk::make_managed<Gtk::Label>(str::helpHint());
  hint->add_css_class("jm-overlay");
  hint->add_css_class("jm-hint");
  hint_ = Gtk::make_managed<Gtk::Revealer>();
  hint_->set_transition_type(Gtk::RevealerTransitionType::CROSSFADE);
  hint_->set_transition_duration(600);
  hint_->set_child(*hint);
  hint_->set_halign(Gtk::Align::CENTER);
  hint_->set_can_target(false);
  hint_->set_visible(false);
  hint_->property_child_revealed().signal_changed().connect([this] {
    if (!hint_->get_child_revealed()) hint_->set_visible(false);
  });
  // While paused, however it was paused: play on, or step to the next throw or frame (web: QuickBar.tsx)
  auto* paused_strip = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 2);
  paused_strip->add_css_class("jm-quick-bar");
  paused_strip->add_css_class("jm-paused-strip");
  paused_strip->set_halign(Gtk::Align::CENTER);
  auto* paused_label = Gtk::make_managed<Gtk::Label>(str::paused());
  paused_label->add_css_class("dim-label");
  paused_strip->append(*paused_label);
  const std::tuple<Command, const char*, const char*> steps[] = {
      {Command::pause, "media-playback-start-symbolic", str::play()},
      {Command::nextThrow, "media-skip-forward-symbolic", str::nextThrow()},
      {Command::nextFrame, "go-last-symbolic", str::nextFrame()}};
  for (const auto& [command, icon, label] : steps) {
    auto* content = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
    content->append(*Gtk::make_managed<Gtk::Image>(Glib::ustring(icon)));
    content->append(*Gtk::make_managed<Gtk::Label>(label));
    auto* button = Gtk::make_managed<Gtk::Button>();
    button->set_child(*content);
    button->add_css_class("flat");
    button->set_action_name(command_action(command));
    button->set_tooltip_text(std::string(label) + " (" + command_key_label(command) + ")");
    paused_strip->append(*button);
  }
  paused_strip->set_visible(false);
  paused_strip_ = paused_strip;

  bottom_ = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
  bottom_->add_css_class("jm-fades");
  bottom_->set_halign(Gtk::Align::CENTER);
  bottom_->set_valign(Gtk::Align::END);
  bottom_->set_margin(kBarMargin);
  bottom_->append(*hint_);
  bottom_->append(*paused_strip);
  bottom_->append(*bar_);
  stage->add_overlay(*bottom_);

  // Pointer input anywhere on the stage, zooming too, shows the quick bar again
  auto motion = Gtk::EventControllerMotion::create();
  motion->signal_motion().connect([this](double, double) { note_input(); });
  stage->add_controller(motion);
  auto press = Gtk::GestureClick::create();
  press->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
  press->signal_pressed().connect([this](int, double, double) { note_input(); });
  stage->add_controller(press);
  auto scroll = Gtk::EventControllerScroll::create();
  scroll->set_flags(Gtk::EventControllerScroll::Flags::BOTH_AXES);
  scroll->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
  scroll->signal_scroll().connect(
      [this](double, double) {
        note_input();
        return false;
      },
      false);
  stage->add_controller(scroll);

  GtkWidget* header = adw_header_bar_new();
  GtkWidget* sidebar_button = gtk_toggle_button_new();
  gtk_button_set_icon_name(GTK_BUTTON(sidebar_button), "jm-sidebar-symbolic");
  gtk_widget_set_tooltip_text(sidebar_button, str::menu());
  gtk_accessible_update_property(GTK_ACCESSIBLE(sidebar_button), GTK_ACCESSIBLE_PROPERTY_LABEL, str::menu(), -1);
  adw_header_bar_pack_start(ADW_HEADER_BAR(header), sidebar_button);

  // the Mac menu bar's app items: the shortcuts and About
  auto menu = Gio::Menu::create();
  menu->append(command_info(Command::help).title(), command_action(Command::help));
  menu->append(str::aboutApp(), "win.about");
  GtkWidget* menu_button = gtk_menu_button_new();
  gtk_menu_button_set_icon_name(GTK_MENU_BUTTON(menu_button), "open-menu-symbolic");
  gtk_menu_button_set_menu_model(GTK_MENU_BUTTON(menu_button), G_MENU_MODEL(menu->gobj()));
  gtk_menu_button_set_primary(GTK_MENU_BUTTON(menu_button), TRUE);
  gtk_widget_set_tooltip_text(menu_button, str::mainMenu());
  gtk_accessible_update_property(GTK_ACCESSIBLE(menu_button), GTK_ACCESSIBLE_PROPERTY_LABEL, str::mainMenu(), -1);
  adw_header_bar_pack_end(ADW_HEADER_BAR(header), menu_button);

  GtkWidget* toolbar_view = adw_toolbar_view_new();
  adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(toolbar_view), header);
  adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(toolbar_view), stage->Gtk::Widget::gobj());

  menu_ = std::make_unique<Menu>(*model_, store_);
  menu_->signal_chosen().connect([this] {
    if (adw_overlay_split_view_get_collapsed(ADW_OVERLAY_SPLIT_VIEW(split_))) {
      adw_overlay_split_view_set_show_sidebar(ADW_OVERLAY_SPLIT_VIEW(split_), FALSE);
    }
  });
  split_ = adw_overlay_split_view_new();
  adw_overlay_split_view_set_sidebar(ADW_OVERLAY_SPLIT_VIEW(split_), menu_->widget());
  adw_overlay_split_view_set_content(ADW_OVERLAY_SPLIT_VIEW(split_), toolbar_view);
  adw_overlay_split_view_set_min_sidebar_width(ADW_OVERLAY_SPLIT_VIEW(split_), kMenuMinWidth);
  adw_overlay_split_view_set_max_sidebar_width(ADW_OVERLAY_SPLIT_VIEW(split_), kMenuMaxWidth);
  adw_overlay_split_view_set_sidebar_width_fraction(ADW_OVERLAY_SPLIT_VIEW(split_), kMenuWidthFraction);
  g_object_bind_property(split_, "show-sidebar", sidebar_button, "active",
                         static_cast<GBindingFlags>(G_BINDING_BIDIRECTIONAL | G_BINDING_SYNC_CREATE));
  menu_->signal_close().connect([this] { adw_overlay_split_view_set_show_sidebar(ADW_OVERLAY_SPLIT_VIEW(split_), FALSE); });
  // the menu shows beside the juggler, and is out of the way while it would cover it (Apple: CompactRootView)
  g_signal_connect(split_, "notify::collapsed", G_CALLBACK(+[](GObject*, GParamSpec*, gpointer self) {
                     static_cast<Window*>(self)->set_compact();
                   }),
                   this);
  GtkWidget* toasts = adw_toast_overlay_new();
  adw_toast_overlay_set_child(ADW_TOAST_OVERLAY(toasts), split_);
  adw_application_window_set_content(ADW_APPLICATION_WINDOW(window), toasts);

  AdwBreakpoint* narrow = adw_breakpoint_new(adw_breakpoint_condition_parse(kNarrow));
  GValue collapsed = G_VALUE_INIT;
  g_value_init(&collapsed, G_TYPE_BOOLEAN);
  g_value_set_boolean(&collapsed, TRUE);
  adw_breakpoint_add_setter(narrow, G_OBJECT(split_), "collapsed", &collapsed);
  g_value_unset(&collapsed);
  adw_application_window_add_breakpoint(ADW_APPLICATION_WINDOW(window), narrow);

  add_actions(app);
  add_key_shortcuts();
  model_->signal_changed().connect(sigc::mem_fun(*this, &Window::sync));
  model_->signal_title().connect(sigc::mem_fun(*this, &Window::show_title));
  window_->property_fullscreened().signal_changed().connect(sigc::mem_fun(*this, &Window::sync));
  stage->add_tick_callback([this](const Glib::RefPtr<Gdk::FrameClock>&) {
    update_siteswap();
    place_diagram();
    return true;
  });
  sync();
  show_hint_once();
}

Window::~Window() {
  if (idle_inhibitor_) gtk_application_uninhibit(app_->gobj(), idle_inhibitor_);
  if (save_timer_.connected()) {
    save_timer_.disconnect();
    save();
  }
  title_timer_.disconnect();
  hint_timer_.disconnect();
  idle_timer_.disconnect();
}

// MARK: Actions

void Window::add_actions(const Glib::RefPtr<Gtk::Application>& app) {
  for (const auto& info : all_commands()) {
    const Command command = info.command;
    auto action = is_toggle(command) ? Gio::SimpleAction::create_bool(info.id, false)
                                     : Gio::SimpleAction::create(info.id);
    action->signal_activate().connect([this, command](const Glib::VariantBase&) { run(command); });
    window_->add_action(action);
    actions_[info.id] = action;
    if (!info.accels.empty()) {
      std::vector<Glib::ustring> accels;
      for (const char* accel : info.accels) accels.push_back(platform_accel(accel));
      app->set_accels_for_action(command_action(command), accels);
    }
  }

  for (const char* setting : kChoiceActions) {
    auto action = Gio::SimpleAction::create_radio_string(setting, model_->choice(setting));
    action->signal_activate().connect([this, key = std::string(setting)](const Glib::VariantBase& value) {
      model_->set_choice(key, Glib::VariantBase::cast_dynamic<Glib::Variant<Glib::ustring>>(value).get());
    });
    window_->add_action(action);
    actions_[setting] = action;
  }
  app->set_accels_for_action("win.mode::2d", {platform_accel("<Primary>2")});
  app->set_accels_for_action("win.mode::3d", {platform_accel("<Primary>3")});

  auto about = Gio::SimpleAction::create("about");
  about->signal_activate().connect([this](const Glib::VariantBase&) { show_about(GTK_WIDGET(window_->gobj())); });
  window_->add_action(about);
  actions_["about"] = about;
}

void Window::run(Command command) {
  // a sheet opens over the juggler only, not over another sheet
  if ((command == Command::info || command == Command::share || command == Command::help) && dialog_shown()) return;
  note_input();
  Model& model = *model_;
  switch (command) {
    case Command::pause: model.toggle_pause(); break;
    case Command::nextThrow: model.play_to_next_throw(); break;
    case Command::nextFrame: model.next_frame(); break;
    case Command::slower: model.step_speed(-1); break;
    case Command::faster: model.step_speed(1); break;
    case Command::baseSpeed: model.set_speed_multiple(1); break;
    case Command::nextObject: model.next_object(); break;
    case Command::camera1:
    case Command::camera2:
    case Command::camera3:
    case Command::camera4:
    case Command::camera5:
    case Command::camera6:
      model.set_camera_preset(camera_presets()[static_cast<int>(command) - static_cast<int>(Command::camera1)]);
      break;
    case Command::zoomIn: model.zoom_in(); break;
    case Command::zoomOut: model.zoom_out(); break;
    case Command::zoomReset: model.reset_zoom(); break;
    case Command::autoRotate: model.toggle_rotate(); break;
    case Command::cameraMotion: model.cycle("camera"); break;
    case Command::follow: model.cycle_follow(); break;
    case Command::siteswapOverlay: model.set_flag("showSiteswap", !model.flag("showSiteswap")); break;
    case Command::fullScreen:
      if (window_->is_fullscreen()) window_->unfullscreen();
      else window_->fullscreen();
      break;
    case Command::help: show_help(); break;
    case Command::patternBrowser: open_menu(Menu::Field::search); break;
    case Command::siteswapEntry: open_menu(Menu::Field::siteswap); break;
    case Command::previousPattern: model.step_pattern(-1); break;
    case Command::nextPattern: model.step_pattern(1); break;
    case Command::previousCategory: model.step_category(-1); break;
    case Command::nextCategory: model.step_category(1); break;
    case Command::randomize: model.randomize_now(); break;
    case Command::info: show_pattern_info(GTK_WIDGET(window_->gobj()), model); break;
    case Command::share: show_pattern_sheet(GTK_WIDGET(window_->gobj()), model); break;
    case Command::nextDiagram: model.cycle("diagram"); break;
    default: break;
  }
}

void Window::sync() {
  const auto set = [this](const char* name, const Glib::VariantBase& state) {
    actions_[name]->set_state(state);
  };
  set("pause", Glib::Variant<bool>::create(model_->is_paused()));
  set("autoRotate", Glib::Variant<bool>::create(model_->choice("camera") == "rotate"));
  set("siteswapOverlay", Glib::Variant<bool>::create(model_->flag("showSiteswap")));
  set("fullScreen", Glib::Variant<bool>::create(window_->is_fullscreen()));
  for (const char* setting : kChoiceActions) set(setting, Glib::Variant<Glib::ustring>::create(model_->choice(setting)));
  const bool has_library = model_->library() != nullptr;
  for (const char* name : {"previousCategory", "nextCategory", "randomize"}) actions_[name]->set_enabled(has_library);
  for (const char* name : {"previousPattern", "nextPattern"}) actions_[name]->set_enabled(model_->can_step_pattern());
  actions_["zoomIn"]->set_enabled(model_->can_zoom_in());
  actions_["zoomOut"]->set_enabled(model_->can_zoom_out());
  actions_["follow"]->set_enabled(model_->follow_choices().size() > 1);

  update_inhibition();
  paused_->set_visible(model_->is_paused());
  paused_strip_->set_visible(model_->is_paused());
  bar_->sync();
  menu_->sync();
  diagram_->sync();
  if (model_->is_randomizing() != was_randomizing_) {
    was_randomizing_ = model_->is_randomizing();
    watch_for_idle();
  }
  save_soon();
}

void Window::save_soon() {
  save_timer_.disconnect();
  save_timer_ = Glib::signal_timeout().connect(
      [this] {
        save();
        return false;
      },
      kSaveDelayMilliseconds);
}

void Window::save() {
  store_.save_state(model_->query());
  store_.save_recent(model_->recent_patterns_json(), model_->recent_siteswaps_json());
  store_.save_generator(model_->generator_options_json());
}

// MARK: Links

void Window::load(const std::string& query) { model_->load(query); }

// MARK: Keys

void Window::add_key_shortcuts() {
  // Before the focused widget, as the Mac app's key monitor: the keys work wherever the focus is
  auto keys = Gtk::EventControllerKey::create();
  keys->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
  keys->signal_key_pressed().connect(
      [this](guint keyval, guint, Gdk::ModifierType state) { return on_key_pressed(keyval, state); }, false);
  window_->add_controller(keys);

  // The juggler takes the focus at the start and when it is clicked, so no control in the menu has it
  view_->set_focusable(true);
  auto click = Gtk::GestureClick::create();
  click->set_button(0);
  click->signal_pressed().connect([this](int, double, double) { view_->grab_focus(); });
  view_->add_controller(click);
  window_->signal_map().connect([this] { view_->grab_focus(); });
}

bool Window::on_key_pressed(guint keyval, Gdk::ModifierType state) {
  using M = Gdk::ModifierType;
  if ((state & (M::CONTROL_MASK | M::ALT_MASK | M::SUPER_MASK | M::META_MASK)) != M{}) return false;
  // Text being typed and an open dialog keep their keys (Apple: KeyCommandMonitor, AppPanels.isShowingSheet)
  if (dialog_shown()) return false;
  Gtk::Widget* focus = window_->get_focus();
  if (focus && GTK_IS_EDITABLE(focus->gobj())) return false;
  note_input();
  const gunichar character = gdk_keyval_to_unicode(keyval);
  // a control in the menu or in a popover uses Space itself, as a switch, button or row does
  if (character == ' ' && focus &&
      (gtk_widget_is_ancestor(focus->gobj(), menu_->widget()) || gtk_widget_get_ancestor(focus->gobj(), GTK_TYPE_POPOVER))) {
    return false;
  }
  const auto command = command_for_key(character);
  if (!command) return false;
  // a command's key is used even while it can do nothing, as on the Mac
  const auto& action = actions_[command_info(*command).id];
  if (action->get_enabled()) action->activate();
  return true;
}

bool Window::dialog_shown() const {
  return adw_application_window_get_visible_dialog(ADW_APPLICATION_WINDOW(window_->gobj())) != nullptr;
}

// MARK: Help

void Window::show_help() {
  AdwDialog* dialog = adw_shortcuts_dialog_new();
  adw_dialog_set_title(dialog, command_info(Command::help).title());
  for (CommandGroup group : command_groups()) {
    AdwShortcutsSection* section = adw_shortcuts_section_new(command_group_title(group));
    for (const auto& info : all_commands()) {
      if (info.group != group || info.keys.empty()) continue;
      // the key shown for it, as HelpView's
      const char* key = gdk_keyval_name(gdk_unicode_to_keyval(info.keys[0]));
      adw_shortcuts_section_add(section, adw_shortcuts_item_new(info.title(), key));
    }
    adw_shortcuts_dialog_add(ADW_SHORTCUTS_DIALOG(dialog), section);
  }
  adw_dialog_present(dialog, GTK_WIDGET(window_->gobj()));
}

// MARK: Patterns

void Window::set_compact() {
  auto* split = ADW_OVERLAY_SPLIT_VIEW(split_);
  const bool compact = adw_overlay_split_view_get_collapsed(split);
  if (compact) wide_sidebar_ = adw_overlay_split_view_get_show_sidebar(split);
  adw_overlay_split_view_set_show_sidebar(split, compact ? FALSE : wide_sidebar_);
  menu_->set_compact(compact);
  bottom_->set_margin_bottom(compact ? kCompactBarMargin : kBarMargin);
}

void Window::open_menu(Menu::Field field) {
  adw_overlay_split_view_set_show_sidebar(ADW_OVERLAY_SPLIT_VIEW(split_), TRUE);
  menu_->focus(field);
}

void Window::show_title(const std::string& title) {
  title_timer_.disconnect();
  if (title.empty()) {
    title_revealer_->set_reveal_child(false);
    return;
  }
  title_label_->set_text(title);
  title_revealer_->set_visible(true);
  title_revealer_->set_reveal_child(true);
  title_timer_ = Glib::signal_timeout().connect_seconds(
      [this] {
        title_revealer_->set_reveal_child(false);
        return false;
      },
      kTitleSeconds);
}

// MARK: Stage

void Window::place_diagram() {
  // a strip down a side starts below the siteswap and title, and on the left below the paused badge
  int top_height = 0;
  if (siteswap_->get_visible() || title_revealer_->get_visible()) top_height = top_->get_height();
  const int below_top = kTopPadding + top_height + kStripGap;
  const bool left = model_->choice("diagramSide") == "left";
  diagram_->place(std::max(below_top, left ? kLeftStripTop : kSideStripTop),
                  bottom_->get_margin_bottom() + bottom_->get_height() + kStripGap, kSideStripBottom);
}

void Window::show_hint_once() {
  if (store_.help_hint_seen()) return;
  store_.save_help_hint_seen();
  hint_->set_visible(true);
  hint_->set_reveal_child(true);
  hint_timer_ = Glib::signal_timeout().connect_seconds(
      [this] {
        hint_->set_reveal_child(false);
        return false;
      },
      kHintSeconds);
}

void Window::note_input() {
  last_input_ = g_get_monotonic_time();
  if (controls_hidden_) set_controls_hidden(false);
}

void Window::update_inhibition() {
  bool awake = window_->is_active() && model_->is_randomizing() && !model_->is_paused();
  if (awake && !idle_inhibitor_) {
    idle_inhibitor_ = gtk_application_inhibit(app_->gobj(), GTK_WINDOW(window_->gobj()),
                                               GTK_APPLICATION_INHIBIT_IDLE, str::randomize());
  } else if (!awake && idle_inhibitor_) {
    gtk_application_uninhibit(app_->gobj(), idle_inhibitor_);
    idle_inhibitor_ = 0;
  }
}

void Window::watch_for_idle() {
  idle_timer_.disconnect();
  set_controls_hidden(false);
  if (!model_->is_randomizing()) return;
  last_input_ = g_get_monotonic_time();
  idle_timer_ = Glib::signal_timeout().connect(
      [this] {
        if (!controls_hidden_ && g_get_monotonic_time() - last_input_ >= kIdleMicroseconds) {
          set_controls_hidden(true);
        }
        return true;
      },
      kIdleCheckMilliseconds);
}

void Window::set_controls_hidden(bool hidden) {
  controls_hidden_ = hidden;
  if (hidden) bottom_->add_css_class("jm-hidden");
  else bottom_->remove_css_class("jm-hidden");
  bottom_->set_can_target(!hidden);
}

// MARK: Siteswap

Window::ShownSite& Window::shown_site(const std::string& site) {
  const std::string key = std::to_string(jm_get_engine()) + "|" + site;
  auto found = shown_sites_.find(key);
  if (found == shown_sites_.end()) {
    if (shown_sites_.size() > 32) shown_sites_.clear();
    found = shown_sites_.emplace(key, ShownSite{jm_shown_site(site.c_str()), {}}).first;
  }
  return found->second;
}

std::pair<int, int> Window::shown_span(const std::string& site, int start, int stop) {
  ShownSite& shown = shown_site(site);
  const auto position = [&](int pos) {
    const auto known = shown.positions.find(pos);
    if (known != shown.positions.end()) return known->second;
    const int mapped = jm_shown_site_pos(site.c_str(), pos);
    shown.positions[pos] = mapped;
    return mapped;
  };
  const int length = static_cast<int>(shown.text.size());
  const int from = std::clamp(position(start), 0, length);
  return {from, std::clamp(position(stop), from, length)};
}

// The siteswap with the throw being made (in a routine, each juggler's throw in the part being juggled), or a row
// per juggler for passing patterns written per juggler (Apple: Engine.siteRows)
std::string Window::siteswap_markup() {
  const auto span = [this](const std::string& site, int start, int stop) {
    const auto [from, to] = shown_span(site, start, stop);
    return Span{from, to};
  };
  const int rows = model_->is_started() ? jm_get_site_rows() : 0;
  if (rows > 1) {
    if (std::string(jm_get_row_site(0)).empty()) return "";
    std::string markup;
    for (int row = 0; row < rows; ++row) {
      const std::string site = jm_get_row_site(row);
      const std::string text = shown_site(site).text;
      if (row > 0) markup += "\n";
      markup += row_markup(text, {span(site, jm_get_row_sitepos_start(row), jm_get_row_sitepos_stop(row))},
                           std::nullopt, std::make_pair(row, jm_get_juggler_color(row)));
    }
    return markup;
  }
  const std::string site = model_->is_started() ? jm_get_site() : "";
  if (site.empty()) return "";
  const std::string text = shown_site(site).text;
  const int part_start = jm_get_part_start();
  const int part_stop = jm_get_part_stop();
  if (part_stop <= part_start) {
    return row_markup(text, {span(site, jm_get_sitepos_start(), jm_get_sitepos_stop())}, std::nullopt, std::nullopt);
  }
  // each juggler's throw in the part, or the part itself where there are none
  std::vector<Span> throws;
  for (int juggler = 0; juggler < jm_get_juggler_count(); ++juggler) {
    const int start = jm_get_part_throw_start(juggler);
    const int stop = jm_get_part_throw_stop(juggler);
    if (stop > start) throws.push_back(span(site, start, stop));
  }
  if (throws.empty()) return row_markup(text, {span(site, part_start, part_stop)}, std::nullopt, std::nullopt);
  return row_markup(text, throws, span(site, part_start, part_stop), std::nullopt);
}

void Window::update_siteswap() {
  const std::string markup = model_->flag("showSiteswap") ? siteswap_markup() : "";
  siteswap_->set_visible(!markup.empty());
  if (!markup.empty() && markup != siteswap_markup_) {
    siteswap_markup_ = markup;
    siteswap_->set_markup(markup);
  }
}
