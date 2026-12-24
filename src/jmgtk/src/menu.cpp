#include "menu.h"

#include <adwaita.h>
#include <glibmm/main.h>
#include <glibmm/markup.h>
#include <sigc++/adaptors/track_obj.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <utility>

#include "about.h"
#include "commands.h"
#include "dialog.h"
#include "generator_section.h"
#include "jm_capi.h"
#include "library.h"
#include "model.h"
#include "signals.h"
#include "strings.h"

namespace {
// A search shows at most this many patterns, as the Mac app's does
constexpr int kMaxSearchResults = 50;
// The speed slider's range and step, as multiples of the default speed (Apple: SpeedMultiple.sliderRange)
constexpr double kSpeedMin = 0.05;
constexpr double kSpeedMax = 3.3;
constexpr double kSpeedStep = 0.05;

constexpr const char* kSiteswapTab = "siteswap";
constexpr const char* kPatternTab = "pattern";
constexpr const char* kSettingsTab = "settings";
constexpr const char* kAboutTab = "about";

std::string trimmed(const std::string& text) {
  const auto first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) return "";
  return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

GtkWidget* group(const char* title = nullptr) {
  GtkWidget* group = adw_preferences_group_new();
  if (title) adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(group), title);
  return group;
}

GtkWidget* action_row(const std::string& title, const std::string& subtitle) {
  GtkWidget* row = adw_action_row_new();
  adw_preferences_row_set_use_markup(ADW_PREFERENCES_ROW(row), FALSE);
  adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), title.c_str());
  if (!subtitle.empty()) adw_action_row_set_subtitle(ADW_ACTION_ROW(row), subtitle.c_str());
  gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), TRUE);
  return row;
}

// "1.6 m", the number in the user's locale (the C library's numbers stay in the C locale for the engines)
std::string metres(double value) {
  std::ostringstream text;
  try {
    text.imbue(std::locale(""));
  } catch (const std::runtime_error&) {
  }
  text << std::fixed << std::setprecision(1) << value << " m";
  return text.str();
}

GtkWidget* dim_label(const char* text) {
  GtkWidget* label = gtk_label_new(text);
  gtk_widget_add_css_class(label, "caption");
  gtk_widget_add_css_class(label, "dim-label");
  return label;
}

GtkWidget* icon_button(const char* icon, const char* tooltip) {
  GtkWidget* button = gtk_button_new_from_icon_name(icon);
  gtk_widget_add_css_class(button, "flat");
  gtk_widget_set_valign(button, GTK_ALIGN_CENTER);
  gtk_widget_set_tooltip_text(button, tooltip);
  gtk_accessible_update_property(GTK_ACCESSIBLE(button), GTK_ACCESSIBLE_PROPERTY_LABEL, tooltip, -1);
  return button;
}

// A button stepping through categories or patterns by running the command
GtkWidget* step_button(const char* icon, Command command) {
  GtkWidget* button = icon_button(icon, command_info(command).title());
  gtk_actionable_set_action_name(GTK_ACTIONABLE(button), command_action(command).c_str());
  return button;
}

// A Recent row's star and remove buttons and its context menu with the same (Apple: RecentRow). Each runs once
// its click is over, as it rebuilds Recent and so the row it is in.
void add_recent_actions(GtkWidget* row, const sigc::trackable& owner, bool favorite, Callback toggle_favorite,
                        Callback remove) {
  const auto later = [&owner](Callback callback) {
    return [callback = std::move(callback), &owner] {
      Glib::signal_idle().connect_once(sigc::track_obj(callback, owner));
    };
  };
  toggle_favorite = later(std::move(toggle_favorite));
  remove = later(std::move(remove));
  const char* favorite_title = favorite ? str::unfavorite() : str::favorite();

  GtkWidget* star = icon_button(favorite ? "jm-star-symbolic" : "jm-star-outline-symbolic", favorite_title);
  gtk_widget_add_css_class(star, favorite ? "warning" : "dim-label");
  on(star, "clicked", toggle_favorite);
  adw_action_row_add_suffix(ADW_ACTION_ROW(row), star);
  GtkWidget* close = icon_button("window-close-symbolic", str::remove());
  gtk_widget_add_css_class(close, "dim-label");
  on(close, "clicked", remove);
  adw_action_row_add_suffix(ADW_ACTION_ROW(row), close);

  GSimpleActionGroup* actions = g_simple_action_group_new();
  const std::pair<const char*, Callback> runs[] = {{"favorite", toggle_favorite}, {"remove", remove}};
  for (const auto& [name, run] : runs) {
    GSimpleAction* action = g_simple_action_new(name, nullptr);
    g_signal_connect_data(
        action, "activate",
        G_CALLBACK(+[](GSimpleAction*, GVariant*, gpointer data) { (*static_cast<Callback*>(data))(); }),
        new Callback(run), [](gpointer data, GClosure*) { delete static_cast<Callback*>(data); }, G_CONNECT_DEFAULT);
    g_action_map_add_action(G_ACTION_MAP(actions), G_ACTION(action));
    g_object_unref(action);
  }
  gtk_widget_insert_action_group(row, "recent", G_ACTION_GROUP(actions));
  g_object_unref(actions);
  GMenu* menu = g_menu_new();
  g_menu_append(menu, favorite_title, "recent.favorite");
  g_menu_append(menu, str::remove(), "recent.remove");
  GtkWidget* popover = gtk_popover_menu_new_from_model(G_MENU_MODEL(menu));
  g_object_unref(menu);
  gtk_popover_set_has_arrow(GTK_POPOVER(popover), FALSE);
  gtk_widget_set_parent(popover, row);
  g_signal_connect(row, "destroy", G_CALLBACK(+[](GtkWidget*, gpointer popover) {
                     gtk_widget_unparent(GTK_WIDGET(popover));
                   }),
                   popover);
  GtkGesture* click = gtk_gesture_click_new();
  gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(click), GDK_BUTTON_SECONDARY);
  g_signal_connect(click, "pressed", G_CALLBACK(+[](GtkGestureClick*, int, double x, double y, gpointer popover) {
                     GdkRectangle at;
                     at.x = static_cast<int>(x);
                     at.y = static_cast<int>(y);
                     at.width = at.height = 1;
                     gtk_popover_set_pointing_to(GTK_POPOVER(popover), &at);
                     gtk_popover_popup(GTK_POPOVER(popover));
                   }),
                   popover);
  gtk_widget_add_controller(row, GTK_EVENT_CONTROLLER(click));
}

