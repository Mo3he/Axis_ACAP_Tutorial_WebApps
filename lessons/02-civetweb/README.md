---
title: A web server in your app
summary: Put the CivetWeb library in your app, behind the camera's login, and send live values to many browsers at once.
time: 45 to 90 minutes
needs: Lesson 1
code: yes
---

# Lesson 2: A web server in your app

## What you'll learn

- How to add a **library from GitHub** to your app, here the web server CivetWeb
- How the camera's web server passes requests on to it, with a **reverse proxy**
- How to send **live values** to a browser with **server-sent events**
- How threads share data safely, and how the app still stops at once

## The idea

In lesson 1, each request waited for the one before. That's fine for short questions, but not for live values, where an answer goes on for as long as somebody watches.

**CivetWeb** is a small web server in C that you build into your own app. It answers each request on its own thread, so many browsers can be served at once. You write one function per address, and the library does the rest.

The app measures the camera's load and available memory every second, and has three addresses:

| Address | What it answers |
| --- | --- |
| `api/values` | The newest measurement |
| `api/history` | The last minute |
| `api/live` | Each new measurement, the moment it's there |

The server listens on `127.0.0.1`, an address that only programs on the camera itself can reach. The camera's own web server stays in front: it checks the login, and passes on every request that starts with `/local/web_civet/api`. That's called a **reverse proxy**, and it's three words in the manifest:

```json
"reverseProxy": [
  { "apiPath": "api", "target": "http://localhost:2311", "access": "viewer" }
]
```

