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

/* draw the pulsing dots animation */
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

    // --- TRANSCRIBING ANIMATION (Three Pulsing Dots) ---
    double dot_spacing = 25.0;
    double max_dot_radius = 6.0;

    for (int i = 0; i < 3; i++) {
        // Calculate a wave for each dot with a phase offset
        // i=0 -> offset 0, i=1 -> offset 1.5, i=2 -> offset 3.0
        double dot_time = global_time * 5.0 - (i * 1.5);
        double pulse = (sin(dot_time) + 1.0) / 2.0; // 0..1
        
        double x = cx + (i - 1) * dot_spacing; // Center, Left, Right
        double y = cy;
        
        // Draw the dot with pulsing opacity and slight scaling
        double radius = max_dot_radius * (0.8 + pulse * 0.4);
        double alpha = 0.2 + pulse * 0.8;
        
        cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, alpha);
        cairo_arc(cr, x, y, radius, 0, 2 * M_PI);
        cairo_fill(cr);
    }

    return FALSE;
}

int main(int argc, char **argv) {
    gtk_init(&argc, &argv);

    win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_decorated(GTK_WINDOW(win), FALSE);
    gtk_widget_set_size_request(win, 400, 400); 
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