// A row's check, shown and told to assistive technology while it is the one juggled
void show_check(GtkWidget* check, bool shown) {
  gtk_widget_set_opacity(check, shown ? 1 : 0);
  GtkWidget* row = gtk_widget_get_ancestor(check, GTK_TYPE_LIST_BOX_ROW);
  if (row) gtk_accessible_update_state(GTK_ACCESSIBLE(row), GTK_ACCESSIBLE_STATE_SELECTED, shown, -1);
}

// A row with a value beside its switch (Apple: a Toggle labelled with LabeledContent)
struct SwitchRow {
  GtkWidget* row;
  GtkWidget* value;
  GtkWidget* toggle;
};

SwitchRow switch_row(const char* title) {
  GtkWidget* row = adw_action_row_new();
  adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), title);
  GtkWidget* value = dim_label("");
  gtk_widget_remove_css_class(value, "caption");
  GtkWidget* toggle = gtk_switch_new();
  gtk_widget_set_valign(toggle, GTK_ALIGN_CENTER);
  adw_action_row_add_suffix(ADW_ACTION_ROW(row), value);
  adw_action_row_add_suffix(ADW_ACTION_ROW(row), toggle);
  adw_action_row_set_activatable_widget(ADW_ACTION_ROW(row), toggle);
  return {row, value, toggle};
}

// The engine's name for JM and JS
GtkWidget* badge(const char* text) {
  GtkWidget* label = gtk_label_new(text);
  gtk_widget_add_css_class(label, "jm-tag");
  gtk_widget_set_valign(label, GTK_ALIGN_CENTER);
  return label;
}
}  // namespace

Menu::Menu(Model& model, Store& store)
    : model_(model), generator_(std::make_unique<GeneratorSection>(model, store)) {
  generator_->signal_chosen().connect([this] { chosen_.emit(); });

  stack_ = adw_view_stack_new();
  adw_view_stack_add_named(ADW_VIEW_STACK(stack_), siteswap_page(), kSiteswapTab);
  adw_view_stack_add_named(ADW_VIEW_STACK(stack_), pattern_page(), kPatternTab);
  adw_view_stack_add_named(ADW_VIEW_STACK(stack_), settings_page(), kSettingsTab);
  adw_view_stack_add_named(ADW_VIEW_STACK(stack_), about_page(), kAboutTab);

  // The tabs: Siteswap and Pattern by name, Settings and About by icon
  GtkWidget* tabs = adw_toggle_group_new();
  gtk_accessible_update_property(GTK_ACCESSIBLE(tabs), GTK_ACCESSIBLE_PROPERTY_LABEL, str::menu(), -1);
  const struct {
    const char* name;
    const char* label;
    const char* icon;
  } toggles[] = {
      {kSiteswapTab, str::siteswap(), nullptr},
      {kPatternTab, str::pattern(), nullptr},
      {kSettingsTab, str::settings(), "emblem-system-symbolic"},
      {kAboutTab, str::about(), "info-outline-symbolic"},
  };
  for (const auto& tab : toggles) {
    AdwToggle* toggle = adw_toggle_new();
    adw_toggle_set_name(toggle, tab.name);
    if (tab.icon) {
      // the label names the tab for assistive technology; a child, shown in its place, draws the icon
      adw_toggle_set_label(toggle, tab.label);
      GtkWidget* image = GTK_WIDGET(g_object_new(GTK_TYPE_IMAGE, "icon-name", tab.icon, "accessible-role",
                                                 GTK_ACCESSIBLE_ROLE_PRESENTATION, nullptr));
      adw_toggle_set_child(toggle, image);
      adw_toggle_set_tooltip(toggle, tab.label);
    } else {
      adw_toggle_set_label(toggle, tab.label);
    }
    adw_toggle_group_add(ADW_TOGGLE_GROUP(tabs), toggle);
  }
  g_object_bind_property(tabs, "active-name", stack_, "visible-child-name",
                         static_cast<GBindingFlags>(G_BINDING_BIDIRECTIONAL | G_BINDING_SYNC_CREATE));
  // a search is over once its tab is left
  on_notify(stack_, "visible-child-name", [this] {
    const char* tab = adw_view_stack_get_visible_child_name(ADW_VIEW_STACK(stack_));
    if (search_ && g_strcmp0(tab, kPatternTab) != 0) gtk_editable_set_text(GTK_EDITABLE(search_), "");
  });
  // it opens on Pattern for a library pattern, else on Siteswap
  adw_view_stack_set_visible_child_name(ADW_VIEW_STACK(stack_), model_.from_library() ? kPatternTab : kSiteswapTab);

  // under the header bar, which leaves the window's title to the stage's
  GtkWidget* header = adw_header_bar_new();
  adw_header_bar_set_show_title(ADW_HEADER_BAR(header), FALSE);
  close_button_ = icon_button("window-close-symbolic", str::close());
  g_signal_connect_swapped(close_button_, "clicked", G_CALLBACK(+[](Menu* menu) { menu->close_.emit(); }), this);
  gtk_widget_set_visible(close_button_, FALSE);
  adw_header_bar_pack_end(ADW_HEADER_BAR(header), close_button_);
  header_ = header;
  gtk_widget_set_margin_start(tabs, 12);
  gtk_widget_set_margin_end(tabs, 12);
  gtk_widget_set_margin_bottom(tabs, 6);
  view_ = adw_toolbar_view_new();
  adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(view_), header);
  adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(view_), tabs);
  adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(view_), stack_);
  sync();
}

Menu::~Menu() = default;

void Menu::set_compact(bool compact) {
  adw_header_bar_set_show_title(ADW_HEADER_BAR(header_), compact);
  adw_header_bar_set_show_start_title_buttons(ADW_HEADER_BAR(header_), !compact);
  adw_header_bar_set_show_end_title_buttons(ADW_HEADER_BAR(header_), !compact);
  gtk_widget_set_visible(close_button_, compact);
  for (GtkWidget* button : step_buttons_) gtk_widget_set_visible(button, !compact);
}

