#include "generator_section.h"

#include <adwaita.h>
#include <glibmm/markup.h>

#include <cmath>
#include <utility>

#include "model.h"
#include "signals.h"
#include "store.h"
#include "strings.h"

GeneratorSection::GeneratorSection(Model& model, Store& store) : model_(model), store_(store) {
  group_ = adw_preferences_group_new();
  expander_ = adw_expander_row_new();
  adw_preferences_row_set_title(ADW_PREFERENCES_ROW(expander_), str::generatorTitle());
  adw_expander_row_set_expanded(ADW_EXPANDER_ROW(expander_), store_.generator_open());
  on_notify(expander_, "expanded", [this] {
    store_.save_generator_open(adw_expander_row_get_expanded(ADW_EXPANDER_ROW(expander_)));
    sync();
  });
  adw_preferences_group_add(ADW_PREFERENCES_GROUP(group_), expander_);

  add_row(segmented(str::generatorKind(), "kind",
                    {{"async", str::generatorAsync()}, {"sync", str::generatorSync()}, {"passing", str::generatorPassing()}}));
  add_row(segmented(str::generatorMultiplex(), "multiplex", {{"off", str::generatorOff()}, {"two", str::generatorMultiplexTwo()}}));
  GtkWidget* bounce = segmented(str::generatorBounce(), "bounce",
                                {{"off", str::generatorOff()}, {"lift", str::generatorLift()}, {"force", str::generatorForce()}});
  adw_action_row_set_subtitle(ADW_ACTION_ROW(bounce), str::generatorBounceHint());
  // the engine bounces no multiplex
  updates_.updates.push_back([this, bounce] { gtk_widget_set_sensitive(bounce, !model_.generator_options().flag("multiplex")); });
  add_row(bounce);
  add_row(stepper(str::generatorObjects(), "objects"));
  add_row(stepper(str::generatorPeriod(), "period"));
  add_row(stepper(str::generatorMaxThrow(), "maxThrow"));
  add_row(toggle(str::generatorPrime(), "prime", str::generatorPrimeHint()));
  add_row(toggle(str::generatorGround(), "ground", str::generatorGroundHint()));
  add_row(toggle(str::generatorNo0(), "no0", nullptr));
  add_row(toggle(str::generatorNo2(), "no2", nullptr));

  count_ = gtk_label_new("");
  gtk_label_set_xalign(GTK_LABEL(count_), 0);
  gtk_widget_add_css_class(count_, "caption");
  gtk_widget_add_css_class(count_, "dim-label");
  gtk_widget_set_margin_start(count_, 12);
  gtk_widget_set_margin_end(count_, 12);
  gtk_widget_set_margin_top(count_, 8);
  gtk_widget_set_margin_bottom(count_, 8);
  GtkWidget* count_row = gtk_list_box_row_new();
  gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(count_row), count_);
  gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(count_row), FALSE);
  gtk_widget_set_focusable(count_row, FALSE);
  add_row(count_row);
  sync();
}

void GeneratorSection::add_row(GtkWidget* row) { adw_expander_row_add_row(ADW_EXPANDER_ROW(expander_), row); }

void GeneratorSection::set(const char* key, jmcore::Json value) {
  jmcore::Json options = model_.generator_options();
  options.set(key, std::move(value));
  model_.set_generator_options(jmcore::WriteJson(options));
  // a choice the model kept to its range shows that
  sync();
}

GtkWidget* GeneratorSection::segmented(const char* title, const char* key,
                                       const std::vector<std::pair<const char*, const char*>>& values) {
  GtkWidget* row = adw_action_row_new();
  adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), title);
  GtkWidget* group = adw_toggle_group_new();
  gtk_widget_set_valign(group, GTK_ALIGN_CENTER);
  for (const auto& [name, label] : values) {
    AdwToggle* toggle = adw_toggle_new();
    adw_toggle_set_name(toggle, name);
    adw_toggle_set_label(toggle, label);
    adw_toggle_group_add(ADW_TOGGLE_GROUP(group), toggle);
  }
  const std::string setting = key;
  // multiplex is a flag, shown as Off or 2 at once; bounce shows Off with multiplex, which bounces none
  const auto shown = [this, setting]() -> std::string {
    const jmcore::Json& options = model_.generator_options();
    if (setting == "multiplex") return options.flag("multiplex") ? "two" : "off";
    if (setting == "bounce" && options.flag("multiplex")) return "off";
    return options.str(setting);
  };
  on_notify(group, "active-name", [this, group, setting] {
    if (updates_.syncing) return;
    const char* name = adw_toggle_group_get_active_name(ADW_TOGGLE_GROUP(group));
    if (!name) return;
    if (setting == "multiplex") set("multiplex", std::string(name) == "two");
    else set(setting.c_str(), std::string(name));
  });
  updates_.updates.push_back(
      [group, shown] { adw_toggle_group_set_active_name(ADW_TOGGLE_GROUP(group), shown().c_str()); });
  adw_action_row_add_suffix(ADW_ACTION_ROW(row), group);
  return row;
}