![1: browsers send requests to the camera's web server, which checks the login. 2: it passes requests that start with api to CivetWeb in the app, on 127.0.0.1 port 2311. 3: the main loop measures every second, and wakes the threads that send live values. 4: each new measurement goes to every browser that watches.](images/how-it-works.webp)

## Build, install and run

If you opened a new terminal, load `camera.env` first. Then go to this lesson's folder, and build, install and start the app:

<!-- tabs:install -->
### cam.sh

```sh
cd ~/acap/Axis_ACAP_Tutorial_WebApps/lessons/02-civetweb
./build.sh
cam.sh install build/Web_2_CivetWeb_1_0_0_aarch64.eap
cam.sh start web_civet
cam.sh logs web_civet
```

### curl

```sh
cd ~/acap/Axis_ACAP_Tutorial_WebApps/lessons/02-civetweb
./build.sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -F packfil=@build/Web_2_CivetWeb_1_0_0_aarch64.eap \
  "http://$CAM/axis-cgi/applications/upload.cgi"
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=start&package=web_civet"
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/admin/systemlog.cgi" | grep -i web_civet
```
<!-- /tabs -->

The first build takes a little longer, because it also downloads and compiles CivetWeb.

## What you should see

The app logs that it listens:

```text
web_civet[687070]: Listening on 127.0.0.1:2311
```

Ask for the newest measurement:

```sh
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" "http://$CAM/local/web_civet/api/values"
```

```text
{"time":1797912141,"load":1.96,"memory":345}
```

`time` is in seconds since 1970, `load` is the number of programs that want the processor, averaged over a minute, and `memory` is in MB.

Now the live values. `-N` makes curl show each line at once. Stop it with Ctrl+C:

```sh
curl -sN --anyauth -u "$CAM_USER:$CAM_PASS" "http://$CAM/local/web_civet/api/live"
```

```text
data: {"time":1797912144,"load":1.96,"memory":347}

data: {"time":1797912145,"load":1.96,"memory":345}

data: {"time":1797912146,"load":1.8,"memory":344}
```

A new line comes every second, and the log counts who is watching:

```text
web_civet[687070]: Live viewers: 1
web_civet[687070]: Live viewers: 0
```

It can take a few seconds after you stop curl before the count goes down: the app only notices when it can't write anymore.

## See it in a browser

Open `http://<camera address>/local/web_civet/api/values` in your browser and log in. Then open the browser's developer tools (F12), and paste this in the **Console**:

```js
const events = new EventSource("live");
events.onmessage = (event) => console.log(event.data);
```

The measurements appear one by one. `EventSource` is built into every browser. Close it with `events.close()`, or close the tab.

## How the code works

The app is [`app/main.c`](app/main.c), in C.

### 1. Build a library into the app

```dockerfile
RUN git clone --quiet --depth 1 --branch "$CIVETWEB_VERSION" https://github.com/civetweb/civetweb.git /opt/civetweb && \
    . /opt/axis/acapsdk/environment-setup* && \
    make -C /opt/civetweb lib COPT="-DNO_SSL -DNO_CGI -DNO_FILES"
```

CivetWeb isn't in the SDK, so the [`Dockerfile`](Dockerfile) gets it from GitHub, always the same version. `environment-setup` selects the compiler for the camera's processor. The options leave out what the app doesn't need: encryption, which the camera's web server already does, running scripts, and serving files. Less code means less that can go wrong.

The result is `libcivetweb.a`, a **static library**: the [`Makefile`](app/Makefile) links it into the program, so nothing extra has to be installed on the camera. Its license asks you to pass the license text on, so the `Dockerfile` adds it to the `LICENSE` file in the package.

### 2. Start the server

```c
const char* options[] = {"listening_ports", "127.0.0.1:" PORT, "num_threads", "15",
                         "request_timeout_ms", "10000",
                         // Empty: no other website may use this API. CivetWeb
                         // allows all of them unless you say so.
                         "access_control_allow_origin", "", "access_control_allow_methods", "",
                         "access_control_allow_headers", "", NULL};
...
mg_set_request_handler(server, API "/values$", on_values, &app);
```

`127.0.0.1:` in front of the port matters. Without it, the server listens on every address of the camera, and anyone on the network can use it **without a login**.

The three `access_control_allow_...` options matter too. Normally, a browser doesn't let a page from another website read your app's answers. CivetWeb's standard setting tells the browser that every website may. Empty values switch that off. When you add a library, look at what it allows by itself.

`mg_set_request_handler()` connects an address to a function. The app gets the full address, `/local/web_civet/api/values`, not only the last part.

> [!IMPORTANT]
> Other apps on the same camera can also reach `127.0.0.1`, and they don't pass the camera's web server. Don't offer something there that another app must never do, and pick a port that other apps are unlikely to use.

### 3. Share data between threads

```c
g_mutex_lock(&app->lock);
Values newest = app->history[app->count - 1];
g_mutex_unlock(&app->lock);
```

The main loop writes measurements while CivetWeb's threads read them. Without protection, a thread could read a measurement that's only half written. The **mutex** is a lock that only one thread can hold at a time. Hold it for as short as possible: here the code copies the values, and sends them after it has let go.

### 4. Send live values

```c
while (written > 0 && next_values(app, &sent, &values)) {
    char* text = to_text(to_json(&values));
    written    = mg_printf(connection, "data: %s\n\n", text);
    free(text);
}
```

**Server-sent events** are a normal HTTP answer that doesn't end. Its type is `text/event-stream`, each message is a line that starts with `data:`, and an empty line ends the message. When the connection breaks, the browser connects again by itself. Only when the answer is an error, such as `503`, it gives up; the page in lesson 3 handles that.

`next_values()` waits with `g_cond_wait()` until the main loop calls `g_cond_broadcast()`. So the threads sleep between measurements, and all wake up at once when there is a new one.

Each viewer keeps a thread busy. The server has 15 threads and the app allows 10 viewers, so there are always threads left for short questions. The eleventh viewer gets the status `503`.

### 5. Stop at once

```c
app.stopping = TRUE;
g_cond_broadcast(&app.changed);
...
mg_stop(server);
```

`mg_stop()` waits until every thread is done, and a live answer is never done by itself. So the app first tells them to stop, and wakes them up. Without this, the app would hang when you stop it while somebody is watching.

## Server-sent events or WebSockets?

You may have heard of **WebSockets**, which also send live data. They work through the camera's reverse proxy too, and CivetWeb supports them when you build it with `WITH_WEBSOCKET=1`. The difference:

| | Server-sent events | WebSockets |
| --- | --- | --- |
| Direction | From the app to the browser | Both ways |
| Connects again by itself | Yes, except after an error answer | No, your code must do it |
| Kind of request | A normal one | A special one, that changes to another protocol |
| Other websites | The browser keeps the answer from them | Your app must check the `Origin` header itself |

For values that only go to the browser, server-sent events are simpler and safer. To send something back, use a normal `POST`, as the next lesson does.

## Try it yourself

1. **One more value.** Add the camera's uptime in whole seconds to each measurement. The first number in the file `/proc/uptime` has it.
2. **Ten minutes.** Keep ten minutes of history instead of one. How large does the answer of `api/history` get?
3. **Too many.** Set `MAX_VIEWERS` to 1, and open two live connections. What does the second one get?

## Build it with AI

An AI assistant can explain this app, change it, and help when something breaks. [Foundations lesson 6](https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/) shows how. Try the *Change it* exercise below yourself first, then with the assistant, and compare.

**Understand it.** In **Ask** mode:

```text
In lessons/02-civetweb/app/main.c, which code runs on the main loop and which on CivetWeb's threads? Follow one measurement from on_second() to a browser, and say where each lock is taken.
```

**Change it.** This is exercise 1 from *Try it yourself*. In **Agent** mode:

```text
In lessons/02-civetweb, add the camera's uptime in whole seconds, from /proc/uptime, to every measurement, so all three addresses show it. Then build the lesson with ./build.sh and fix any errors.
```

**Check its work** before you keep it:

- The value is in `Values` and in `to_json()`, so it shows up in all three addresses.
- The uptime is a whole number (`json_int_t`, with `s:I`), as `time` is. The app writes numbers with a point in 4 digits only, which is too few for an uptime.
- The file is read in `measure()`, before the lock is taken.
- The app still answers when the file can't be read.

**When it goes wrong**, paste the exact lines, not a description of them:

```text
The live values stop after a while. Here is the app's log:
<paste the log lines>
```

> [!NOTE]
> **What we saw.** Claude's change built and worked without a fix from us. On our camera, `api/values` answered `{"time":1797953750,"load":3.4,"memory":517,"uptime":188638}`, and each measurement in `api/history` and `api/live` had an `uptime` too, one higher every second. The change is small because `to_json()` makes the JSON for all three addresses. When `/proc/uptime` can't be read, the code sends 0, which looks like a camera that has just started.

## If something goes wrong

<details>
<summary><code>Could not listen on port 2311</code></summary>

Another program uses the port. Choose another number, and change it in both places: `PORT` in `main.c` and `target` in `manifest.json`.

</details>

<details>
<summary>The camera answers 503</summary>

The app isn't running, or ten others are watching `api/live` already.

</details>

<details>
<summary>The camera answers 404</summary>

The request reached the app, but it has no function for that address. Compare the address with the `mg_set_request_handler()` lines, and remember that `$` means the end of the address.

</details>

<details>
<summary>The build stops at <code>git clone</code></summary>

The build needs the internet to get CivetWeb. Behind a company proxy, Docker needs the proxy's address too.

</details>

## Axis's examples

Axis's own example code for the parts, to compare with:

- [`reverse-proxy-using-fixed-port`](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/web-server/reverse-proxy-using-fixed-port): CivetWeb behind the reverse proxy, with one page and no live values.

## Next

The app has an API now, but nobody wants to read JSON. [Lesson 3](../03-settings-page/README.md) puts a page on top, with a chart and settings.
