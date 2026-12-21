#pragma once

#include <adwaita.h>

// A dialog with a header bar over `content`, which scrolls
inline AdwDialog* make_dialog(const char* title, GtkWidget* content, int width, int height) {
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