void Menu::focus(Field field) {
  if (field == Field::settings) {
    adw_view_stack_set_visible_child_name(ADW_VIEW_STACK(stack_), kSettingsTab);
    return;
  }
  adw_view_stack_set_visible_child_name(ADW_VIEW_STACK(stack_), field == Field::siteswap ? kSiteswapTab : kPatternTab);
  GtkWidget* target = field == Field::siteswap ? entry_ : search_;
  if (!target) return;
  // the field takes the focus once the sidebar showing it is mapped
  Glib::signal_idle().connect_once(sigc::track_obj([target] { gtk_widget_grab_focus(target); }, *this));
}

void Menu::chose(bool juggled) {
  if (juggled) chosen_.emit();
}

void Menu::sync() {
  updates_.sync();
  generator_->sync();
  update_browse();
  const jmcore::Json* current = model_.current_library_pattern();
  const std::string id = current ? pattern::id(*current) : "";
  for (const auto& [pattern_id, check] : result_checks_) show_check(check, pattern_id == id);
  update_recent();
}

// MARK: Siteswap

static void show_notation(GtkWidget* parent) {
  GtkWidget* grid = gtk_grid_new();
  gtk_grid_set_column_spacing(GTK_GRID(grid), 16);
  gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
  gtk_widget_set_margin_start(grid, 20);
  gtk_widget_set_margin_end(grid, 20);
  gtk_widget_set_margin_top(grid, 12);
  gtk_widget_set_margin_bottom(grid, 20);
  int row = 0;
  for (const auto& [example, meaning] : str::notationRows()) {
    GtkWidget* text = gtk_label_new(meaning);
    gtk_label_set_xalign(GTK_LABEL(text), 0);
    gtk_label_set_wrap(GTK_LABEL(text), TRUE);
    if (example) {
      GtkWidget* code = gtk_label_new(example);
      gtk_widget_add_css_class(code, "monospace");
      gtk_widget_set_halign(code, GTK_ALIGN_START);
      gtk_widget_set_valign(code, GTK_ALIGN_START);
      gtk_grid_attach(GTK_GRID(grid), code, 0, row, 1, 1);
      gtk_widget_set_hexpand(text, TRUE);
      gtk_grid_attach(GTK_GRID(grid), text, 1, row, 1, 1);
    } else {
      gtk_widget_add_css_class(text, "heading");
      if (row) gtk_widget_set_margin_top(text, 12);
      gtk_grid_attach(GTK_GRID(grid), text, 0, row, 2, 1);
    }
    ++row;
  }
  GtkWidget* scroll = gtk_scrolled_window_new();
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), grid);
  adw_dialog_present(make_dialog(str::notationTitle(), scroll, 500, 580), parent);
}

GtkWidget* Menu::siteswap_page() {
  GtkWidget* page = adw_preferences_page_new();

  GtkWidget* entry_group = group(str::enterSiteswap());
  GtkWidget* badges = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
  jm_badge_ = badge(str::filterJm());
  js_badge_ = badge(str::filterJs());
  gtk_box_append(GTK_BOX(badges), jm_badge_);
  gtk_box_append(GTK_BOX(badges), js_badge_);
  GtkWidget* help = icon_button("dialog-question-symbolic", str::notationTitle());
  on(help, "clicked", [help] { show_notation(help); });
  gtk_box_append(GTK_BOX(badges), help);
  adw_preferences_group_set_header_suffix(ADW_PREFERENCES_GROUP(entry_group), badges);
  entry_ = gtk_entry_new();
  gtk_entry_set_placeholder_text(GTK_ENTRY(entry_), str::siteswapPlaceholder());
  gtk_entry_set_input_hints(GTK_ENTRY(entry_),
                            static_cast<GtkInputHints>(GTK_INPUT_HINT_NO_SPELLCHECK | GTK_INPUT_HINT_NO_EMOJI));
  gtk_widget_add_css_class(entry_, "monospace");
  gtk_accessible_update_property(GTK_ACCESSIBLE(entry_), GTK_ACCESSIBLE_PROPERTY_LABEL, str::enterSiteswap(), -1);
  on(entry_, "changed", [this] { update_validation(); });
  on(entry_, "activate", [this] { submit_siteswap(); });
  adw_preferences_group_add(ADW_PREFERENCES_GROUP(entry_group), entry_);
  adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(entry_group));
  update_validation();

  adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(quick_settings()));
  adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(generator_->widget()));
  recent_siteswaps_ = group(str::recent());
  adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(recent_siteswaps_));
  return page;
}

// Green for a siteswap an engine juggles, red for one none does, with the engines that juggle it
void Menu::update_validation() {
  const auto validation = Model::validate(gtk_editable_get_text(GTK_EDITABLE(entry_)));
  gtk_widget_remove_css_class(entry_, "success");
  gtk_widget_remove_css_class(entry_, "error");
  if (validation) gtk_widget_add_css_class(entry_, validation->valid ? "success" : "error");
  const bool valid = validation && validation->valid;
  gtk_accessible_update_state(GTK_ACCESSIBLE(entry_), GTK_ACCESSIBLE_STATE_INVALID,
                              validation && !valid ? GTK_ACCESSIBLE_INVALID_TRUE : GTK_ACCESSIBLE_INVALID_FALSE, -1);
  gtk_widget_set_visible(jm_badge_, valid && validation->juggle_master);
  gtk_widget_set_visible(js_badge_, valid && validation->juggle_saver);
}

void Menu::submit_siteswap() {
  if (!model_.submit_siteswap(gtk_editable_get_text(GTK_EDITABLE(entry_)))) return;
  gtk_editable_set_text(GTK_EDITABLE(entry_), "");
  chosen_.emit();
}

// MARK: Quick settings

