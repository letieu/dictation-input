#include <gtk-layer-shell.h>
#include <gtk/gtk.h>
#include <gdk/gdk.h>
#include <signal.h>
#include <math.h>
#include <pthread.h>
#include <pulse/simple.h>
#include <pulse/error.h>

static GtkWidget *win;
static double global_time = 0.0;

// Audio state
static volatile double target_amplitude = 0.0;
static double current_amplitude = 0.0;
static pthread_t audio_thread;
static gboolean keep_running = TRUE;

/* clean exit */
static void handle_signal(int sig) {
    (void)sig;
    keep_running = FALSE;
    gtk_main_quit();
}

/* Audio Capture Thread */
static void* audio_capture_loop(void* arg) {
    (void)arg;
    
    static const pa_sample_spec ss = {
        .format = PA_SAMPLE_S16LE,
        .rate = 44100,
        .channels = 1
    };

    // Low latency configuration
    static const pa_buffer_attr ba = {
        .maxlength = (uint32_t) -1,
        .tlength = (uint32_t) -1,
        .prebuf = (uint32_t) -1,
        .minreq = (uint32_t) -1,
        .fragsize = 384 // ~8.7ms latency (very fast updates)
    };

    int error;
    pa_simple *s = pa_simple_new(NULL, "Dictation Overlay", PA_STREAM_RECORD, NULL, "Visualization", &ss, NULL, &ba, &error);
    
    if (!s) {
        fprintf(stderr, "pa_simple_new() failed: %s\n", pa_strerror(error));
        return NULL;
    }

    // Small buffer matching the fragsize for minimum blocking
    int16_t buf[384]; 
    double max_seen = 0.1; // Baseline for AGC

    while (keep_running) {
        if (pa_simple_read(s, buf, sizeof(buf), &error) < 0) {
            fprintf(stderr, "pa_simple_read() failed: %s\n", pa_strerror(error));
            break;
        }

        // Calculate RMS amplitude
        double sum = 0.0;
        for (size_t i = 0; i < sizeof(buf)/sizeof(int16_t); i++) {
            double sample = (double)buf[i] / 32768.0;
            sum += sample * sample;
        }
        double rms = sqrt(sum / (sizeof(buf)/sizeof(int16_t)));
        
        // --- AGC Logic ---
        max_seen *= 0.995; // Decay adaptation
        if (rms > max_seen) max_seen = rms;
        if (max_seen < 0.01) max_seen = 0.01;

        double level = (rms / max_seen);
        level = pow(level, 0.7) * 1.5; // Non-linear boost

        // Base sensitivity
        double final_level = rms * 20.0; 
        
        // Blend
        double result = (level * 0.7) + (final_level * 0.3);

        if (result > 1.0) result = 1.0;
        if (result < 0.0) result = 0.0;

        target_amplitude = result;
    }

    pa_simple_free(s);
    return NULL;
}

/* smooth animation loop */
static gboolean animate(gpointer data) {
    (void)data;
    global_time += 0.05 + (current_amplitude * 0.1); 

    // --- Fast Attack / Slow Decay ---
    // This removes the "lag" feeling by reacting instantly to volume increases
    if (target_amplitude > current_amplitude) {
        // Attack: 0.7 (Very fast jump)
        current_amplitude += (target_amplitude - current_amplitude) * 0.7;
    } else {
        // Decay: 0.2 (Smooth falloff)
        current_amplitude += (target_amplitude - current_amplitude) * 0.2;
    }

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

/* draw the recording animation */
static gboolean on_draw(GtkWidget *widget, cairo_t *cr, gpointer data) {
    (void)data;
    GtkAllocation allocation;
    gtk_widget_get_allocation(widget, &allocation);
    int width = allocation.width;
    int height = allocation.height;
    double cx = width / 2.0;
    double cy = height / 2.0;
    double min_dim = MIN(width, height);
    
    // Dynamic base radius based on volume
    double base_radius = min_dim * (0.15 + current_amplitude * 0.15);

    // Clear background
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(cr, 0, 0, 0, 0);
    cairo_paint(cr);

    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);

    // --- RECORDING ANIMATION (Siri Orbs) ---
    double movement_scale = 1.0 + current_amplitude * 1.5;

    // 1. Cyan Layer
    double off_x1 = cos(global_time * 1.3) * (base_radius * 0.5 * movement_scale);
    double off_y1 = sin(global_time * 1.1) * (base_radius * 0.5 * movement_scale);
    draw_orb(cr, cx + off_x1, cy + off_y1, base_radius * 1.8, 0.0, 0.8, 1.0, 0.4);

    // 2. Purple/Pink Layer
    double off_x2 = cos(global_time * 0.9 + M_PI) * (base_radius * 0.6 * movement_scale);
    double off_y2 = sin(global_time * 1.2 + M_PI) * (base_radius * 0.6 * movement_scale);
    draw_orb(cr, cx + off_x2, cy + off_y2, base_radius * 1.6, 0.9, 0.1, 1.0, 0.4);

    // 3. Deep Blue Layer
    double off_x3 = cos(global_time * 0.5) * (base_radius * 0.3 * movement_scale);
    double off_y3 = sin(global_time * 0.7) * (base_radius * 0.3 * movement_scale);
    draw_orb(cr, cx + off_x3, cy + off_y3, base_radius * 2.0, 0.1, 0.3, 1.0, 0.3);

    // 4. Core (Pulses heavily with voice)
    double pulse = (sin(global_time * 2.5) + 1.0) / 2.0; 
    double core_r = base_radius * (0.7 + pulse * 0.2 + current_amplitude * 0.3);
    draw_orb(cr, cx, cy, core_r, 1.0, 1.0, 1.0, 0.7 + current_amplitude * 0.3);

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

    if (pthread_create(&audio_thread, NULL, audio_capture_loop, NULL) != 0) {
        fprintf(stderr, "Failed to create audio thread\n");
    }

    gtk_widget_show_all(win);
    g_timeout_add(16, animate, NULL);
    gtk_main();
    
    keep_running = FALSE;
    pthread_join(audio_thread, NULL);
    
    return 0;
}
