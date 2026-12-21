// The controls along the bottom of the juggler (Apple: QuickBar.swift, web: QuickBar.tsx): the pinned ones that fit
// the width, then More with the rest and an editor of which are pinned.
#pragma once

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/menubutton.h>
#include <gtkmm/widget.h>
#include <sigc++/signal.h>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "commands.h"
#include "object_picker.h"

class Model;

class QuickBar : public Gtk::Widget {
public:
  QuickBar(Model& model, std::vector<QuickControl> pinned);
  ~QuickBar() override;

  // Shows the model's settings again
  void sync();
  // Emitted with the pinned controls (saved_controls) after they were edited
  sigc::signal<void(const std::string&)>& signal_pinned_changed() { return pinned_changed_; }
  // Emitted on pointer input in the bar's popovers
  sigc::signal<void()>& signal_input() { return input_; }
  sigc::signal<void()>& signal_settings() { return settings_; }

protected:
  Gtk::SizeRequestMode get_request_mode_vfunc() const override;
  void measure_vfunc(Gtk::Orientation orientation, int for_size, int& minimum, int& natural, int& minimum_baseline,
                     int& natural_baseline) const override;
  void size_allocate_vfunc(int width, int height, int baseline) override;

private:
  Gtk::Widget* bar_control(QuickControl control);
  Gtk::Widget* bar_command(Command command);
  Gtk::Widget* command_button(Command command, const char* icon, bool toggle = false);
  Gtk::Widget* panel(QuickControl control);
  Gtk::MenuButton* panel_button(QuickControl control, Gtk::Widget& panel);
  Gtk::Widget* speed_panel();
  Gtk::Widget* objects_panel();
  Gtk::Widget* scene_panel();
  Gtk::Widget* view_panel();
  Gtk::Widget* mode_button();
  Gtk::Widget* engine_button();
  Gtk::Widget* trails_button();
  Gtk::Widget* diagram_button();
  Gtk::Widget* randomize_button();
  Gtk::MenuButton* more_button();
  Gtk::Widget* editor();
  // A button per value of a setting, under its title
  Gtk::Widget* choice_row(const char* title, const std::string& setting, const std::vector<std::string>& values);
  // Shows in More the controls the bar does not
  void update_more();
  void set_pinned(QuickControl control, bool pinned);
  bool is_pinned(QuickControl control) const;

  Model& model_;
  std::vector<QuickControl> pinned_;
  std::map<QuickControl, Gtk::Widget*> bar_;
  // The controls in the bar after the last allocation
  std::vector<QuickControl> shown_;
  Gtk::MenuButton* more_ = nullptr;
  Gtk::Widget* more_buttons_ = nullptr;
  // What More shows of each control when it is not in the bar
  std::map<QuickControl, std::vector<Gtk::Widget*>> more_items_;
  GtkWidget* more_stack_ = nullptr;
  // Show the model's values; run by sync
  Updates updates_;
  std::vector<std::unique_ptr<ObjectPicker>> pickers_;
  bool more_pending_ = false;
  sigc::signal<void(const std::string&)> pinned_changed_;
  sigc::signal<void()> input_;
  sigc::signal<void()> settings_;
};
