// The menu beside the juggler (Apple: MenuView.swift, web: Menu.tsx), in four tabs: a siteswap with its quick
// settings, the generator and recent siteswaps; the pattern library with its quick settings and recent patterns;
// the settings; About.
#pragma once

#include <gtk/gtk.h>
#include <sigc++/signal.h>
#include <sigc++/trackable.h>

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "object_picker.h"

class GeneratorSection;
class Model;
class Store;

class Menu : public sigc::trackable {
public:
  // A field the menu can be opened on (Apple: AppPanels.MenuField)
  enum class Field { siteswap, search, settings };

  // `store` keeps whether the generator is open
  Menu(Model& model, Store& store);
  ~Menu();

  // GTK owns it once it is in the window
  GtkWidget* widget() const { return view_; }
  // Shows the model's pattern, settings and Recent again
  void sync();
  // Shows the field's tab and focuses the field
  void focus(Field field);
  // Emitted after a pattern was chosen and is juggled
  sigc::signal<void()>& signal_chosen() { return chosen_; }
  // Over the juggler on a narrow window: a title and a close button, and no buttons that step through the
  // categories and patterns, which the quick bar has (Apple: CompactRootView)
  void set_compact(bool compact);
  // Emitted when the close button is pressed
  sigc::signal<void()>& signal_close() { return close_; }

private:
  GtkWidget* siteswap_page();
  GtkWidget* pattern_page();
  GtkWidget* settings_page();
  GtkWidget* about_page();
  // Style, engine, mode and objects, at hand next to the pattern; each tab has its own
  GtkWidget* quick_settings();
  GtkWidget* mode_row();
  GtkWidget* objects_row();
  GtkWidget* combo_row(const char* title, const std::string& key, const std::vector<std::string>& values,
                       std::function<const char*(const std::string&)> hint = nullptr);
  GtkWidget* flag_row(const char* title, const std::string& key, const char* hint = nullptr);
  // Whom the camera follows, shown for a pattern with several jugglers
  GtkWidget* follow_row();
  GtkWidget* slider_row(const char* title, const char* hint, double min, double max, double step,
                        std::function<double()> get, std::function<void(double)> set,
                        std::function<std::string()> shown);
  GtkWidget* category_row();
  GtkWidget* pattern_row();
  void update_validation();
  void submit_siteswap();
  void update_search();
  void update_browse();
  void update_recent();
  // A search result, its check shown while it is juggled
  GtkWidget* result_row(const std::string& pattern_id);
  void chose(bool juggled);

  Model& model_;
  GtkWidget* view_ = nullptr;
  GtkWidget* stack_ = nullptr;
  GtkWidget* header_ = nullptr;
  GtkWidget* close_button_ = nullptr;
  std::vector<GtkWidget*> step_buttons_;
  // Siteswap
  GtkWidget* entry_ = nullptr;
  GtkWidget* jm_badge_ = nullptr;
  GtkWidget* js_badge_ = nullptr;
  std::unique_ptr<GeneratorSection> generator_;
  GtkWidget* recent_siteswaps_ = nullptr;
  // Pattern
  GtkWidget* search_ = nullptr;
  GtkWidget* browse_ = nullptr;
  GtkWidget* category_ = nullptr;
  GtkWidget* pattern_ = nullptr;
  GtkWidget* no_category_ = nullptr;
  GtkWidget* results_ = nullptr;
  GtkWidget* truncated_ = nullptr;
  GtkWidget* recent_patterns_ = nullptr;
  // The categories as the category row lists them, "" for none chosen; the patterns as the pattern row does
  std::vector<std::string> category_ids_;
  // The category groups' titles, by the place of their first category in the list
  std::map<unsigned int, std::string> category_headers_;
  std::vector<std::string> pattern_ids_;
  std::string patterns_for_;
  // The rows each list shows, to remove them before showing others
  std::vector<GtkWidget*> result_rows_;
  std::vector<std::pair<std::string, GtkWidget*>> result_checks_;
  std::vector<GtkWidget*> recent_siteswap_rows_;
  std::vector<GtkWidget*> recent_pattern_rows_;
  // What Recent holds, to rebuild it (and the entries its rows play) only when that changes
  std::string recent_shown_;
  std::vector<std::unique_ptr<ObjectPicker>> pickers_;
  Updates updates_;
  sigc::signal<void()> chosen_;
  sigc::signal<void()> close_;
};
