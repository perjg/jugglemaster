// The main window: an AdwApplicationWindow with the menu beside a header bar and the stage: the juggler with its
// overlays and the quick bar (Apple: RootView.swift, JugglerStage.swift).
#pragma once

#include <giomm/simpleaction.h>
#include <gtkmm/application.h>
#include <gtkmm/applicationwindow.h>
#include <gtkmm/box.h>
#include <gtkmm/label.h>
#include <gtkmm/revealer.h>
#include <sigc++/connection.h>

#include <map>
#include <memory>
#include <string>
#include <utility>

#include "commands.h"
#include "menu.h"

class DiagramStrip;
class JugglerView;
class Model;
class QuickBar;
class Store;

class Window {
public:
  // Opens with the settings of a query string; `store` keeps what is remembered and outlives the window
  Window(const Glib::RefPtr<Gtk::Application>& app, Store& store, const std::string& query);
  ~Window();

  // Switches to the settings of a link's query string
  void load(const std::string& query);

  // GTK owns the window and its widgets; these stay valid until the window is destroyed
  Gtk::Window& gtk_window() { return *window_; }
  JugglerView& juggler_view() { return *view_; }

private:
  void add_actions(const Glib::RefPtr<Gtk::Application>& app);
  void add_key_shortcuts();
  bool on_key_pressed(guint keyval, Gdk::ModifierType state);
  // Whether a sheet or other dialog is open over the window
  bool dialog_shown() const;
  void run(Command command);
  void show_help();
  void save();
  // Saves once the settings have stopped changing for a moment, as while a slider is dragged
  void save_soon();
  // Follows the menu covering the juggler on narrow windows, or sitting beside it
  void set_compact();
  // Shows the menu, on the field's tab with the field focused (Apple: AppPanels.openMenu)
  void open_menu(Menu::Field field);
  // Shows the pattern just switched to for a while; "" hides it
  void show_title(const std::string& title);
  // Shows the model's settings in the window's actions, title and quick bar
  void sync();
  void update_siteswap();
  std::string siteswap_markup();
  void place_diagram();
  void show_hint_once();
  // Mouse or keyboard input on the stage: shows the quick bar again
  void note_input();
  // While Randomize runs, hides the quick bar after a while without input
  void watch_for_idle();
  void update_inhibition();
  void set_controls_hidden(bool hidden);

  // A site as the siteswap shows it (jm_shown_site), with where its positions fall in it
  struct ShownSite {
    std::string text;
    std::map<int, int> positions;
  };
  ShownSite& shown_site(const std::string& site);
  // Where site[start, stop) is in its shown text
  std::pair<int, int> shown_span(const std::string& site, int start, int stop);

  Glib::RefPtr<Gtk::Application> app_;
  guint idle_inhibitor_ = 0;
  Store& store_;
  std::unique_ptr<Model> model_;
  Gtk::ApplicationWindow* window_ = nullptr;
  JugglerView* view_ = nullptr;
  QuickBar* bar_ = nullptr;
  DiagramStrip* diagram_ = nullptr;
  std::unique_ptr<Menu> menu_;
  GtkWidget* split_ = nullptr;
  Gtk::Revealer* title_revealer_ = nullptr;
  Gtk::Label* title_label_ = nullptr;
  sigc::connection title_timer_;
  Gtk::Label* siteswap_ = nullptr;
  std::string siteswap_markup_;
  std::map<std::string, ShownSite> shown_sites_;
  Gtk::Box* top_ = nullptr;
  Gtk::Widget* paused_ = nullptr;
  Gtk::Widget* paused_strip_ = nullptr;
  Gtk::Box* bottom_ = nullptr;
  Gtk::Revealer* hint_ = nullptr;
  sigc::connection hint_timer_;
  sigc::connection idle_timer_;
  sigc::connection save_timer_;
  gint64 last_input_ = 0;
  bool controls_hidden_ = false;
  // whether the sidebar is shown in the wide layout, kept while the window is compact
  bool wide_sidebar_ = true;
  bool was_randomizing_ = false;
  std::map<std::string, Glib::RefPtr<Gio::SimpleAction>> actions_;
};
