// Web apps lesson 2: a web server in the app, with CivetWeb.
//
// api/values   the newest measurement
// api/history  the last minute
// api/live     each new measurement, as soon as it's there (server-sent events)
//
// The server listens on 127.0.0.1 only. The camera's web server checks the
// login and forwards the requests (reverseProxy in the manifest).

#include <civetweb.h>
#include <glib-unix.h>
#include <glib.h>
#include <jansson.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>

#define APP_NAME    "web_civet"
#define PORT        "2311"
#define API         "/local/" APP_NAME "/api"
#define HISTORY     60  // measurements, one a second
#define MAX_VIEWERS 10  // live answers at the same time; each one keeps a thread

typedef struct {
    gint64 time;  // Unix time, seconds
    double load;  // processes that want the CPU, average over a minute
    int memory;   // MB available
} Values;

typedef struct {
    GMutex lock;    // CivetWeb calls the handlers on its own threads
    GCond changed;  // there is a new measurement, or the app stops
    Values history[HISTORY];
    int count;        // measurements in history
    unsigned number;  // of the newest measurement: 1, 2, 3...
    int viewers;      // live answers now
    gboolean stopping;
} App;

static Values measure(void) {
    Values values = {.time = g_get_real_time() / G_USEC_PER_SEC};
    char* text    = NULL;
    if (g_file_get_contents("/proc/loadavg", &text, NULL, NULL)) {
        values.load = g_ascii_strtod(text, NULL);
        g_free(text);
    }
    if (g_file_get_contents("/proc/meminfo", &text, NULL, NULL)) {
        const char* line = strstr(text, "MemAvailable:");
        values.memory    = line ? atoi(line + strlen("MemAvailable:")) / 1024 : 0;
        g_free(text);
    }
    return values;
}

// Every second, on the main loop.
static gboolean on_second(gpointer user_data) {
    App* app      = user_data;
    Values values = measure();

    g_mutex_lock(&app->lock);
    if (app->count == HISTORY) {  // full: forget the oldest
        memmove(app->history, app->history + 1, sizeof(Values) * (HISTORY - 1));
        app->count--;
    }
    app->history[app->count++] = values;
    app->number++;
    g_cond_broadcast(&app->changed);  // wakes every on_live()
    g_mutex_unlock(&app->lock);
    return G_SOURCE_CONTINUE;
}

static json_t* to_json(const Values* values) {
    return json_pack("{s:I, s:f, s:i}", "time", (json_int_t)values->time, "load", values->load, "memory",
                     values->memory);
}

// The JSON as text, and frees the JSON. Free the text with free().
static char* to_text(json_t* json) {
    char* text = json_dumps(json, JSON_COMPACT | JSON_REAL_PRECISION(4));
    json_decref(json);
    return text;
}

static int send_json(struct mg_connection* connection, json_t* json) {
    char* text = to_text(json);
    mg_send_http_ok(connection, "application/json", (long long)strlen(text));
    mg_write(connection, text, strlen(text));
    free(text);
    return 200;  // tells CivetWeb that the request has been answered
}

// These addresses only answer questions. FALSE after refusing another method.
static gboolean is_get(struct mg_connection* connection) {
    if (g_str_equal(mg_get_request_info(connection)->request_method, "GET")) {
        return TRUE;
    }
    mg_send_http_error(connection, 405, "Use GET");
    return FALSE;
}

static int on_values(struct mg_connection* connection, void* user_data) {
    App* app = user_data;
    if (!is_get(connection)) {
        return 405;
    }
    g_mutex_lock(&app->lock);
    Values newest = app->history[app->count - 1];
    g_mutex_unlock(&app->lock);
    return send_json(connection, to_json(&newest));
}

static int on_history(struct mg_connection* connection, void* user_data) {
    App* app = user_data;
    if (!is_get(connection)) {
        return 405;
    }
    json_t* list = json_array();
    g_mutex_lock(&app->lock);
    for (int i = 0; i < app->count; i++) {
        json_array_append_new(list, to_json(&app->history[i]));
    }
    g_mutex_unlock(&app->lock);
    return send_json(connection, list);
}

