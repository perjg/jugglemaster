// The siteswap generator in the menu's Siteswap tab (Apple: GeneratorSection.swift): the patterns for a number of
// objects, a period and a highest throw; choosing one juggles it, and the previous and next pattern commands then
// step through the list.
#pragma once

#include <gtk/gtk.h>
#include <sigc++/signal.h>
#include <sigc++/trackable.h>

#include <string>
#include <vector>

#include "core/json.h"
#include "object_picker.h"

class Model;
class Store;

class GeneratorSection : public sigc::trackable {
public:
  // `store` keeps whether it is open
  GeneratorSection(Model& model, Store& store);

  // GTK owns it once it is in a window
  GtkWidget* widget() const { return group_; }
  // Shows the model's choices, its list and the pattern juggled
  void sync();
  // Emitted after a pattern was chosen and is juggled
  sigc::signal<void()>& signal_chosen() { return chosen_; }

private:
  // A choice shown as buttons side by side, one per value with its title
  GtkWidget* segmented(const char* title, const char* key, const std::vector<std::pair<const char*, const char*>>& values);
  GtkWidget* stepper(const char* title, const char* key);
  GtkWidget* toggle(const char* title, const char* key, const char* hint);
  void add_row(GtkWidget* row);
  // Sets one of the generator's choices
  void set(const char* key, jmcore::Json value);
  void update_results();

  struct ResultRow {
    std::string site;
    GtkWidget* row;
    GtkWidget* check;
    GtkWidget* star;
  };

  Model& model_;
  Store& store_;
  GtkWidget* group_ = nullptr;
  GtkWidget* expander_ = nullptr;
  GtkWidget* count_ = nullptr;
  // The list's rows and the choices they were made for
  std::vector<ResultRow> results_;
  std::string results_for_;
  Updates updates_;
  sigc::signal<void()> chosen_;
};
