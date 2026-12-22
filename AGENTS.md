# Instructions for AI assistants

This repository is the Web apps track of a beginner tutorial for ACAP, the app platform of Axis network cameras. Each folder in `lessons/` is one complete app in C, with a lesson text (`README.md`). The reader has done the Foundations lessons (<https://github.com/Mo3he/Axis_ACAP_Tutorials>) but is often new to C: explain what you change, keep code simple, and keep the style of the existing lesson code.

Foundations lesson 6 (<https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/>) explains this file to readers.

## This track

- Every request comes through the camera's web server, which checks the login. The manifest gives each address its access level (`viewer`, `operator`, `admin`). The app must not check passwords, and must never listen on a network interface.
- Lesson 1 uses FastCGI: `httpConfig` entries of the type `fastCgi`, the socket path from the environment variable `FCGI_SOCKET_NAME`, and `FCGX_Accept_r()` in a loop. All addresses arrive at the same loop; `SCRIPT_NAME` tells them apart, `REMOTE_USER` is the account.
- Lessons 2 and 3 use CivetWeb on `127.0.0.1` behind `reverseProxy`. The app gets the full path, `/local/<appName>/<apiPath>/...`, and the account in `X-Remote-User`. CivetWeb calls the handlers on its own threads: everything they share is under `app->lock`.
- Live values are server-sent events: a handler that keeps writing `data: ...` lines. Each viewer keeps one thread, so there is a limit (`MAX_VIEWERS`), and the handlers must end when the app stops.
- A `GET` never changes anything. A `POST` is refused unless its type is `application/json`: that stops other websites from using the reader's login. Never remove that check, and never add `Access-Control-Allow-Origin`. CivetWeb adds it by itself unless the three `access_control_allow_...` options are empty: keep them empty.
- Check the length, type and range of everything that comes in, in the C code, also when the page checks it too. Build JSON with Jansson, never with `printf`.
- The page in lesson 3 is plain HTML, CSS and JavaScript modules, without a build step. It uses relative addresses, shows text with `textContent`, never `innerHTML`, has no inline scripts, and loads nothing from the internet. The Content-Security-Policy in `index.html` enforces that: the camera sends one with the app's answers, but not with the files in `html/`. No file there may have a name that starts with `api`: the camera sends those addresses to the app.

## How the apps are built

- Apps are cross-compiled inside the ACAP Native SDK container image, `axisecp/acap-native-sdk:12.10.0-<arch>-ubuntu24.04`. Nothing is compiled on the host. Don't suggest installing a compiler, the SDK or libraries on the computer.
- Build a lesson with `./build.sh` in its folder. It runs the lesson's `Dockerfile` with Docker or Podman and leaves the package (`*.eap`) in `build/`. `ARCH=armv7hf ./build.sh` builds for older 32-bit cameras.
- Each `app/` folder has `manifest.json` (schema 2.0.0), `Makefile`, `LICENSE` and the C code. The `Makefile` lists the libraries in `PKGS` and gets their flags from `pkg-config`. Add a library there, by its pkg-config name, when the code needs it.
- The code is compiled with `-Wall -Wextra -Werror`: every warning stops the build. Fix warnings; don't remove the flags.
- When you change a lesson, build it and read the compiler output. A change isn't done until `./build.sh` succeeds.

## The real APIs are in `.sdk/`

- `tools/sdk-headers.sh` copies the SDK's header files into `.sdk/<arch>/include/`. If `.sdk/` is missing, ask the reader to run it.
- **Before you use an ACAP function, look up its declaration in `.sdk/aarch64/include/` and use that exact signature.** Don't guess names or arguments from memory or from other SDK versions: ACAP APIs have changed between versions, and a made-up function only fails when the reader builds.
- Where the APIs used here live. Include them the way the lessons do, for example `#include <axsdk/axparameter.h>`; the table shows where the declarations are:

| API | Header in `.sdk/aarch64/include/` | Used for |
| --- | --- | --- |
| axparameter | `axsdk/ax_parameter/ax_parameter.h` | the app's settings |
| fcgi | `fcgiapp.h` | FastCGI (lesson 1) |
| Jansson | `jansson.h` | JSON |
| GLib | `glib-2.0/` | main loop, timers, locks, strings |

- CivetWeb isn't in the SDK. The `Dockerfile` of lessons 2 and 3 downloads a fixed version and builds it; its functions are in [`include/civetweb.h`](https://github.com/civetweb/civetweb/blob/v1.16/include/civetweb.h) of that version.
- Official documentation: <https://developer.axis.com/acap/>, the API reference at <https://developer.axis.com/acap/api/native-sdk-api/>, the manifest at <https://developer.axis.com/acap/develop/manifest-schemas/>, and the examples at <https://github.com/AxisCommunications/acap-native-sdk-examples> (`web-server`).
- How a web server fits in an app: <https://developer.axis.com/acap/how-to-guides/web-server-via-reverse-proxy/>.

## How the apps are written

- One `main.c` per app, plain C with GLib. Lesson 1 waits for requests in a simple loop; lessons 2 and 3 run a `GMainLoop` next to CivetWeb's threads, with timers from `g_timeout_add_seconds()`, and `SIGTERM` quits the loop through `g_unix_signal_add()`.
- Logging is `syslog()`. The camera's system log keeps `LOG_INFO` and more important messages, and leaves out `LOG_DEBUG`, even when the app sends it with `setlogmask()` (Foundations lesson 5).
- Settings are declared in `manifest.json` under `paramConfig` and read and saved with axparameter.
- Check every return value and every `GError`, log a clear message, and free what you allocate. Long-running work must not block the main loop.
- Leave `version` and `appName` in `manifest.json` as they are, unless the reader asks. The lesson text installs the package by its file name, which contains the version, and a new `appName` installs a second app next to the old one.
- Keep the comments short and for beginners, like the existing ones.

## Keep a change small

The reader is following a lesson, and compares your change with the lesson text.

- Change the app: the files in `app/`, and the `Makefile` or `Dockerfile` when needed. Don't edit `README.md`, the exercises, images or other lessons unless the reader asks.
- Don't change behavior that wasn't asked for, such as how often the app logs, what it logs, thresholds or features. If the request needs such a change, say so.
- Keep the comments that explain the code. Update a comment only where the code it describes has changed.
- Never write example log lines or output you haven't seen. To show the result, ask the reader to run the app and paste its log.

## Running on the camera

- `tools/cam.sh` talks to the camera with curl: `cam.sh install build/*.eap`, `cam.sh start <appName>`, `cam.sh logs <appName>`, `cam.sh set <appName> <setting> <value>`. `cam.sh help` lists everything.
- `cam.sh` reads the camera's address and login from environment variables, which the reader keeps in `~/acap/Axis_ACAP_Tutorials/camera.env`. **Never open, print or copy `camera.env`, and never put a camera password in code, a command or a file.**
- `camera.env` also sets `VENDOR` and `VENDOR_ID`, which `build.sh` writes into the package. In a terminal that hasn't loaded it, `./build.sh` still works, but the package has the placeholder vendorId `0000000000`, and the camera refuses to replace an installed copy (error 27) or, on AXIS OS 13, to install it at all (error 53). So use `./build.sh` to check that the code compiles, and let the reader install with the VS Code task **ACAP: build, install and start this lesson**, which loads `camera.env` first.
- After a change, the check is: build, install, start, then read the log with `cam.sh logs <appName>`. Ask the reader to paste the log lines if you can't run the commands yourself.
- `cam.sh` prints the curl command for each request; the lessons show both.

## Editing the lesson texts

Only when the reader asks for it:

- American English, sentence-case headings, no em dashes, `->` for menu paths such as **System -> Plain config**.
- Say **Axis device** for Axis hardware in general; say *camera* only where a camera is meant (video, or the reader's own test camera). Never rename what real output or a screenshot shows.
- Shell (scripts and shell blocks): `"$FOO"`, not `"${FOO}"`, unless braces are needed (`${FOO:-x}`, `${FOO}_bar`); static strings in single quotes, or none for one plain word; always quote expansions.
- Images are WebP or SVG.
- Test every command you add to a lesson.
