#include "about.h"

#include <adwaita.h>
#include <glibmm/markup.h>

#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "library.h"
#include "strings.h"

namespace {
constexpr const char* kProjectUrl = "https://github.com/perjg/jugglemaster";
constexpr const char* kWebUrl = "https://jugglemaster.net";
// Where the original classic files are in the app's resources
constexpr const char* kOriginals = "/net/jugglemaster/JuggleMaster/originals/";
// The Mac app's About window and Details sheet
constexpr int kAboutWidth = 480;
constexpr int kAboutHeight = 600;
constexpr int kDetailsWidth = 560;
constexpr int kDetailsHeight = 600;

// Kept in step with CREDITS, the web app's AboutTabContent.tsx and the Apple apps' About.swift
const char* const kContributors[] = {
    "Barton Chittenden", "Aidan Burns", "Jorgen Cederlof", "Paul Norton",  "Tim Gradwell",
    "Tom Davie (Scotch Tom)", "Simon Elliston Ball", "Arkanes", "Greg Gilbert", "catstar",
};
const char* const kJuggleMasterPatternAuthors[] = {
    "Isaac Orr", "Barton Chittenden (JMPatt)", "JAG", "Toshiyuki Mori", "Paul Norton", "Chunky Kibbles",
    "Tim Andrews", "Ryuhan", "Tom Davie",
};
const char* const kJuggleSaverPatternAuthors[] = {
    "Isaac Orr", "Greg Kennedy", "Brian Apps", "Matt Macauley", "Matt Shacklady", "Bendy Dan",
    "Bruce Tiemann", "Guy Tavori", "Steve Nagosky", "JAG", "Henrik Nilsson", "Duncan Hoyle",
};
const char* const kPassingSources[] = {
    ("Madison Area Jugglers' Pattern Book (Michael Newton and the Madison Area Jugglers; "
     "madjugglers.com/majpatternbook; CC BY 3.0, creativecommons.org/licenses/by/3.0)"),
    "Modern Club Passing (Christian Kästner; modernpassing.com; CC BY 4.0, creativecommons.org/licenses/by/4.0)",
    "Juggling Lab's pattern lists (Jack Boyce and the Juggling Lab contributors)",
    "Juggloid",
    "Passing Patterns Compendium (Mark Weston)",
};

template <size_t N>
std::string joined(const char* const (&items)[N], const char* separator) {
  std::string text;
  for (const char* item : items) text += (text.empty() ? "" : separator) + std::string(item);
  return text;
}

GtkWidget* label(const std::string& text, std::initializer_list<const char*> classes = {}) {
  GtkWidget* label = gtk_label_new(text.c_str());
  gtk_label_set_xalign(GTK_LABEL(label), 0);
  gtk_label_set_wrap(GTK_LABEL(label), TRUE);
  gtk_label_set_wrap_mode(GTK_LABEL(label), PANGO_WRAP_WORD_CHAR);
  for (const char* name : classes) gtk_widget_add_css_class(label, name);
  return label;
}

// A row of text in a group's list, as a Text in a Form section
GtkWidget* text_row(std::initializer_list<GtkWidget*> labels) {
  GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
  gtk_widget_set_margin_start(box, 12);
  gtk_widget_set_margin_end(box, 12);
  gtk_widget_set_margin_top(box, 10);
  gtk_widget_set_margin_bottom(box, 10);
  for (GtkWidget* each : labels) gtk_box_append(GTK_BOX(box), each);
  GtkWidget* row = gtk_list_box_row_new();
  gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), box);
  gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), FALSE);
  return row;
}

GtkWidget* add_group(GtkWidget* page, const char* title = nullptr) {
  GtkWidget* group = adw_preferences_group_new();
  if (title) adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(group), title);
  adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(group));
  return group;
}

void add_row(GtkWidget* group, GtkWidget* row) { adw_preferences_group_add(ADW_PREFERENCES_GROUP(group), row); }

// Runs with the row activated, from which a dialog is presented
using RowAction = std::function<void(GtkWidget* row)>;

// A row with an icon before its title that runs `run` when activated (a Button with a systemImage)
GtkWidget* button_row(const char* title, const char* icon, RowAction run) {
  GtkWidget* row = adw_action_row_new();
  adw_preferences_row_set_use_markup(ADW_PREFERENCES_ROW(row), FALSE);
  adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), title);
  adw_action_row_add_prefix(ADW_ACTION_ROW(row), gtk_image_new_from_icon_name(icon));
  gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), TRUE);
  g_signal_connect_data(
      row, "activated",
      G_CALLBACK(+[](GtkWidget* activated, gpointer data) { (*static_cast<RowAction*>(data))(activated); }),
      new RowAction(std::move(run)), [](gpointer data, GClosure*) { delete static_cast<RowAction*>(data); },
      G_CONNECT_DEFAULT);
  return row;
}