GtkWidget* GeneratorSection::stepper(const char* title, const char* key) {
  const Model::Range range = model_.generator_range(key);
  GtkWidget* row = adw_spin_row_new_with_range(range.min, range.max, 1);
  adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), title);
  gtk_widget_add_css_class(row, "numeric");
  const std::string setting = key;
  on_notify(row, "value", [this, row, setting] {
    if (updates_.syncing) return;
    set(setting.c_str(), static_cast<int>(std::lround(adw_spin_row_get_value(ADW_SPIN_ROW(row)))));
  });
  updates_.updates.push_back([this, row, setting] {
    adw_spin_row_set_value(ADW_SPIN_ROW(row), model_.generator_options().num(setting));
  });
  return row;
}

GtkWidget* GeneratorSection::toggle(const char* title, const char* key, const char* hint) {
  GtkWidget* row = adw_switch_row_new();
  adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), title);
  if (hint) adw_action_row_set_subtitle(ADW_ACTION_ROW(row), hint);
  const std::string setting = key;
  on_notify(row, "active", [this, row, setting] {
    if (updates_.syncing) return;
    set(setting.c_str(), adw_switch_row_get_active(ADW_SWITCH_ROW(row)) != FALSE);
  });
  updates_.updates.push_back([this, row, setting] {
    adw_switch_row_set_active(ADW_SWITCH_ROW(row), model_.generator_options().flag(setting));
  });
  return row;
}

void GeneratorSection::sync() {
  updates_.sync();
  update_results();
  // the pattern juggled, and the favourites among the recent siteswaps
  const std::string playing = model_.is_playing_generated() ? model_.pattern_site() : "";
  for (const ResultRow& result : results_) {
    gtk_widget_set_opacity(result.check, result.site == playing ? 1 : 0);
    gtk_accessible_update_state(GTK_ACCESSIBLE(result.row), GTK_ACCESSIBLE_STATE_SELECTED, result.site == playing, -1);
    const bool favorite = model_.is_favorite_siteswap(result.site);
    gtk_button_set_icon_name(GTK_BUTTON(result.star), favorite ? "jm-star-symbolic" : "jm-star-outline-symbolic");
    const char* label = favorite ? str::unfavorite() : str::favorite();
    gtk_widget_set_tooltip_text(result.star, label);
    gtk_accessible_update_property(GTK_ACCESSIBLE(result.star), GTK_ACCESSIBLE_PROPERTY_LABEL, label, -1);
    if (favorite) {
      gtk_widget_add_css_class(result.star, "warning");
      gtk_widget_remove_css_class(result.star, "dim-label");
    } else {
      gtk_widget_add_css_class(result.star, "dim-label");
      gtk_widget_remove_css_class(result.star, "warning");
    }
  }
}

// The list is made only while the generator is open, and again when its choices change
void GeneratorSection::update_results() {
  if (!adw_expander_row_get_expanded(ADW_EXPANDER_ROW(expander_))) return;
  const std::string options = model_.generator_options_json();
  if (options == results_for_) return;
  results_for_ = options;
  for (const ResultRow& result : results_) adw_expander_row_remove(ADW_EXPANDER_ROW(expander_), result.row);
  results_.clear();

  const GeneratorResult& result = model_.generated();
  gtk_label_set_text(GTK_LABEL(count_), str::generatorCount(result.patterns.size(), result.more).c_str());
  for (const GeneratedPattern& pattern : result.patterns) {
    const std::string site = pattern.site;
    GtkWidget* row = adw_action_row_new();
    adw_preferences_row_set_title(
        ADW_PREFERENCES_ROW(row),
        ("<span font_family=\"monospace\">" + Glib::Markup::escape_text(site) + "</span>").c_str());
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), TRUE);
    GtkWidget* check = gtk_image_new_from_icon_name("object-select-symbolic");
    gtk_widget_set_opacity(check, 0);
    adw_action_row_add_prefix(ADW_ACTION_ROW(row), check);
    if (!pattern.ground) {
      GtkWidget* excited = gtk_label_new(str::generatorExcited());
      gtk_widget_add_css_class(excited, "caption");
      gtk_widget_add_css_class(excited, "dim-label");
      gtk_widget_set_tooltip_text(excited, str::generatorExcitedHint());
      adw_action_row_add_suffix(ADW_ACTION_ROW(row), excited);
    }
    GtkWidget* star = gtk_button_new_from_icon_name("jm-star-outline-symbolic");
    gtk_widget_add_css_class(star, "flat");
    gtk_widget_set_valign(star, GTK_ALIGN_CENTER);
    on(star, "clicked", [this, site] { model_.toggle_favorite_siteswap(site); });
    adw_action_row_add_suffix(ADW_ACTION_ROW(row), star);
    on(row, "activated", [this, site] {
      if (model_.choose_generated(site)) chosen_.emit();
    });
    add_row(row);
    results_.push_back({site, row, check, star});
  }
}
