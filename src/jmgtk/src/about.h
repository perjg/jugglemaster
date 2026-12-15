// About (Apple: About.swift, web: AboutTabContent.tsx): who made JuggleMaster and its patterns, the Details text,
// and the library's files.
#pragma once

#include <gtk/gtk.h>

class Library;

// AboutSections, as groups of an AdwPreferencesPage: the tagline with Details, the authors, the contributors, the
// patterns' sources and the copyrights
void add_about_sections(GtkWidget* page);
// LibraryFilesSection, as a group of an AdwPreferencesPage: the library in the classic file formats and the original
// files it was made from, each saved through a file dialog; the exports need the library
void add_library_files(GtkWidget* page, const Library* library);
// The About JuggleMaster dialog: AboutSections (the Mac app's About window)
void show_about(GtkWidget* parent);
