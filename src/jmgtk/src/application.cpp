#include "application.h"

#include <adwaita.h>
#include <glibmm/main.h>
#include <gtkmm/init.h>

#include <iostream>

#include "config.h"
#include "juggler_view.h"
#include "links.h"
#include "screenshot.h"
#include "store.h"
#include "window.h"

namespace {
// Frames drawn before --screenshot saves the window: the engine settles and the pattern is in flight
constexpr int kScreenshotFrames = 30;

// A link as a URI the running app can be sent: the query alone goes in a jugglemaster: link
std::string link_uri(const std::string& link) {
  return link.find("://") != std::string::npos || link.rfind("jugglemaster:", 0) == 0 ? link
                                                                                       : "jugglemaster:?" + *link_query(link);
}
}

Application::Application() {
  Gtk::init_gtkmm_internals();
  AdwApplication* app = adw_application_new(JMGTK_APP_ID, G_APPLICATION_HANDLES_OPEN);
  app_ = Glib::wrap(GTK_APPLICATION(app));
  store_ = std::make_unique<Store>();

  app_->add_main_option_entry(Gio::Application::OptionType::FILENAME, "screenshot", '\0',
                              "Save the window as a PNG after a few frames, then quit", "FILE");
  app_->add_main_option_entry(Gio::Application::OptionType::STRING_VECTOR, G_OPTION_REMAINING, '\0', "",
                              "[LINK]");
  app_->signal_handle_local_options().connect(
      sigc::mem_fun(*this, &Application::on_handle_local_options), false);
  app_->signal_activate().connect(sigc::mem_fun(*this, &Application::on_activate));
  app_->signal_open().connect(sigc::mem_fun(*this, &Application::on_open));
}

Application::~Application() = default;

int Application::run(int argc, char** argv) {
  const int status = app_->run(argc, argv);
  return status != 0 ? status : exit_status_;
}

int Application::on_handle_local_options(const Glib::RefPtr<Glib::VariantDict>& options) {
  std::string path;
  if (options->lookup_value("screenshot", path)) {
    screenshot_path_ = path;
    // A screenshot run is its own instance, never handed to one already running, and leaves what is saved alone
    app_->set_flags(app_->get_flags() | Gio::Application::Flags::NON_UNIQUE);
    store_->set_read_only();
  }

  std::vector<Glib::ustring> links;
  if (!options->lookup_value(G_OPTION_REMAINING, links) || links.empty()) return -1;
  if (links.size() > 1) {
    std::cerr << "jmgtk: give one link\n";
    return 1;
  }
  const std::string link = links.front();
  const auto query = link_query(link);
  if (!query) {
    std::cerr << "jmgtk: not a JuggleMaster link: " << link << "\n";
    return 1;
  }
  // a running app opens it in its window; otherwise this one starts with it
  app_->register_application();
  if (!app_->is_remote()) {
    link_ = *query;
    return -1;
  }
  app_->open(Gio::File::create_for_uri(link_uri(link)));
  return 0;
}

void Application::on_activate() {
  if (window_) {
    window_->gtk_window().present();
    return;
  }
  window_ = std::make_unique<Window>(app_, *store_, store_->query_for(link_));
  link_.reset();
  window_->gtk_window().signal_destroy().connect([this] { window_.reset(); });
  if (!screenshot_path_.empty()) {
    window_->juggler_view().signal_frame_drawn().connect(
        sigc::mem_fun(*this, &Application::on_frame_drawn));
    window_->juggler_view().signal_failed().connect([this] {
      exit_status_ = 1;
      app_->quit();
    });
  }
  window_->gtk_window().present();
}

void Application::on_open(const std::vector<Glib::RefPtr<Gio::File>>& files, const Glib::ustring&) {
  for (const auto& file : files) {
    if (const auto query = link_query(file->get_uri())) {
      open_link(*query);
      return;
    }
    std::cerr << "jmgtk: not a JuggleMaster link: " << file->get_uri() << "\n";
  }
  on_activate();
}

void Application::open_link(const std::string& query) {
  if (!window_) {
    link_ = query;
    on_activate();
    return;
  }
  window_->load(store_->query_for(query));
  window_->gtk_window().present();
}

void Application::on_frame_drawn(int frames) {
  if (screenshot_taken_ || frames < kScreenshotFrames) return;
  screenshot_taken_ = true;
  // The GL area's frame is in the window's next snapshot only once this render returns
  Glib::signal_idle().connect_once(sigc::mem_fun(*this, &Application::take_screenshot));
}

void Application::take_screenshot() {
  std::string error;
  if (!window_ || !save_widget_png(window_->gtk_window(), screenshot_path_, error)) {
    std::cerr << "jmgtk: screenshot failed: " << (window_ ? error : "no window") << "\n";
    exit_status_ = 1;
  }
  app_->quit();
}