// A dialog with a header bar over `content`, which scrolls
AdwDialog* sheet(const char* title, GtkWidget* content, int width, int height) {
  GtkWidget* view = adw_toolbar_view_new();
  adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(view), adw_header_bar_new());
  adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(view), content);
  AdwDialog* dialog = adw_dialog_new();
  adw_dialog_set_title(dialog, title);
  adw_dialog_set_content_width(dialog, width);
  adw_dialog_set_content_height(dialog, height);
  adw_dialog_set_child(dialog, view);
  return dialog;
}

// The engines' history and what is new (Apple: HowItWorksView, web: HowItWorksDialog.tsx)
void show_details(GtkWidget* parent) {
  GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_widget_set_margin_start(box, 16);
  gtk_widget_set_margin_end(box, 16);
  gtk_widget_set_margin_top(box, 16);
  gtk_widget_set_margin_bottom(box, 16);
  const std::string link = Glib::Markup::escape_text(kProjectUrl);
  GtkWidget* project = label("");
  gtk_label_set_markup(GTK_LABEL(project), (Glib::Markup::escape_text(str::historyProjectPage()) + ": <a href=\"" +
                                            link + "\">" + link + "</a>")
                                               .c_str());
  gtk_box_append(GTK_BOX(box), project);
  const std::string web = Glib::Markup::escape_text(kWebUrl);
  GtkWidget* web_version = label("");
  gtk_label_set_markup(GTK_LABEL(web_version), (Glib::Markup::escape_text(str::historyWebVersion()) + ": <a href=\"" +
                                                web + "\">" + web + "</a>")
                                                   .c_str());
  gtk_box_append(GTK_BOX(box), web_version);
  for (const char* paragraph : str::historyParagraphs()) gtk_box_append(GTK_BOX(box), label(paragraph));
  gtk_box_append(GTK_BOX(box), label(str::historyEnhancements(), {"heading"}));
  for (const char* item : str::historyEnhancementItems()) {
    gtk_box_append(GTK_BOX(box), label(std::string("• ") + item));
  }
  GtkWidget* scrolled = gtk_scrolled_window_new();
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), box);
  AdwDialog* dialog = sheet(str::historyTitle(), scrolled, kDetailsWidth, kDetailsHeight);
  // the link taking the first focus would show as selected
  gtk_widget_set_focusable(scrolled, TRUE);
  adw_dialog_set_focus(dialog, scrolled);
  adw_dialog_present(dialog, parent);
}

// MARK: Library files

using Contents = std::function<std::optional<std::string>()>;

bool write_file(GFile* file, const std::string& text) {
  GError* error = nullptr;
  if (g_file_replace_contents(file, text.data(), text.size(), nullptr, FALSE, G_FILE_CREATE_REPLACE_DESTINATION,
                              nullptr, nullptr, &error)) {
    return true;
  }
  std::cerr << "jmgtk: could not save the file: " << error->message << "\n";
  g_error_free(error);
  return false;
}

// A save waiting for its file dialog: what to write, and the row it was asked from, to tell of a failure
struct PendingSave {
  Contents contents;
  GtkWidget* row;
  ~PendingSave() { g_object_unref(row); }
};

// Tells of a file not saved in a toast over the window the row is in
void tell_not_saved(GtkWidget* row) {
  GtkWidget* toasts = gtk_widget_get_ancestor(row, ADW_TYPE_TOAST_OVERLAY);
  if (toasts) adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(toasts), adw_toast_new(str::aboutSaveFailed()));
}

// Asks where to save a file named `name`, then saves what `contents` gives
void save_as(GtkWidget* row, const char* title, const char* name, Contents contents) {
  GtkFileDialog* dialog = gtk_file_dialog_new();
  gtk_file_dialog_set_title(dialog, title);
  gtk_file_dialog_set_initial_name(dialog, name);
  GtkRoot* root = gtk_widget_get_root(row);
  gtk_file_dialog_save(
      dialog, GTK_IS_WINDOW(root) ? GTK_WINDOW(root) : nullptr, nullptr,
      +[](GObject* source, GAsyncResult* result, gpointer data) {
        std::unique_ptr<PendingSave> pending(static_cast<PendingSave*>(data));
        GError* error = nullptr;
        GFile* file = gtk_file_dialog_save_finish(GTK_FILE_DIALOG(source), result, &error);
        if (!file) {
          if (!g_error_matches(error, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_DISMISSED)) {
            std::cerr << "jmgtk: " << error->message << "\n";
            tell_not_saved(pending->row);
          }
          g_clear_error(&error);
          return;
        }
        const auto text = pending->contents();
        if (!text || !write_file(file, *text)) tell_not_saved(pending->row);
        g_object_unref(file);
      },
      new PendingSave{std::move(contents), GTK_WIDGET(g_object_ref(row))});
  g_object_unref(dialog);
}