GtkWidget* Menu::quick_settings() {
  GtkWidget* settings = group();

  // Style: the choices are made again when they or their titles change
  GtkWidget* style = adw_combo_row_new();
  adw_preferences_row_set_title(ADW_PREFERENCES_ROW(style), str::style());
  auto styles = std::make_shared<std::vector<std::string>>();
  auto titles = std::make_shared<std::vector<std::string>>();
  on_notify(style, "selected", [this, style, styles] {
    if (updates_.syncing) return;
    const guint selected = adw_combo_row_get_selected(ADW_COMBO_ROW(style));
    if (selected < styles->size()) model_.set_style((*styles)[selected]);
  });
  updates_.updates.push_back([this, style, styles, titles] {
    std::vector<std::string> shown;
    *styles = model_.style_choices();
    for (const std::string& each : *styles) shown.push_back(model_.style_title(each));
    if (shown != *titles) {
      *titles = shown;
      GtkStringList* list = gtk_string_list_new(nullptr);
      for (const std::string& title : shown) gtk_string_list_append(list, title.c_str());
      adw_combo_row_set_model(ADW_COMBO_ROW(style), G_LIST_MODEL(list));
      g_object_unref(list);
    }
    const auto at = std::find(styles->begin(), styles->end(), model_.selected_style());
    adw_combo_row_set_selected(ADW_COMBO_ROW(style), at == styles->end() ? GTK_INVALID_LIST_POSITION
                                                                         : static_cast<guint>(at - styles->begin()));
  });
  adw_preferences_group_add(ADW_PREFERENCES_GROUP(settings), style);

  const SwitchRow engine = switch_row(str::engine());
  on_notify(engine.toggle, "active", [this, toggle = engine.toggle] {
    if (updates_.syncing) return;
    model_.set_engine(gtk_switch_get_active(GTK_SWITCH(toggle)) ? JM_ENGINE_JUGGLESAVER : JM_ENGINE_JUGGLEMASTER);
    sync();
  });
  updates_.updates.push_back([this, engine] {
    const bool juggle_saver = model_.engine() == JM_ENGINE_JUGGLESAVER;
    gtk_label_set_text(GTK_LABEL(engine.value), juggle_saver ? str::engineJuggleSaver() : str::engineJuggleMaster());
    gtk_switch_set_active(GTK_SWITCH(engine.toggle), juggle_saver);
    const bool can_switch = model_.can_switch_engine();
    gtk_widget_set_sensitive(engine.row, can_switch);
    adw_action_row_set_subtitle(ADW_ACTION_ROW(engine.row), can_switch ? "" : str::engineFixed());
  });
  adw_preferences_group_add(ADW_PREFERENCES_GROUP(settings), engine.row);

  adw_preferences_group_add(ADW_PREFERENCES_GROUP(settings), mode_row());
  adw_preferences_group_add(ADW_PREFERENCES_GROUP(settings), objects_row());
  return settings;
}

// 3D or 2D, the value beside the switch
GtkWidget* Menu::mode_row() {
  const SwitchRow mode = switch_row(str::mode());
  on_notify(mode.toggle, "active", [this, toggle = mode.toggle] {
    if (updates_.syncing) return;
    model_.set_choice("mode", gtk_switch_get_active(GTK_SWITCH(toggle)) ? "3d" : "2d");
  });
  updates_.updates.push_back([this, mode] {
    const bool three_d = model_.choice("mode") == "3d";
    gtk_label_set_text(GTK_LABEL(mode.value), str::choiceTitle("mode", three_d ? "3d" : "2d"));
    gtk_switch_set_active(GTK_SWITCH(mode.toggle), three_d);
  });
  return mode.row;
}

// The objects' title above the kinds and styles
GtkWidget* Menu::objects_row() {
  auto picker = std::make_unique<ObjectPicker>(model_, false, 32);
  GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
  gtk_widget_set_margin_start(box, 12);
  gtk_widget_set_margin_end(box, 12);
  gtk_widget_set_margin_top(box, 10);
  gtk_widget_set_margin_bottom(box, 12);
  GtkWidget* title = gtk_label_new(str::objects());
  gtk_label_set_xalign(GTK_LABEL(title), 0);
  gtk_box_append(GTK_BOX(box), title);
  gtk_box_append(GTK_BOX(box), GTK_WIDGET(picker->widget().gobj()));
  GtkWidget* objects = gtk_list_box_row_new();
  gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(objects), box);
  gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(objects), FALSE);
  gtk_widget_set_focusable(objects, FALSE);
  updates_.updates.push_back([picker = picker.get()] { picker->sync(); });
  pickers_.push_back(std::move(picker));
  return objects;
}

// MARK: Pattern

GtkWidget* Menu::pattern_page() {
  GtkWidget* page = adw_preferences_page_new();
  const Library* library = model_.library();
  if (!library) {
    GtkWidget* failed = group();
    GtkWidget* text = gtk_label_new(str::patternsLoadError());
    gtk_label_set_xalign(GTK_LABEL(text), 0);
    gtk_label_set_wrap(GTK_LABEL(text), TRUE);
    gtk_widget_add_css_class(text, "error");
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(failed), text);
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(failed));
  } else {
    GtkWidget* search_group = group();
    search_ = gtk_search_entry_new();
    gtk_search_entry_set_placeholder_text(GTK_SEARCH_ENTRY(search_), str::searchPlaceholder());
    gtk_accessible_update_property(GTK_ACCESSIBLE(search_), GTK_ACCESSIBLE_PROPERTY_LABEL, str::searchPlaceholder(),
                                   -1);
    on(search_, "search-changed", [this] { update_search(); });
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(search_group), search_);
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(search_group));

    browse_ = group();
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(browse_), category_row());
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(browse_), pattern_row());
    no_category_ = dim_label(str::patternsNoCategory());
    gtk_widget_remove_css_class(no_category_, "caption");
    gtk_label_set_xalign(GTK_LABEL(no_category_), 0);
    gtk_widget_set_margin_top(no_category_, 6);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(browse_), no_category_);
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(browse_));

    results_ = group();
    truncated_ = dim_label("");
    gtk_label_set_xalign(GTK_LABEL(truncated_), 0);
    gtk_label_set_wrap(GTK_LABEL(truncated_), TRUE);
    gtk_widget_set_margin_top(truncated_, 6);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(results_), truncated_);
    gtk_widget_set_visible(results_, FALSE);
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(results_));
  }

  adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(quick_settings()));
  recent_patterns_ = group(str::recent());
  adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(recent_patterns_));
  return page;
}

