// Web apps lesson 3: the API behind the settings page in html/.
//
// api/history   GET   the last measurements
// api/live      GET   each new measurement (server-sent events, as in lesson 2)
// api/settings  GET   the settings
//               POST  new settings: all of them, or none if one is wrong

#include <axsdk/axparameter.h>
#include <civetweb.h>
#include <glib-unix.h>
#include <glib.h>
#include <jansson.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>

#define APP_NAME    "web_page"
#define PORT        "2312"
#define API         "/local/" APP_NAME "/api"
#define HISTORY     60  // measurements to remember
#define MAX_VIEWERS 10  // live answers at the same time; each one keeps a thread
#define MAX_BODY    1024  // bytes
#define MAX_NAME    40    // characters

typedef struct {
    gint64 time;  // Unix time, seconds
    double load;  // processes that want the CPU, average over a minute
    int memory;   // MB available
} Values;

typedef struct {
    char name[MAX_NAME * 4 + 1];  // a character takes 1 to 4 bytes in UTF-8
    double limit;                 // of the load
    int every;                    // seconds between measurements
} Settings;

typedef struct {
    GMutex lock;    // CivetWeb calls the handlers on its own threads
    GCond changed;  // there is a new measurement, or the app stops
    Values history[HISTORY];
    int count;        // measurements in history
    unsigned number;  // of the newest measurement: 1, 2, 3...
    int viewers;      // live answers now
    gboolean stopping;
    Settings settings;
    int waited;  // seconds since the last measurement
    AXParameter* params;
    GMutex saving;  // held while settings are stored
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
    App* app = user_data;
    g_mutex_lock(&app->lock);
    gboolean now = ++app->waited >= app->settings.every;
    g_mutex_unlock(&app->lock);
    if (!now) {
        return G_SOURCE_CONTINUE;
    }
    Values values = measure();

    g_mutex_lock(&app->lock);
    app->waited = 0;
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

static int send_error(struct mg_connection* connection, int status, const char* message) {
    char* text = to_text(json_pack("{s:s}", "error", message));
    mg_printf(connection,
              "HTTP/1.1 %d %s\r\nContent-Type: application/json\r\nContent-Length: %zu\r\n\r\n%s", status,
              mg_get_response_code_text(connection, status), strlen(text), text);
    free(text);
    return status;
}

// FALSE after refusing another method than GET.
static gboolean is_get(struct mg_connection* connection) {
    if (g_str_equal(mg_get_request_info(connection)->request_method, "GET")) {
        return TRUE;
    }
    send_error(connection, 405, "Use GET");
    return FALSE;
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

// Waits for a measurement the viewer hasn't had yet, for up to a second.
// FALSE when the app stops. *is_new tells whether there is one.
static gboolean next_values(App* app, unsigned* sent, Values* values, gboolean* is_new) {
    gint64 until = g_get_monotonic_time() + G_USEC_PER_SEC;
    g_mutex_lock(&app->lock);
    while (app->number == *sent && !app->stopping) {
        if (!g_cond_wait_until(&app->changed, &app->lock, until)) {
            break;
        }
    }
    *is_new        = app->number != *sent;
    *sent          = app->number;
    *values        = app->history[app->count - 1];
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
        return send_error(connection, 503, "Too many viewers");
    }
    int written = mg_printf(connection,
                            "HTTP/1.1 200 OK\r\n"
                            "Content-Type: text/event-stream\r\n"
                            "Cache-Control: no-store\r\n"
                            "Connection: close\r\n"
                            "\r\n");
    unsigned sent = 0;
    Values values;
    gboolean is_new;
    // Writing fails once the browser has gone. So write something every
    // second, also without a new measurement: a line with only a colon.
    while (written > 0 && next_values(app, &sent, &values, &is_new)) {
        if (!is_new) {
            written = mg_printf(connection, ":\n\n");
            continue;
        }
        char* text = to_text(to_json(&values));
        written    = mg_printf(connection, "data: %s\n\n", text);
        free(text);
    }
    count_viewer(app, -1);
    return 200;
}

static json_t* settings_to_json(const Settings* settings) {
    return json_pack("{s:s, s:f, s:i}", "name", settings->name, "limit", settings->limit, "every",
                     settings->every);
}

// Checks every setting. Returns what's wrong, or NULL when all are right. The
// page checks too, but a request doesn't have to come from the page.
static const char* read_settings(json_t* json, Settings* settings) {
    const char* name = json_string_value(json_object_get(json, "name"));
    json_t* limit    = json_object_get(json, "limit");
    json_t* every    = json_object_get(json, "every");
    glong length     = name ? g_utf8_strlen(name, -1) : 0;

    if (length < 1 || length > MAX_NAME) {
        return "The name needs 1 to 40 characters";
    }
    for (const char* c = name; *c; c = g_utf8_next_char(c)) {
        if (g_unichar_iscntrl(g_utf8_get_char(c))) {
            return "The name must be one line";
        }
    }
    if (!json_is_number(limit) || json_number_value(limit) < 0.1 || json_number_value(limit) > 100) {
        return "The load limit must be 0.1 to 100";
    }
    if (!json_is_integer(every) || json_integer_value(every) < 1 || json_integer_value(every) > 10) {
        return "The time between measurements must be 1 to 10 whole seconds";
    }
    g_strlcpy(settings->name, name, sizeof(settings->name));
    settings->limit = (int)(json_number_value(limit) * 10 + 0.5) / 10.0;  // one decimal, as in the page
    settings->every = (int)json_integer_value(every);
    return NULL;
}

// Saves the settings as parameters, so they are still there after a restart.
static gboolean store(App* app, const Settings* settings) {
    char limit[G_ASCII_DTOSTR_BUF_SIZE];
    g_ascii_formatd(limit, sizeof(limit), "%g", settings->limit);
    char* every     = g_strdup_printf("%d", settings->every);
    GError* error   = NULL;
    gboolean stored = ax_parameter_set(app->params, "Name", settings->name, FALSE, &error) &&
                      ax_parameter_set(app->params, "Limit", limit, FALSE, &error) &&
                      ax_parameter_set(app->params, "Every", every, TRUE, &error);
    if (!stored) {
        syslog(LOG_ERR, "Could not save the settings: %s", error->message);
        g_clear_error(&error);
    }
    g_free(every);
    return stored;
}

static int save_settings(App* app, struct mg_connection* connection) {
    // Another website can't send this type from your browser (lesson 1).
    const char* type = mg_get_header(connection, "Content-Type");
    if (!type || !g_str_has_prefix(type, "application/json")) {
        return send_error(connection, 415, "Send application/json");
    }
    char body[MAX_BODY + 1];
    int length = 0;
    int part;
    while (length <= MAX_BODY &&
           (part = mg_read(connection, body + length, sizeof(body) - (size_t)length)) > 0) {
        length += part;
    }
    Settings settings = {0};
    json_t* json      = length <= MAX_BODY ? json_loadb(body, (size_t)length, 0, NULL) : NULL;
    const char* wrong = json ? read_settings(json, &settings) : "Send the settings as JSON";
    json_decref(json);
    if (wrong) {
        return send_error(connection, 400, wrong);
    }

    // One save at a time. Storing can take a while, so it has a lock of its own:
    // measurements and live values go on.
    g_mutex_lock(&app->saving);
    gboolean stored = store(app, &settings);
    if (stored) {
        g_mutex_lock(&app->lock);
        app->settings = settings;
        g_mutex_unlock(&app->lock);
    } else {
        store(app, &app->settings);  // put the old ones back, so they don't get mixed
    }
    g_mutex_unlock(&app->saving);
    if (!stored) {
        return send_error(connection, 500, "Could not save the settings");
    }
    const char* user = mg_get_header(connection, "X-Remote-User");
    syslog(LOG_INFO, "%s changed the settings", user ? user : "Somebody");
    return send_json(connection, settings_to_json(&settings));
}

static int on_settings(struct mg_connection* connection, void* user_data) {
    App* app           = user_data;
    const char* method = mg_get_request_info(connection)->request_method;
    if (g_str_equal(method, "POST")) {
        return save_settings(app, connection);
    }
    if (!g_str_equal(method, "GET")) {
        return send_error(connection, 405, "Use GET or POST");
    }
    g_mutex_lock(&app->lock);
    Settings settings = app->settings;
    g_mutex_unlock(&app->lock);
    return send_json(connection, settings_to_json(&settings));
}

// At the start: the stored settings, or a safe value for one that's no good.
static void load_settings(App* app) {
    char *name = NULL, *limit = NULL, *every = NULL;
    ax_parameter_get(app->params, "Name", &name, NULL);
    ax_parameter_get(app->params, "Limit", &limit, NULL);
    ax_parameter_get(app->params, "Every", &every, NULL);
    json_t* json = json_pack("{s:s, s:f, s:i}", "name", name ? name : "", "limit",
                             limit ? g_ascii_strtod(limit, NULL) : 0.0, "every", every ? atoi(every) : 0);
    const char* wrong = read_settings(json, &app->settings);
    if (wrong) {
        syslog(LOG_WARNING, "Using the standard settings: %s", wrong);
        app->settings = (Settings){.name = "Load monitor", .limit = 2, .every = 1};
    }
    json_decref(json);
    g_free(name);
    g_free(limit);
    g_free(every);
}

static gboolean on_signal(gpointer loop) {
    g_main_loop_quit(loop);
    return G_SOURCE_REMOVE;
}

int main(void) {
    openlog(APP_NAME, LOG_PID, LOG_USER);
    static App app;  // all zero: the locks need no other start value
    GError* error = NULL;
    app.params    = ax_parameter_new(APP_NAME, &error);
    if (!app.params) {
        syslog(LOG_ERR, "Could not open parameters: %s", error->message);
        return EXIT_FAILURE;
    }
    load_settings(&app);
    app.waited = app.settings.every;  // measure at once
    on_second(&app);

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
    mg_set_request_handler(server, API "/history$", on_history, &app);
    mg_set_request_handler(server, API "/live$", on_live, &app);
    mg_set_request_handler(server, API "/settings$", on_settings, &app);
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
    ax_parameter_free(app.params);
    syslog(LOG_INFO, "Stopped");
    return EXIT_SUCCESS;
}