// Waits for a measurement the viewer hasn't had yet. FALSE when the app stops.
static gboolean next_values(App* app, unsigned* sent, Values* values) {
    g_mutex_lock(&app->lock);
    while (app->number == *sent && !app->stopping) {
        g_cond_wait(&app->changed, &app->lock);  // unlocks while it waits
    }
    *sent           = app->number;
    *values         = app->history[app->count - 1];
    gboolean go_on = !app->stopping;
    g_mutex_unlock(&app->lock);
    return go_on;
}

// Counts the viewers up or down. FALSE when there are too many.
static gboolean count_viewer(App* app, int change) {
    g_mutex_lock(&app->lock);
    gboolean ok = app->viewers + change <= MAX_VIEWERS;
    if (ok) {
        app->viewers += change;
        syslog(LOG_INFO, "Live viewers: %d", app->viewers);
    }
    g_mutex_unlock(&app->lock);
    return ok;
}

// An answer without an end: a line "data: ..." for each measurement.
static int on_live(struct mg_connection* connection, void* user_data) {
    App* app = user_data;
    if (!is_get(connection)) {
        return 405;
    }
    if (!count_viewer(app, +1)) {
        mg_send_http_error(connection, 503, "Too many viewers");
        return 503;
    }
    int written = mg_printf(connection,
                            "HTTP/1.1 200 OK\r\n"
                            "Content-Type: text/event-stream\r\n"
                            "Cache-Control: no-store\r\n"
                            "Connection: close\r\n"
                            "\r\n");
    unsigned sent = 0;
    Values values;
    // Writing fails once the browser has gone.
    while (written > 0 && next_values(app, &sent, &values)) {
        char* text = to_text(to_json(&values));
        written    = mg_printf(connection, "data: %s\n\n", text);
        free(text);
    }
    count_viewer(app, -1);
    return 200;
}

static gboolean on_signal(gpointer loop) {
    g_main_loop_quit(loop);
    return G_SOURCE_REMOVE;
}

int main(void) {
    openlog(APP_NAME, LOG_PID, LOG_USER);
    static App app;   // all zero: the lock needs no other start value
    on_second(&app);  // so there is always a measurement

    const char* options[] = {"listening_ports", "127.0.0.1:" PORT, "num_threads", "15",
                             "request_timeout_ms", "10000",
                             // Empty: no other website may use this API. CivetWeb
                             // allows all of them unless you say so.
                             "access_control_allow_origin", "", "access_control_allow_methods", "",
                             "access_control_allow_headers", "", NULL};
    struct mg_callbacks callbacks = {0};
    mg_init_library(0);
    struct mg_context* server = mg_start(&callbacks, NULL, options);
    if (!server) {
        syslog(LOG_ERR, "Could not listen on port " PORT);
        return EXIT_FAILURE;  // the camera starts the app again (runMode respawn)
    }
    // The $ is the end of the address: api/values/more isn't found.
    mg_set_request_handler(server, API "/values$", on_values, &app);
    mg_set_request_handler(server, API "/history$", on_history, &app);
    mg_set_request_handler(server, API "/live$", on_live, &app);
    syslog(LOG_INFO, "Listening on 127.0.0.1:" PORT);

    GMainLoop* loop = g_main_loop_new(NULL, FALSE);
    g_timeout_add_seconds(1, on_second, &app);
    g_unix_signal_add(SIGTERM, on_signal, loop);
    g_main_loop_run(loop);
    g_main_loop_unref(loop);

    // Let the live answers end: mg_stop() waits for their threads.
    g_mutex_lock(&app.lock);
    app.stopping = TRUE;
    g_cond_broadcast(&app.changed);
    g_mutex_unlock(&app.lock);
    mg_stop(server);
    mg_exit_library();
    syslog(LOG_INFO, "Stopped");
    return EXIT_SUCCESS;
}
