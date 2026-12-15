#include <gtk/gtk.h>
#include <libintl.h>

#include <clocale>
#include <string>

#include "application.h"
#include "config.h"

namespace {
// The installed translations, else the build tree's
std::string locale_dir() {
  const std::string probe =
      std::string(JMGTK_LOCALE_DIR) + "/" + JMGTK_PROBE_LANGUAGE + "/LC_MESSAGES/" + GETTEXT_PACKAGE + ".mo";
  return g_file_test(probe.c_str(), G_FILE_TEST_EXISTS) ? JMGTK_LOCALE_DIR : JMGTK_BUILD_LOCALE_DIR;
}
}  // namespace

int main(int argc, char** argv) {
  std::setlocale(LC_ALL, "");
  // The engines read the decimals in JuggleSaver sites with the C library
  std::setlocale(LC_NUMERIC, "C");
  gtk_disable_setlocale();
  bindtextdomain(GETTEXT_PACKAGE, locale_dir().c_str());
  bind_textdomain_codeset(GETTEXT_PACKAGE, "UTF-8");

  Application app;
  return app.run(argc, argv);
}
