// The app: an AdwApplication with one main window, which opens links given on the command line or sent to it
// (`jmgtk 'https://jugglemaster.net/?pattern=531'`, or the query alone).
#pragma once

#include <gtkmm/application.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

class Store;
class Window;

class Application {
public:
  Application();
  ~Application();

  int run(int argc, char** argv);

private:
  int on_handle_local_options(const Glib::RefPtr<Glib::VariantDict>& options);
  void on_activate();
  void on_open(const std::vector<Glib::RefPtr<Gio::File>>& files, const Glib::ustring& hint);
  // Opens a link's query string in the window, which it opens with when there is none yet
  void open_link(const std::string& query);
  void on_frame_drawn(int frames);
  void take_screenshot();

  Glib::RefPtr<Gtk::Application> app_;
  std::unique_ptr<Store> store_;
  std::unique_ptr<Window> window_;
  // The link the window opens with
  std::optional<std::string> link_;
  std::string screenshot_path_;
  bool screenshot_taken_ = false;
  int exit_status_ = 0;
};
