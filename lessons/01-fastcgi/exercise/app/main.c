// Web apps lesson 1: a web API with FastCGI.
//
// status.cgi  GET   anyone who can log in (viewer): uptime, requests, label
// label.cgi   POST  administrators only: {"label": "Back door"} saves the label
//
// The camera's web server checks the login and the access level from the
// manifest, and passes the request on through a socket file.

#include <axsdk/axparameter.h>
#include <fcgiapp.h>
#include <glib.h>
#include <jansson.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <syslog.h>

#define APP_NAME  "web_fcgi"
#define MAX_BODY  1024  // bytes: a label needs far less
#define MAX_LABEL 40    // characters

typedef struct {
    AXParameter* params;
    gint64 started;  // microseconds, from a clock that nobody can change
    unsigned requests;
} App;

// Sends a JSON answer with a status such as "200 OK". Frees the JSON.
static void send_json(FCGX_Request* request, const char* status, json_t* json) {
    char* text = json_dumps(json, JSON_COMPACT);
    FCGX_FPrintF(request->out,
                 "Status: %s\r\n"
                 "Content-Type: application/json\r\n"
                 "Cache-Control: no-store\r\n"
                 "X-Content-Type-Options: nosniff\r\n"
                 "\r\n"
                 "%s\n",
                 status, text ? text : "{}");
    free(text);
    json_decref(json);
}

static void send_error(FCGX_Request* request, const char* status, const char* message) {
    send_json(request, status, json_pack("{s:s}", "error", message));
}

// Reads a request variable, such as REQUEST_METHOD. Never NULL.
static const char* variable(FCGX_Request* request, const char* name) {
    const char* value = FCGX_GetParam(name, request->envp);
    return value ? value : "";
}

static char* get_label(App* app) {
    char* value = NULL;
    return ax_parameter_get(app->params, "Label", &value, NULL) ? value : g_strdup("");
}

static void send_status(App* app, FCGX_Request* request) {
    char* label = get_label(app);
    int seconds = (int)((g_get_monotonic_time() - app->started) / G_USEC_PER_SEC);
    send_json(request, "200 OK",
              json_pack("{s:i, s:i, s:s}", "uptime", seconds, "requests", (int)app->requests, "label",
                        label));
    g_free(label);
}

// Reads the request's body as JSON. NULL when it's too long or not JSON.
static json_t* read_json(FCGX_Request* request) {
    char body[MAX_BODY + 1];
    int length = FCGX_GetStr(body, sizeof(body), request->in);
    // TODO 2: Return NULL when the body is longer than MAX_BODY bytes.
    return json_loadb(body, (size_t)length, 0, NULL);
}

// A label is one line of 1 to MAX_LABEL characters.
static gboolean label_is_valid(const char* label) {
    glong length = g_utf8_strlen(label, -1);
    // TODO 3: Return FALSE when the label has less than 1 or more than MAX_LABEL characters.
    for (const char* c = label; *c; c = g_utf8_next_char(c)) {
        if (g_unichar_iscntrl(g_utf8_get_char(c))) {
            return FALSE;
        }
    }
    return TRUE;
}

static void save_label(App* app, FCGX_Request* request) {
    // A form on another website can make your browser send a POST here, with
    // your login. It can't send this type without the camera's permission.
    // TODO 4: Refuse a request that isn't application/json: answer with the status 415 Unsupported
    //    Media Type and the text Send application/json, and return.
    json_t* json      = read_json(request);
    const char* label = json_string_value(json_object_get(json, "label"));
    GError* error     = NULL;

    if (!label || !label_is_valid(label)) {
        send_error(request, "400 Bad Request", "Send {\"label\": \"...\"} with 1 to 40 characters");
    } else if (!ax_parameter_set(app->params, "Label", label, TRUE, &error)) {
        syslog(LOG_ERR, "Could not save the label: %s", error->message);
        g_clear_error(&error);
        send_error(request, "500 Internal Server Error", "Could not save the label");
    } else {
        syslog(LOG_INFO, "%s changed the label", variable(request, "REMOTE_USER"));
        send_json(request, "200 OK", json_pack("{s:s}", "label", label));
    }
    json_decref(json);
}

static void answer(App* app, FCGX_Request* request) {
    const char* script = variable(request, "SCRIPT_NAME");
    const char* method = variable(request, "REQUEST_METHOD");
    app->requests++;

    if (g_str_has_suffix(script, "/status.cgi") && g_str_equal(method, "GET")) {
        send_status(app, request);
    } else if (g_str_has_suffix(script, "/label.cgi") && g_str_equal(method, "POST")) {
        save_label(app, request);
    } else {
        send_error(request, "405 Method Not Allowed", "Use GET status.cgi or POST label.cgi");
    }
}

int main(void) {
    openlog(APP_NAME, LOG_PID, LOG_USER);
    App app       = {.started = g_get_monotonic_time()};
    GError* error = NULL;

    app.params = ax_parameter_new(APP_NAME, &error);
    if (!app.params) {
        syslog(LOG_ERR, "Could not open parameters: %s", error->message);
        return EXIT_FAILURE;
    }

    // The camera chooses the socket file and gives its path to the app.
    const char* path = getenv("FCGI_SOCKET_NAME");
    if (!path || FCGX_Init() != 0) {
        syslog(LOG_ERR, "Could not start FastCGI");
        return EXIT_FAILURE;
    }
    int sock = FCGX_OpenSocket(path, 5);  // 5 requests may wait
    FCGX_Request request;
    if (sock < 0 || FCGX_InitRequest(&request, sock, 0) != 0) {
        syslog(LOG_ERR, "Could not listen on %s", path);
        return EXIT_FAILURE;
    }
    // The web server runs as another user, and must be able to write to it.
    if (chmod(path, 0777) != 0) {
        syslog(LOG_WARNING, "Could not open %s to the web server: %m", path);
    }
    syslog(LOG_INFO, "Waiting for requests on %s", path);

    while (FCGX_Accept_r(&request) == 0) {
        // TODO 5: Answer the request with answer(), and then send the answer with FCGX_Finish_r().
    }
    syslog(LOG_ERR, "Could not accept a request");
    return EXIT_FAILURE;  // the camera starts the app again (runMode respawn)
}