// The categories as a drop-down grouped as the library groups them, with buttons either side that step through
// them; a category picked starts juggling its first pattern
GtkWidget* Menu::category_row() {
  const Library& library = *model_.library();
  GListStore* sections = g_list_store_new(GTK_TYPE_STRING_LIST);
  const auto add_section = [&](const std::string& title, const std::vector<std::pair<std::string, std::string>>& items) {
    category_headers_[static_cast<unsigned int>(category_ids_.size())] = title;
    GtkStringList* names = gtk_string_list_new(nullptr);
    for (const auto& [id, name] : items) {
      gtk_string_list_append(names, name.c_str());
      category_ids_.push_back(id);
    }
    g_list_store_append(sections, names);
    g_object_unref(names);
  };
  add_section("", {{"", str::patternsSelectCategory()}});
  for (const auto& library_group : library.category_groups()) {
    std::vector<std::pair<std::string, std::string>> items;
    for (const std::string& id : library_group.categories) {
      if (const jmcore::Json* category = library.category(id)) items.emplace_back(id, category->str("name"));
    }
    add_section(library_group.title, items);
  }

  GtkListItemFactory* headers = gtk_signal_list_item_factory_new();
  g_signal_connect(headers, "setup", G_CALLBACK(+[](GtkSignalListItemFactory*, GObject* header, gpointer) {
                     GtkWidget* label = gtk_label_new("");
                     gtk_label_set_xalign(GTK_LABEL(label), 0);
                     gtk_widget_add_css_class(label, "heading");
                     gtk_widget_add_css_class(label, "dim-label");
                     gtk_list_header_set_child(GTK_LIST_HEADER(header), label);
                   }),
                   nullptr);
  g_signal_connect(headers, "bind", G_CALLBACK(+[](GtkSignalListItemFactory*, GObject* header, gpointer self) {
                     const auto& titles = static_cast<Menu*>(self)->category_headers_;
                     const auto found = titles.find(gtk_list_header_get_start(GTK_LIST_HEADER(header)));
                     const std::string title = found == titles.end() ? "" : found->second;
                     GtkWidget* label = gtk_list_header_get_child(GTK_LIST_HEADER(header));
                     gtk_label_set_text(GTK_LABEL(label), title.c_str());
                     gtk_widget_set_visible(label, !title.empty());
                   }),
                   this);

  GtkWidget* row = adw_combo_row_new();
  adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), str::category());
  GtkFlattenListModel* categories = gtk_flatten_list_model_new(G_LIST_MODEL(sections));
  adw_combo_row_set_model(ADW_COMBO_ROW(row), G_LIST_MODEL(categories));
  g_object_unref(categories);
  adw_combo_row_set_header_factory(ADW_COMBO_ROW(row), headers);
  g_object_unref(headers);
  GtkWidget* previous = step_button("jm-category-previous-symbolic", Command::previousCategory);
  GtkWidget* next = step_button("jm-category-next-symbolic", Command::nextCategory);
  adw_action_row_add_prefix(ADW_ACTION_ROW(row), previous);
  adw_action_row_add_suffix(ADW_ACTION_ROW(row), next);
  step_buttons_.insert(step_buttons_.end(), {previous, next});
  on_notify(row, "selected", [this, row] {
    if (updates_.syncing) return;
    const guint selected = adw_combo_row_get_selected(ADW_COMBO_ROW(row));
    const std::string id = selected < category_ids_.size() ? category_ids_[selected] : "";
    const auto patterns = model_.library()->patterns_in(id);
    const jmcore::Json* first = patterns.empty() ? nullptr : model_.library()->pattern(patterns.front());
    if (!first || !model_.apply(*first, id)) sync();
  });
  category_ = row;
  return row;
}

// A category's patterns, as a drop-down like the category, with buttons either side that step through them
GtkWidget* Menu::pattern_row() {
  GtkWidget* row = adw_combo_row_new();
  adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), str::pattern());
  GtkWidget* previous = icon_button("go-previous-symbolic", str::previousPattern());
  gtk_actionable_set_action_name(GTK_ACTIONABLE(previous), command_action(Command::previousPattern).c_str());
  GtkWidget* next = icon_button("go-next-symbolic", str::nextPattern());
  gtk_actionable_set_action_name(GTK_ACTIONABLE(next), command_action(Command::nextPattern).c_str());
  adw_action_row_add_prefix(ADW_ACTION_ROW(row), previous);
  adw_action_row_add_suffix(ADW_ACTION_ROW(row), next);
  step_buttons_.insert(step_buttons_.end(), {previous, next});
  on_notify(row, "selected", [this, row] {
    if (updates_.syncing) return;
    const guint selected = adw_combo_row_get_selected(ADW_COMBO_ROW(row));
    const jmcore::Json* chosen =
        selected < pattern_ids_.size() ? model_.library()->pattern(pattern_ids_[selected]) : nullptr;
    const guint category = adw_combo_row_get_selected(ADW_COMBO_ROW(category_));
    if (chosen && category < category_ids_.size() && model_.apply(*chosen, category_ids_[category])) {
      chosen_.emit();
    } else {
      sync();
    }
  });
  pattern_ = row;
  return row;
}

// The category the juggled library pattern is browsed in, and its patterns
void Menu::update_browse() {
  if (!category_) return;
  updates_.syncing = true;
  const std::string current = model_.current_category_id();
  const auto at = std::find(category_ids_.begin(), category_ids_.end(), current);
  const bool chosen = !current.empty() && at != category_ids_.end();
  adw_combo_row_set_selected(ADW_COMBO_ROW(category_), chosen ? static_cast<guint>(at - category_ids_.begin()) : 0);
  gtk_widget_set_visible(pattern_, chosen);
  gtk_widget_set_visible(no_category_, !chosen);
  if (chosen) {
    const jmcore::Json* playing = model_.current_library_pattern();
    const std::string playing_id = playing ? pattern::id(*playing) : "";
    const auto ids = model_.library()->patterns_in(current);
    const bool listed = std::find(ids.begin(), ids.end(), playing_id) != ids.end();
    // "Select pattern" first while the pattern juggled is not among them
    const std::string key = current + (listed ? "" : "\n");
    if (key != patterns_for_) {
      patterns_for_ = key;
      pattern_ids_.clear();
      GtkStringList* names = gtk_string_list_new(nullptr);
      if (!listed) {
        gtk_string_list_append(names, str::patternsSelectPattern());
        pattern_ids_.emplace_back();
      }
      for (const std::string& id : ids) {
        gtk_string_list_append(names, pattern::name(*model_.library()->pattern(id)).c_str());
        pattern_ids_.push_back(id);
      }
      adw_combo_row_set_model(ADW_COMBO_ROW(pattern_), G_LIST_MODEL(names));
      g_object_unref(names);
    }
    const auto place = std::find(pattern_ids_.begin(), pattern_ids_.end(), playing_id);
    adw_combo_row_set_selected(ADW_COMBO_ROW(pattern_),
                               place == pattern_ids_.end() ? 0 : static_cast<guint>(place - pattern_ids_.begin()));
  }
  updates_.syncing = false;
}

