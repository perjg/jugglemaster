// The kinds of object as icons and the styles of the kinds juggled (Apple: ObjectTypePicker), for the quick bar's
// Objects panel and the menu.
#pragma once

#include <gtkmm/box.h>
#include <gtkmm/widget.h>

#include <functional>
#include <string>
#include <vector>

class Model;

// Widgets that show the model's values, and that change nothing while they are being shown them
struct Updates {
  std::vector<std::function<void()>> updates;
  bool syncing = false;
  void sync();
};

// A button per value of a setting under its title, `columns` to a row (0: a few in a row, more three to a row);
// `chosen` runs after a value is chosen
Gtk::Widget* choice_row(Model& model, Updates& updates, const char* title, const std::string& setting,
                        const std::vector<std::string>& values, std::function<void()> chosen, int columns = 0);

// A setting's choices with Random, the first, moved last
std::vector<std::string> random_last(std::vector<std::string> values);

// A kind's icon; fish, clubs drawn as fish, have their own
const char* object_icon(const std::string& object, bool fish = false);

class ObjectPicker {
public:
  // With `styles_first` the styles are above the kinds (for clubs, their decorations first), so the kind is chosen
  // nearest a bar below
  ObjectPicker(Model& model, bool styles_first, int icon_size);

  // GTK owns it once it is in a window
  Gtk::Widget& widget() { return *box_; }
  void sync() { updates_.sync(); }

private:
  Model& model_;
  Gtk::Box* box_ = nullptr;
  Updates updates_;
};
