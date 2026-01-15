#include <gtk-layer-shell.h>
#include <gtk/gtk.h>
#include <gdk/gdk.h>
#include <signal.h>
#include <math.h>

static GtkWidget *win;
static double global_time = 0.0;

/* clean exit */
static void handle_signal(int sig) {
    (void)sig;
    gtk_main_quit();
}

/* smooth animation loop */
static gboolean animate(gpointer data) {
    (void)data;
    global_time += 0.06;
    gtk_widget_queue_draw(win);
    return TRUE;
}

/* draw the minimal loading animation */
static gboolean on_draw(GtkWidget *widget, cairo_t *cr, gpointer data) {
    (void)data;
    GtkAllocation allocation;
    gtk_widget_get_allocation(widget, &allocation);
    int width = allocation.width;
    int height = allocation.height;
    double cx = width / 2.0;
    double cy = height / 2.0;
    
    // Clear background
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(cr, 0, 0, 0, 0);
    cairo_paint(cr);
    
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
    
    // --- MINIMAL BREATHING CIRCLE ---
    
    // Smooth breathing animation
    double breathe = (sin(global_time * 1.5) + 1.0) / 2.0; // 0 to 1
    double radius = 30.0 + breathe * 15.0;
    
    // Draw outer glow ring
    cairo_set_line_width(cr, 3.0);
    cairo_set_source_rgba(cr, 0.4, 0.7, 1.0, 0.3 + breathe * 0.2);
    cairo_arc(cr, cx, cy, radius * 1.2, 0, 2 * M_PI);
    cairo_stroke(cr);
    
    // Draw main circle with gradient
    cairo_pattern_t *pat = cairo_pattern_create_radial(cx, cy, 0, cx, cy, radius);
    cairo_pattern_add_color_stop_rgba(pat, 0.0, 0.6, 0.85, 1.0, 0.7);
    cairo_pattern_add_color_stop_rgba(pat, 0.7, 0.4, 0.7, 1.0, 0.4);
    cairo_pattern_add_color_stop_rgba(pat, 1.0, 0.3, 0.6, 0.9, 0.0);
    cairo_set_source(cr, pat);
    cairo_arc(cr, cx, cy, radius, 0, 2 * M_PI);
    cairo_fill(cr);
    cairo_pattern_destroy(pat);
    
    // Rotating arc (partial circle)
    double arc_start = global_time * 2.0;
    double arc_length = M_PI * 0.6; // 108 degrees
    
    cairo_set_line_width(cr, 4.0);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    
    // Gradient for the arc
    cairo_pattern_t *arc_pat = cairo_pattern_create_linear(
        cx - radius, cy, 
        cx + radius, cy
    );
    cairo_pattern_add_color_stop_rgba(arc_pat, 0.0, 0.5, 0.8, 1.0, 0.4);
    cairo_pattern_add_color_stop_rgba(arc_pat, 0.5, 0.7, 0.9, 1.0, 0.9);
    cairo_pattern_add_color_stop_rgba(arc_pat, 1.0, 0.8, 0.6, 1.0, 0.4);
    
    cairo_set_source(cr, arc_pat);
    cairo_arc(cr, cx, cy, radius * 1.35, arc_start, arc_start + arc_length);
    cairo_stroke(cr);
    cairo_pattern_destroy(arc_pat);
    
    return FALSE;
}

int main(int argc, char **argv) {
    gtk_init(&argc, &argv);
    
    win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_decorated(GTK_WINDOW(win), FALSE);
    gtk_widget_set_size_request(win, 200, 200); 
    gtk_widget_set_app_paintable(win, TRUE);
    
    GdkScreen *screen = gtk_widget_get_screen(win);
    GdkVisual *visual = gdk_screen_get_rgba_visual(screen);
    if (visual && gdk_screen_is_composited(screen)) {
        gtk_widget_set_visual(win, visual);
    }
    
    gtk_layer_init_for_window(GTK_WINDOW(win));
    gtk_layer_set_layer(GTK_WINDOW(win), GTK_LAYER_SHELL_LAYER_TOP);
    gtk_layer_set_anchor(GTK_WINDOW(win), GTK_LAYER_SHELL_EDGE_BOTTOM, TRUE);
    gtk_layer_set_margin(GTK_WINDOW(win), GTK_LAYER_SHELL_EDGE_BOTTOM, 40);
    gtk_layer_set_keyboard_mode(GTK_WINDOW(win), GTK_LAYER_SHELL_KEYBOARD_MODE_NONE);
    
    g_signal_connect(G_OBJECT(win), "draw", G_CALLBACK(on_draw), NULL);
    signal(SIGTERM, handle_signal);
    signal(SIGINT, handle_signal);
    
    gtk_widget_show_all(win);
    g_timeout_add(16, animate, NULL);
    gtk_main();
    
    return 0;
}