void Menu::update_search() {
  const std::string text = trimmed(gtk_editable_get_text(GTK_EDITABLE(search_)));
  const bool searching = !text.empty();
  gtk_widget_set_visible(browse_, !searching);
  gtk_widget_set_visible(results_, searching);
  for (GtkWidget* row : result_rows_) adw_preferences_group_remove(ADW_PREFERENCES_GROUP(results_), row);
  result_rows_.clear();
  result_checks_.clear();
  gtk_widget_set_visible(truncated_, FALSE);
  if (!searching) return;
  const auto ids = model_.search(text);
  const int count = static_cast<int>(ids.size());
  adw_preferences_group_set_description(ADW_PREFERENCES_GROUP(results_), ids.empty() ? str::searchNoResults() : nullptr);
  for (int i = 0; i < std::min(count, kMaxSearchResults); ++i) {
    GtkWidget* row = result_row(ids[static_cast<size_t>(i)]);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(results_), row);
    result_rows_.push_back(row);
  }
  if (count > kMaxSearchResults) {
    gtk_label_set_text(GTK_LABEL(truncated_), str::searchTruncated(kMaxSearchResults, count).c_str());
    gtk_widget_set_visible(truncated_, TRUE);
  }
  sync();
}

GtkWidget* Menu::result_row(const std::string& pattern_id) {
  const Library& library = *model_.library();
  const jmcore::Json& p = *library.pattern(pattern_id);
  std::string subtitle;
  if (const std::string site = pattern::shown_site(p); !site.empty()) {
    subtitle = "<span font_family=\"monospace\">" + Glib::Markup::escape_text(site) + "</span>";
  }
  if (const std::string home = library.category_label(pattern::home_category(p)); !home.empty()) {
    subtitle += (subtitle.empty() ? "" : "\n") + Glib::Markup::escape_text(home);
  }
  GtkWidget* row = adw_action_row_new();
  adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), Glib::Markup::escape_text(pattern::name(p)).c_str());
  adw_action_row_set_subtitle(ADW_ACTION_ROW(row), subtitle.c_str());
  adw_action_row_set_subtitle_lines(ADW_ACTION_ROW(row), 2);
  adw_action_row_set_title_lines(ADW_ACTION_ROW(row), 1);
  gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), TRUE);
  GtkWidget* check = gtk_image_new_from_icon_name("object-select-symbolic");
  gtk_widget_add_css_class(check, "accent");
  adw_action_row_add_suffix(ADW_ACTION_ROW(row), check);
  result_checks_.emplace_back(pattern_id, check);
  on(row, "activated", [this, pattern_id] {
    const jmcore::Json* chosen = model_.library()->pattern(pattern_id);
    chose(chosen && model_.apply(*chosen));
  });
  return row;
}

// MARK: Recent

void Menu::update_recent() {
  std::string shown;
  for (const auto& item : model_.recent_patterns()) {
    shown += item.name + "\n" + item.site + "\n" + item.style + "\n" + item.category_id + "\n" +
             model_.category_label(item) + "\n" + item.engine + "\n" + std::to_string(item.hr) + "\n" +
             std::to_string(item.dr) + "\n" + (item.favorite ? "*" : "") + "\n" + (item.object ? "=" + *item.object : "") +
             "\n";
  }
  shown += "\n";
  for (const auto& item : model_.recent_siteswaps()) {
    shown += item.site + "\n" + item.style + "\n" + (item.favorite ? "*" : "") + "\n";
  }
  if (shown == recent_shown_) return;
  recent_shown_ = shown;

  for (GtkWidget* row : recent_pattern_rows_) adw_preferences_group_remove(ADW_PREFERENCES_GROUP(recent_patterns_), row);
  recent_pattern_rows_.clear();
  for (const RecentPattern& item : model_.recent_patterns()) {
    // a long site, or one that places its throws, is left out
    const bool placed = item.site.find("@(") != std::string::npos || item.site.find(">(") != std::string::npos;
    const bool show_site = item.name != item.site && g_utf8_strlen(item.site.c_str(), -1) <= 24 && !placed;
    GtkWidget* row = action_row(show_site ? item.name + " (" + item.site + ")" : item.name, model_.category_label(item));
    adw_action_row_set_title_lines(ADW_ACTION_ROW(row), 1);
    adw_action_row_set_subtitle_lines(ADW_ACTION_ROW(row), 1);
    on(row, "activated", [this, item] { chose(model_.apply_recent(item)); });
    add_recent_actions(
        row, *this, item.favorite, [this, item] { model_.toggle_favorite(item); },
        [this, item] { model_.remove_recent(item); });
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(recent_patterns_), row);
    recent_pattern_rows_.push_back(row);
  }
  gtk_widget_set_visible(recent_patterns_, !recent_pattern_rows_.empty());

  for (GtkWidget* row : recent_siteswap_rows_) {
    adw_preferences_group_remove(ADW_PREFERENCES_GROUP(recent_siteswaps_), row);
  }
  recent_siteswap_rows_.clear();
  for (const RecentSiteswap& item : model_.recent_siteswaps()) {
    GtkWidget* row = action_row("", "");
    adw_preferences_row_set_use_markup(ADW_PREFERENCES_ROW(row), TRUE);
    adw_preferences_row_set_title(
        ADW_PREFERENCES_ROW(row),
        ("<span font_family=\"monospace\">" + Glib::Markup::escape_text(item.site) + "</span>").c_str());
    adw_action_row_set_title_lines(ADW_ACTION_ROW(row), 1);
    adw_action_row_add_suffix(ADW_ACTION_ROW(row), dim_label(item.style.c_str()));
    on(row, "activated", [this, item] { chose(model_.apply_recent(item)); });
    add_recent_actions(
        row, *this, item.favorite, [this, item] { model_.toggle_favorite(item); },
        [this, item] { model_.remove_recent(item); });
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(recent_siteswaps_), row);
    recent_siteswap_rows_.push_back(row);
  }
  gtk_widget_set_visible(recent_siteswaps_, !recent_siteswap_rows_.empty());
}