// One of the original files in the app's resources
std::optional<std::string> original(const char* name) {
  GError* error = nullptr;
  GBytes* bytes = g_resources_lookup_data((std::string(kOriginals) + name).c_str(), G_RESOURCE_LOOKUP_FLAGS_NONE,
                                          &error);
  if (!bytes) {
    std::cerr << "jmgtk: " << error->message << "\n";
    g_error_free(error);
    return std::nullopt;
  }
  gsize size = 0;
  const auto* data = static_cast<const char*>(g_bytes_get_data(bytes, &size));
  std::string text(data, size);
  g_bytes_unref(bytes);
  return text;
}
}  // namespace

void add_about_sections(GtkWidget* page) {
  GtkWidget* intro = add_group(page);
  add_row(intro, text_row({label(str::aboutTagline())}));
  add_row(intro, button_row(str::historyTitle(), "info-outline-symbolic", show_details));

  GtkWidget* authors = add_group(page, str::aboutAuthors());
  const std::pair<const char*, const char*> people[] = {
      {"Per Johan Groland", str::aboutRoleJmlib()},
      {"Ken Matsuoka", str::aboutRoleJuggleMaster()},
      {"Brian Apps", str::aboutRoleJuggleSaver()},
      {"Gary Briggs (Chunky Kibbles)", str::aboutRoleJmdlx()},
  };
  for (const auto& [name, role] : people) {
    add_row(authors, text_row({label(name), label(role, {"caption", "dim-label"})}));
  }

  GtkWidget* contributors = add_group(page, str::aboutContributors());
  add_row(contributors, text_row({label(std::string(str::aboutContributorsNote()) + ":", {"caption", "dim-label"}),
                                  label(joined(kContributors, ", "))}));

  GtkWidget* patterns = add_group(page, str::aboutPatterns());
  const std::string lines[] = {
      std::string(str::aboutJmLibrary()) + " " + joined(kJuggleMasterPatternAuthors, ", ") + ".",
      std::string(str::aboutJsLibrary()) + " " + joined(kJuggleSaverPatternAuthors, ", ") + ".",
      std::string(str::aboutPassingPatterns()) + " Per Johan Groland.",
      std::string(str::aboutPassingSources()) + " " + joined(kPassingSources, "; ") + ". " +
          str::aboutPassingSourcesNote(),
  };
  for (const std::string& line : lines) add_row(patterns, text_row({label(line)}));

  GtkWidget* copyright = add_group(page, str::aboutCopyright());
  const std::string copyrights[] = {
      "JuggleMaster 1.60 © 1995–1996 Ken Matsuoka",
      "JuggleSaver, Juggler3D © 2005–2008 Brian Apps",
      "jmlib © 2000–2008, 2025–2026 Per Johan Groland, © 2003 Gary Briggs",
      "JMDlx © 2002–2008 Per Johan Groland, © 2003–2004 Gary Briggs",
      std::string(str::aboutCopyrightApps()) + " © 2025–2026 Per Johan Groland",
      std::string(str::aboutCopyrightPatterns()) + " © 1999 Isaac Orr",
      "gltrackball © 2002, 2005 Jamie Zawinski; trackball © 1993, 1994 Silicon Graphics, Inc.",
  };
  for (const std::string& line : copyrights) add_row(copyright, text_row({label(line, {"caption"})}));
  add_row(copyright, text_row({label(str::aboutLicense(), {"caption", "dim-label"})}));
}

void add_library_files(GtkWidget* page, const Library* library) {
  GtkWidget* files = add_group(page, str::aboutLibraryFiles());
  add_row(files, text_row({label(std::string(str::aboutLibraryFilesNote()) + ":", {"caption", "dim-label"})}));
  struct File {
    const char* title;
    const char* name;
    Contents contents;
  };
  std::vector<File> offered;
  if (library) {
    offered.push_back({str::aboutExportJm(), "patterns.jm", [library] { return std::optional(library->export_jm()); }});
    offered.push_back(
        {str::aboutExportJs(), "moresites.txt", [library] { return std::optional(library->export_js()); }});
  }
  offered.push_back({str::aboutOriginalJm(), "patterns-original.jm", [] { return original("patterns.jm"); }});
  offered.push_back({str::aboutOriginalJs(), "moresites-original.txt", [] { return original("moresites.txt"); }});
  for (File& file : offered) {
    add_row(files, button_row(file.title, "document-save-symbolic",
                              [title = file.title, name = file.name, contents = std::move(file.contents)](GtkWidget* row) {
                                save_as(row, title, name, contents);
                              }));
  }
}

void show_about(GtkWidget* parent) {
  GtkWidget* page = adw_preferences_page_new();
  add_about_sections(page);
  adw_dialog_present(sheet(str::aboutApp(), page, kAboutWidth, kAboutHeight), parent);
}
