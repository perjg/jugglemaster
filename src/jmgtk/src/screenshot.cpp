#include "screenshot.h"

#include <gtk/gtk.h>

bool save_widget_png(Gtk::Widget& widget, const std::string& path, std::string& error) {
  GtkWidget* w = widget.gobj();
  GtkNative* native = gtk_widget_get_native(w);
  GskRenderer* renderer = native ? gtk_native_get_renderer(native) : nullptr;
  const int width = gtk_widget_get_width(w);
  const int height = gtk_widget_get_height(w);
  if (!renderer || width <= 0 || height <= 0) {
    error = "the window is not on screen";
    return false;
  }

  const float scale = static_cast<float>(gdk_surface_get_scale(gtk_native_get_surface(native)));
  GdkPaintable* paintable = gtk_widget_paintable_new(w);
  GtkSnapshot* snapshot = gtk_snapshot_new();
  gtk_snapshot_scale(snapshot, scale, scale);
  gdk_paintable_snapshot(paintable, GDK_SNAPSHOT(snapshot), width, height);
  GskRenderNode* node = gtk_snapshot_free_to_node(snapshot);
  g_object_unref(paintable);
  if (!node) {
    error = "the window drew nothing";
    return false;
  }

  const graphene_rect_t viewport = GRAPHENE_RECT_INIT(0, 0, width * scale, height * scale);
  GdkTexture* texture = gsk_renderer_render_texture(renderer, node, &viewport);
  gsk_render_node_unref(node);

  const bool saved = gdk_texture_save_to_png(texture, path.c_str());
  g_object_unref(texture);
  if (!saved) error = "could not write " + path;
  return saved;
}