// MARK: Settings

// A setting's values (jm_state_schema's) in `values`' order as a drop-down; `hint` gives the subtitle for the value
// chosen
GtkWidget* Menu::combo_row(const char* title, const std::string& key, const std::vector<std::string>& values,
                           std::function<const char*(const std::string&)> hint) {
  GtkStringList* titles = gtk_string_list_new(nullptr);
  for (const std::string& value : values) {
    const char* shown = str::choiceTitle(key, value);
    gtk_string_list_append(titles, shown ? shown : value.c_str());
  }
  GtkWidget* row = adw_combo_row_new();
  adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), title);
  adw_combo_row_set_model(ADW_COMBO_ROW(row), G_LIST_MODEL(titles));
  g_object_unref(titles);
  on_notify(row, "selected", [this, row, key, values] {
    if (updates_.syncing) return;
    const guint at = adw_combo_row_get_selected(ADW_COMBO_ROW(row));
    if (at < values.size()) model_.set_choice(key, values[at]);
  });
  updates_.updates.push_back([this, row, key, values, hint] {
    const std::string value = model_.choice(key);
    const auto at = std::find(values.begin(), values.end(), value);
    adw_combo_row_set_selected(ADW_COMBO_ROW(row), at == values.end() ? GTK_INVALID_LIST_POSITION
                                                                      : static_cast<guint>(at - values.begin()));
    if (hint) {
      const char* text = hint(value);
      adw_action_row_set_subtitle(ADW_ACTION_ROW(row), text ? text : "");
    }
  });
  return row;
}

GtkWidget* Menu::flag_row(const char* title, const std::string& key, const char* hint) {
  GtkWidget* row = adw_switch_row_new();
  adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), title);
  if (hint) adw_action_row_set_subtitle(ADW_ACTION_ROW(row), hint);
  on_notify(row, "active", [this, row, key] {
    if (!updates_.syncing) model_.set_flag(key, adw_switch_row_get_active(ADW_SWITCH_ROW(row)));
  });
  updates_.updates.push_back([this, row, key] { adw_switch_row_set_active(ADW_SWITCH_ROW(row), model_.flag(key)); });
  return row;
}

// Its choices are the pattern's jugglers, listed again for another count
GtkWidget* Menu::follow_row() {
  GtkStringList* titles = gtk_string_list_new(nullptr);
  GtkWidget* row = adw_combo_row_new();
  adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), str::cameraFollow());
  adw_combo_row_set_model(ADW_COMBO_ROW(row), G_LIST_MODEL(titles));
  g_object_unref(titles);
  auto values = std::make_shared<std::vector<std::string>>();
  on_notify(row, "selected", [this, row, values] {
    if (updates_.syncing) return;
    const guint at = adw_combo_row_get_selected(ADW_COMBO_ROW(row));
    if (at < values->size()) model_.set_choice("follow", (*values)[at]);
  });
  updates_.updates.push_back([this, row, titles, values] {
    const auto choices = model_.follow_choices();
    if (choices != *values) {
      *values = choices;
      std::vector<const char*> shown;
      for (const std::string& value : choices) shown.push_back(str::choiceTitle("follow", value));
      shown.push_back(nullptr);
      gtk_string_list_splice(titles, 0, g_list_model_get_n_items(G_LIST_MODEL(titles)), shown.data());
    }
    gtk_widget_set_visible(row, choices.size() > 1);
    const auto at = std::find(choices.begin(), choices.end(), model_.choice("follow"));
    adw_combo_row_set_selected(ADW_COMBO_ROW(row), at == choices.end() ? GTK_INVALID_LIST_POSITION
                                                                       : static_cast<guint>(at - choices.begin()));
  });
  return row;
}

// Scrolling over a slider scrolls the page rather than changing the value (as a Mac slider does); the slider is
// changed by dragging or with the keyboard
static void scroll_page_over(GtkWidget* slider) {
  GtkEventController* scroll = gtk_event_controller_scroll_new(GTK_EVENT_CONTROLLER_SCROLL_BOTH_AXES);
  gtk_event_controller_set_propagation_phase(scroll, GTK_PHASE_CAPTURE);
  g_signal_connect(scroll, "scroll", G_CALLBACK(+[](GtkEventControllerScroll* controller, double, double dy, gpointer) {
                     GtkWidget* slider = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(controller));
                     GtkWidget* page = gtk_widget_get_ancestor(slider, GTK_TYPE_SCROLLED_WINDOW);
                     if (!page) return TRUE;
                     GtkAdjustment* adjustment = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(page));
                     // a wheel's notches move as far as GtkScrolledWindow's own do; a touchpad's deltas are pixels
                     const bool wheel = gtk_event_controller_scroll_get_unit(controller) == GDK_SCROLL_UNIT_WHEEL;
                     const double distance =
                         wheel ? dy * std::pow(gtk_adjustment_get_page_size(adjustment), 2.0 / 3.0) : dy;
                     gtk_adjustment_set_value(adjustment, gtk_adjustment_get_value(adjustment) + distance);
                     return TRUE;
                   }),
                   nullptr);
  gtk_widget_add_controller(slider, scroll);
}

