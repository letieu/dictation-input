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
    global_time += 0.05;
    gtk_widget_queue_draw(win);
    return TRUE;
}

/* helper to draw a glowing orb */
static void draw_orb(cairo_t *cr, double x, double y, double r, double red, double green, double blue, double alpha) {
    cairo_pattern_t *pat = cairo_pattern_create_radial(x, y, 0, x, y, r);
    cairo_pattern_add_color_stop_rgba(pat, 0.0, red, green, blue, alpha);
    cairo_pattern_add_color_stop_rgba(pat, 1.0, red, green, blue, 0.0);
    cairo_set_source(cr, pat);
    cairo_arc(cr, x, y, r, 0, 2 * M_PI);
    cairo_fill(cr);
    cairo_pattern_destroy(pat);
}

/* draw the siri-like blob */
static gboolean on_draw(GtkWidget *widget, cairo_t *cr, gpointer data) {
    (void)data;
    GtkAllocation allocation;
    gtk_widget_get_allocation(widget, &allocation);
    int width = allocation.width;
    int height = allocation.height;
    double cx = width / 2.0;
    double cy = height / 2.0;
    double min_dim = MIN(width, height);
    double base_radius = min_dim * 0.2; // Reduced from 0.25 to prevent clipping

    // Clear background with transparency
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(cr, 0, 0, 0, 0);
    cairo_paint(cr);

    // Use OVER blending for maximum compatibility, but with high-vibrancy colors
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);

    // 1. Cyan/Blue Orb (Orbiting)
    double off_x1 = cos(global_time * 1.3) * (base_radius * 0.5);
    double off_y1 = sin(global_time * 1.1) * (base_radius * 0.5);
    draw_orb(cr, cx + off_x1, cy + off_y1, base_radius * 1.8, 0.0, 0.8, 1.0, 0.4);

    // 2. Purple/Pink Orb (Orbiting opposite)
    double off_x2 = cos(global_time * 0.9 + M_PI) * (base_radius * 0.6);
    double off_y2 = sin(global_time * 1.2 + M_PI) * (base_radius * 0.6);
    draw_orb(cr, cx + off_x2, cy + off_y2, base_radius * 1.6, 0.9, 0.1, 1.0, 0.4);

    // 3. Deep Blue Orb (Slower movement)
    double off_x3 = cos(global_time * 0.5) * (base_radius * 0.3);
    double off_y3 = sin(global_time * 0.7) * (base_radius * 0.3);
    draw_orb(cr, cx + off_x3, cy + off_y3, base_radius * 2.0, 0.1, 0.3, 1.0, 0.3);

    // 4. Central White/Blue Core (Blinking/Pulsing)
    double pulse = (sin(global_time * 2.5) + 1.0) / 2.0; 
    double core_r = base_radius * (0.7 + pulse * 0.2);
    draw_orb(cr, cx, cy, core_r, 1.0, 1.0, 1.0, 0.7);

    return FALSE;
}

int main(int argc, char **argv) {
    gtk_init(&argc, &argv);

    /* window setup */
    win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_decorated(GTK_WINDOW(win), FALSE);
    // CRITICAL: Use set_size_request to force the layer shell to give us space
    gtk_widget_set_size_request(win, 400, 400); 
    gtk_widget_set_app_paintable(win, TRUE);

    /* visual setup for transparency */
    GdkScreen *screen = gtk_widget_get_screen(win);
    GdkVisual *visual = gdk_screen_get_rgba_visual(screen);
    if (visual && gdk_screen_is_composited(screen)) {
        gtk_widget_set_visual(win, visual);
    }

    /* layer-shell setup */
    gtk_layer_init_for_window(GTK_WINDOW(win));
    gtk_layer_set_layer(GTK_WINDOW(win), GTK_LAYER_SHELL_LAYER_TOP);
    
    // Position it at the bottom center
    gtk_layer_set_anchor(GTK_WINDOW(win), GTK_LAYER_SHELL_EDGE_BOTTOM, TRUE);
    gtk_layer_set_anchor(GTK_WINDOW(win), GTK_LAYER_SHELL_EDGE_LEFT, FALSE);
    gtk_layer_set_anchor(GTK_WINDOW(win), GTK_LAYER_SHELL_EDGE_RIGHT, FALSE);
    gtk_layer_set_anchor(GTK_WINDOW(win), GTK_LAYER_SHELL_EDGE_TOP, FALSE);
    
    // Add margin from the bottom edge
    gtk_layer_set_margin(GTK_WINDOW(win), GTK_LAYER_SHELL_EDGE_BOTTOM, 40);

    // Disable keyboard focus
    gtk_layer_set_keyboard_mode(GTK_WINDOW(win), GTK_LAYER_SHELL_KEYBOARD_MODE_NONE);

    /* signals */
    g_signal_connect(G_OBJECT(win), "draw", G_CALLBACK(on_draw), NULL);
    signal(SIGTERM, handle_signal);
    signal(SIGINT, handle_signal);

    gtk_widget_show_all(win);

    /* animation loop */
    g_timeout_add(16, animate, NULL); // ~60 FPS

    gtk_main();
    return 0;
}
