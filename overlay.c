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

// Audio buffer for waveform history
#define WAVE_HISTORY 64
static double wave_history[WAVE_HISTORY] = {0};
static int wave_index = 0;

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

    static const pa_buffer_attr ba = {
        .maxlength = (uint32_t) -1,
        .tlength = (uint32_t) -1,
        .prebuf = (uint32_t) -1,
        .minreq = (uint32_t) -1,
        .fragsize = 384
    };

    int error;
    pa_simple *s = pa_simple_new(NULL, "Dictation Overlay", PA_STREAM_RECORD, NULL, "Visualization", &ss, NULL, &ba, &error);
    
    if (!s) {
        fprintf(stderr, "pa_simple_new() failed: %s\n", pa_strerror(error));
        return NULL;
    }

    int16_t buf[384]; 
    double max_seen = 0.1;

    while (keep_running) {
        if (pa_simple_read(s, buf, sizeof(buf), &error) < 0) {
            fprintf(stderr, "pa_simple_read() failed: %s\n", pa_strerror(error));
            break;
        }

        double sum = 0.0;
        for (size_t i = 0; i < sizeof(buf)/sizeof(int16_t); i++) {
            double sample = (double)buf[i] / 32768.0;
            sum += sample * sample;
        }
        double rms = sqrt(sum / (sizeof(buf)/sizeof(int16_t)));
        
        max_seen *= 0.995;
        if (rms > max_seen) max_seen = rms;
        if (max_seen < 0.01) max_seen = 0.01;

        double level = (rms / max_seen);
        level = pow(level, 0.7) * 1.5;

        double final_level = rms * 20.0; 
        double result = (level * 0.7) + (final_level * 0.3);

        if (result > 1.0) result = 1.0;
        if (result < 0.0) result = 0.0;

        target_amplitude = result;
        
        // Store in history
        wave_history[wave_index] = result;
        wave_index = (wave_index + 1) % WAVE_HISTORY;
    }

    pa_simple_free(s);
    return NULL;
}

/* smooth animation loop */
static gboolean animate(gpointer data) {
    (void)data;
    global_time += 0.05;

    if (target_amplitude > current_amplitude) {
        current_amplitude += (target_amplitude - current_amplitude) * 0.85;
    } else {
        current_amplitude += (target_amplitude - current_amplitude) * 0.18;
    }

    gtk_widget_queue_draw(win);
    return TRUE;
}

/* draw the waveform visualization */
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

    // --- SOUNDWAVE VISUALIZATION ---
    
    int num_bars = 32;
    double bar_spacing = width * 0.8 / num_bars;
    double start_x = cx - (num_bars * bar_spacing) / 2.0;
    double max_height = height * 0.6;
    
    // Draw bars from center outward
    for (int i = 0; i < num_bars; i++) {
        // Get amplitude from history (mirror from center)
        int center_offset = abs(i - num_bars / 2);
        int history_idx = (wave_index - center_offset - 1 + WAVE_HISTORY) % WAVE_HISTORY;
        double amplitude = wave_history[history_idx];
        
        // Add some movement
        double wave_offset = sin(global_time * 2.0 + i * 0.3) * 0.15;
        amplitude = amplitude * (1.0 + wave_offset);
        
        // Bar dimensions
        double bar_height = (amplitude * max_height) + (max_height * 0.05); // minimum height
        double bar_width = bar_spacing * 0.7;
        double x = start_x + i * bar_spacing;
        double y = cy - bar_height / 2.0;
        
        // Color gradient based on position and amplitude
        double pos_ratio = (double)i / num_bars;
        double hue_r = 0.2 + pos_ratio * 0.5 + amplitude * 0.3;
        double hue_g = 0.5 + sin(pos_ratio * M_PI) * 0.3;
        double hue_b = 1.0 - pos_ratio * 0.3;
        double alpha = 0.7 + amplitude * 0.3;
        
        // Draw bar with rounded caps
        cairo_set_source_rgba(cr, hue_r, hue_g, hue_b, alpha);
        cairo_set_line_width(cr, bar_width);
        cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        
        cairo_move_to(cr, x, cy - bar_height / 2.0);
        cairo_line_to(cr, x, cy + bar_height / 2.0);
        cairo_stroke(cr);
        
        // Add glow effect for active bars
        if (amplitude > 0.3) {
            cairo_set_source_rgba(cr, hue_r, hue_g, hue_b, (amplitude - 0.3) * 0.4);
            cairo_set_line_width(cr, bar_width * 2.0);
            cairo_move_to(cr, x, cy - bar_height / 2.0);
            cairo_line_to(cr, x, cy + bar_height / 2.0);
            cairo_stroke(cr);
        }
    }
    
    // Optional: Add central glow when speaking
    if (current_amplitude > 0.2) {
        cairo_pattern_t *pat = cairo_pattern_create_radial(cx, cy, 0, cx, cy, 80);
        cairo_pattern_add_color_stop_rgba(pat, 0.0, 0.4, 0.7, 1.0, (current_amplitude - 0.2) * 0.3);
        cairo_pattern_add_color_stop_rgba(pat, 1.0, 0.4, 0.7, 1.0, 0.0);
        cairo_set_source(cr, pat);
        cairo_paint(cr);
        cairo_pattern_destroy(pat);
    }

    return FALSE;
}

int main(int argc, char **argv) {
    gtk_init(&argc, &argv);

    win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_decorated(GTK_WINDOW(win), FALSE);
    gtk_widget_set_size_request(win, 400, 200); 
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
