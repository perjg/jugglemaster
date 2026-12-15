#include "info.h"

#include <adwaita.h>

#include <string>

#include "model.h"
#include "strings.h"

void show_pattern_info(GtkWidget* parent, const Model& model) {
  GtkWidget* content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_widget_set_margin_start(content, 18);
  gtk_widget_set_margin_end(content, 18);
  gtk_widget_set_margin_top(content, 6);
  gtk_widget_set_margin_bottom(content, 18);

  GtkWidget* name = gtk_label_new(model.info_name().c_str());
  gtk_label_set_xalign(GTK_LABEL(name), 0);
  gtk_label_set_wrap(GTK_LABEL(name), TRUE);
  gtk_widget_add_css_class(name, "heading");
  gtk_box_append(GTK_BOX(content), name);

  for (const InfoItem& item : model.info_items()) {
    GtkWidget* row = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget* label = gtk_label_new(item.label.c_str());
    gtk_label_set_xalign(GTK_LABEL(label), 0);
    gtk_widget_add_css_class(label, "caption-heading");
    gtk_widget_add_css_class(label, "dim-label");
    gtk_box_append(GTK_BOX(row), label);
    GtkWidget* text = gtk_label_new(item.text.c_str());
    gtk_label_set_xalign(GTK_LABEL(text), 0);
    gtk_label_set_wrap(GTK_LABEL(text), TRUE);
    gtk_label_set_wrap_mode(GTK_LABEL(text), PANGO_WRAP_WORD_CHAR);
    gtk_label_set_selectable(GTK_LABEL(text), TRUE);
    if (item.code) {
      gtk_widget_add_css_class(text, "monospace");
      gtk_widget_add_css_class(text, "caption");
      GtkWidget* frame = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
      gtk_widget_add_css_class(frame, "card");
      gtk_widget_set_margin_top(text, 6);
      gtk_widget_set_margin_bottom(text, 6);
      gtk_widget_set_margin_start(text, 8);
      gtk_widget_set_margin_end(text, 8);
      gtk_box_append(GTK_BOX(frame), text);
      gtk_box_append(GTK_BOX(row), frame);
    } else {
      gtk_box_append(GTK_BOX(row), text);
    }
    gtk_box_append(GTK_BOX(content), row);
  }

  GtkWidget* scrolled = gtk_scrolled_window_new();
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scrolled), TRUE);
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), content);

  GtkWidget* view = adw_toolbar_view_new();
  adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(view), adw_header_bar_new());
  adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(view), scrolled);

  AdwDialog* dialog = adw_dialog_new();
  adw_dialog_set_title(dialog, str::infoTitle());
  // the Mac app's sheet's ideal size
  adw_dialog_set_content_width(dialog, 560);
  adw_dialog_set_content_height(dialog, 480);
  adw_dialog_set_child(dialog, view);
  // a selectable label taking the first focus would select all its text
  gtk_widget_set_focusable(scrolled, TRUE);
  adw_dialog_set_focus(dialog, scrolled);
  adw_dialog_present(dialog, parent);
}