// A slider under its title, with the value shown beside the title (a Slider under a LabeledContent); `hint`, when
// given, goes under the title
GtkWidget* Menu::slider_row(const char* title, const char* hint, double min, double max, double step,
                            std::function<double()> get, std::function<void(double)> set,
                            std::function<std::string()> shown) {
  GtkWidget* name = gtk_label_new(title);
  gtk_label_set_xalign(GTK_LABEL(name), 0);
  gtk_widget_set_hexpand(name, TRUE);
  GtkWidget* value = dim_label("");
  gtk_widget_remove_css_class(value, "caption");
  gtk_widget_add_css_class(value, "numeric");
  GtkWidget* top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_append(GTK_BOX(top), name);
  gtk_box_append(GTK_BOX(top), value);

  GtkWidget* scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, min, max, step);
  gtk_scale_set_draw_value(GTK_SCALE(scale), FALSE);
  gtk_accessible_update_property(GTK_ACCESSIBLE(scale), GTK_ACCESSIBLE_PROPERTY_LABEL, title, -1);
  on(scale, "value-changed", [this, scale, step, set] {
    if (updates_.syncing) return;
    // the thumb stays on a step, as the value does
    const double value = gtk_range_get_value(GTK_RANGE(scale));
    const double stepped = std::round(value / step) * step;
    if (std::abs(value - stepped) > 1e-9) {
      gtk_range_set_value(GTK_RANGE(scale), stepped);
      return;
    }
    set(stepped);
  });
  scroll_page_over(scale);
  updates_.updates.push_back([scale, value, get, shown] {
    const double now = get();
    if (std::abs(gtk_range_get_value(GTK_RANGE(scale)) - now) > 1e-6) gtk_range_set_value(GTK_RANGE(scale), now);
    gtk_label_set_text(GTK_LABEL(value), shown().c_str());
  });

  GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
  gtk_widget_set_margin_start(box, 12);
  gtk_widget_set_margin_end(box, 12);
  gtk_widget_set_margin_top(box, 10);
  gtk_widget_set_margin_bottom(box, 6);
  gtk_box_append(GTK_BOX(box), top);
  if (hint) {
    GtkWidget* subtitle = dim_label(hint);
    gtk_label_set_xalign(GTK_LABEL(subtitle), 0);
    gtk_label_set_wrap(GTK_LABEL(subtitle), TRUE);
    gtk_box_append(GTK_BOX(box), subtitle);
  }
  gtk_box_append(GTK_BOX(box), scale);
  GtkWidget* row = gtk_list_box_row_new();
  gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), box);
  gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), FALSE);
  gtk_widget_set_focusable(row, FALSE);
  return row;
}

// Every setting in the Mac app's order, with its hints as subtitles, and Experimental below
GtkWidget* Menu::settings_page() {
  GtkWidget* page = adw_preferences_page_new();
  GtkWidget* settings = group();
  const auto add = [settings](GtkWidget* row) { adw_preferences_group_add(ADW_PREFERENCES_GROUP(settings), row); };
  const auto always = [](const char* hint) { return [hint](const std::string&) { return hint; }; };

  add(mode_row());
  add(combo_row(str::fixEngine(), "fixedEngine", {"", "js", "jm"}));
  add(combo_row(str::cameraMotion(), "camera", model_.choices("camera")));
  add(follow_row());
  add(flag_row(str::showSiteswap(), "showSiteswap"));
  add(combo_row(str::diagram(), "diagram", model_.choices("diagram")));
  GtkWidget* colors = combo_row(str::diagramColors(), "diagramColoring", model_.choices("diagramColoring"));
  add(colors);
  GtkWidget* side = combo_row(str::diagramSide(), "diagramSide", {"left", "bottom", "right"});
  add(side);
  updates_.updates.push_back([this, colors, side] {
    const bool shown = !model_.choice("diagram").empty();
    gtk_widget_set_visible(colors, shown);
    gtk_widget_set_visible(side, shown);
  });
  add(combo_row(str::body(), "body", model_.choices("body"), always(str::bodyAutoHint())));
  add(flag_row(str::hands(), "hands"));
  add(combo_row(str::stage(), "stage", model_.choices("stage"), str::stageHint));
  add(combo_row(str::trails(), "trails", model_.choices("trails"), [](const std::string& value) {
    return value == "full" ? str::trailsFullHint() : str::trailsAirHint();
  }));
  add(combo_row(str::floor(), "floor", model_.choices("floor"), always(str::sceneAutoHint())));
  add(combo_row(str::shadows(), "shadows", model_.choices("shadows"), always(str::shadowsAutoHint())));
  add(combo_row(str::objectColors(), "objectColoring", model_.choices("objectColoring"), [](const std::string& value) {
    return value == "thrower" ? str::objectColorThrowerHint() : str::objectColorThrowHint();
  }));

  GtkWidget* jugglers = flag_row(str::colorJugglers(), "colorJugglers");
  add(jugglers);
  const Model::Range feed = model_.range("feedWidth");
  GtkWidget* feed_width = slider_row(
      str::feedWidth(), nullptr, feed.min, feed.max, 1, [this] { return model_.number("feedWidth"); },
      [this](double value) { model_.set_number("feedWidth", value); },
      [this] {
        return metres(jm_get_feed_width_metres(static_cast<int>(model_.number("feedWidth"))));
      });
  add(feed_width);
  updates_.updates.push_back([this, jugglers, feed_width] {
    gtk_widget_set_visible(jugglers, model_.is_started() && jm_get_juggler_count() > 1);
    gtk_widget_set_visible(feed_width, model_.is_started() && jm_get_is_feed() == 1);
  });

  add(slider_row(
      str::settingSpeed(), nullptr, kSpeedMin, kSpeedMax, kSpeedStep, [this] { return model_.speed_multiple(); },
      [this](double value) { model_.set_speed_multiple(value); },
      [this] { return Model::speed_label(model_.speed_multiple()); }));
  const Model::Range interval = model_.range("randomizeInterval");
  add(slider_row(
      str::randomizeInterval(), str::randomizeIntervalHint(), interval.min, interval.max,
      interval.step > 0 ? interval.step : 1, [this] { return model_.number("randomizeInterval"); },
      [this](double value) { model_.set_number("randomizeInterval", value); },
      [this] { return std::to_string(static_cast<int>(model_.number("randomizeInterval"))) + " s"; }));
  add(objects_row());
  adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(settings));

  GtkWidget* experimental = group(str::experimental());
  adw_preferences_group_add(ADW_PREFERENCES_GROUP(experimental),
                            flag_row(str::smoothChanges(), "smooth", str::smoothChangesHint()));
  adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(experimental));
  return page;
}

// MARK: About

GtkWidget* Menu::about_page() {
  GtkWidget* page = adw_preferences_page_new();
  add_about_sections(page);
  add_library_files(page, model_.library());
  return page;
}
