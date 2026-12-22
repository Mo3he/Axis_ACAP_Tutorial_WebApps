---
title: A web API with FastCGI
summary: Let the camera's own web server pass requests to your app, with a different access level for reading and for changing, and check everything that comes in.
time: 45 to 90 minutes
needs: Foundations lessons 2 and 4
code: yes
---

# Lesson 1: A web API with FastCGI

## What you'll learn

- How the Axis device's web server passes requests to your app with **FastCGI**
- How to give each address its own **access level**, so not everyone who can look can also change things
- How to read a request, and answer with JSON and the right status code
- Which checks every request needs, and how to stop another website from using your login

## The idea

In [Foundations lesson 4](https://axis.mohome.net/Axis_ACAP_Tutorials/04-web-ui/) you wrote a small web server yourself. That's good for learning, but reading HTTP by hand gets hard quickly: long bodies, odd headers, connections that stay open.

With **FastCGI**, you don't write a server at all. The camera's own web server reads the request, checks the login, and passes it to your app through a **socket file**, a file that two programs on the same device use to talk to each other. No port is open, not even on the camera itself.

This app has two addresses:

| Address | Method | Who | What it does |
| --- | --- | --- | --- |
| `status.cgi` | `GET` | anyone who can log in | Answers with the uptime, the number of requests and a label |
| `label.cgi` | `POST` | administrators | Saves a new label |

The access levels are in the manifest, so the app doesn't check logins itself:

```json
"httpConfig": [
  { "name": "status.cgi", "type": "fastCgi", "access": "viewer" },
  { "name": "label.cgi", "type": "fastCgi", "access": "admin" }
]
```

`viewer` is the lowest level and `admin` the highest; `operator` is in between.

![1: a browser or script sends a request to the camera's web server. 2: the web server checks the login and the access level from the manifest. 3: it passes the request to the app through a socket file. 4: the app checks the request and answers with JSON, which goes back the same way.](images/how-it-works.webp)

## Build, install and run

If you opened a new terminal, load `camera.env` first. Then go to this lesson's folder, and build, install and start the app:

<!-- tabs:install -->
### cam.sh

```sh
cd ~/acap/Axis_ACAP_Tutorial_WebApps/lessons/01-fastcgi
./build.sh
cam.sh install build/Web_1_FastCGI_1_0_0_aarch64.eap
cam.sh start web_fcgi
cam.sh logs web_fcgi
```

### curl

```sh
cd ~/acap/Axis_ACAP_Tutorial_WebApps/lessons/01-fastcgi
./build.sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -F packfil=@build/Web_1_FastCGI_1_0_0_aarch64.eap \
  "http://$CAM/axis-cgi/applications/upload.cgi"
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=start&package=web_fcgi"
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/admin/systemlog.cgi" | grep -i web_fcgi
```
<!-- /tabs -->

## What you should see

The app logs this:

```text
web_fcgi[679103]: Waiting for requests on /usr/local/packages/web_fcgi/html/web_fcgi_fcgi.socket
```

That's the socket file. The camera chose its name. Now ask for the status:

```sh
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" "http://$CAM/local/web_fcgi/status.cgi"
```

```text
{"uptime":6,"requests":1,"label":"Front door"}
```

Change the label:

```sh
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" -H 'Content-Type: application/json' \
  -d '{"label": "Back door"}' "http://$CAM/local/web_fcgi/label.cgi"
```

```text
{"label":"Back door"}
```

The log says who did it:

```text
web_fcgi[679103]: admin changed the label
```

The label is a setting of the app, so you also find it on the camera's web page, under the app's **Settings**.

## Make it refuse

A good API is as clear about what it doesn't accept. Leave out the content type:

```sh
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" -w '%{http_code}\n' \
  -d '{"label": "Back door"}' "http://$CAM/local/web_fcgi/label.cgi"
```

```text
{"error":"Send application/json"}
415
```

An empty label:

```sh
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" -w '%{http_code}\n' -H 'Content-Type: application/json' \
  -d '{"label": ""}' "http://$CAM/local/web_fcgi/label.cgi"
```

```text
{"error":"Send {\"label\": \"...\"} with 1 to 40 characters"}
400
```

And no login at all:

```sh
curl -s -o /dev/null -w '%{http_code}\n' "http://$CAM/local/web_fcgi/status.cgi"
```

```text
401
```

The first two answers come from the app. The last one comes from the camera's web server: the app never saw the request. The same happens when a viewer or an operator tries `label.cgi`.

The codes tell a program what went wrong without reading the text: `400` is a wrong request, `401` no or not the right login, `405` the wrong method, `415` a type the app doesn't accept, and `500` a problem in the app itself.

## How the code works

The app is [`app/main.c`](app/main.c), in C. It uses two libraries from the SDK: **fcgi** for FastCGI and **Jansson** for JSON.

### 1. Listen on the socket file

```c
const char* path = getenv("FCGI_SOCKET_NAME");
...
int sock = FCGX_OpenSocket(path, 5);  // 5 requests may wait
...
if (chmod(path, 0777) != 0) {
```

The manifest has an entry of the type `fastCgi`, so the camera gives the app the path of a socket file in the environment variable `FCGI_SOCKET_NAME`. `FCGX_OpenSocket()` makes the file. The web server runs as another user, so `chmod()` lets others write to the file.

### 2. One request after the other

```c
while (FCGX_Accept_r(&request) == 0) {
    answer(&app, &request);
    FCGX_Finish_r(&request);
}
```

`FCGX_Accept_r()` waits for the next request, and `FCGX_Finish_r()` sends the answer. There is no main loop in this app: it only has something to do when a request comes in. Requests are handled one at a time, so keep each one short. An app that also needs timers or events runs this loop in a thread of its own, or uses a server like the one in lesson 2.

### 3. Which address, which method?

```c
const char* script = variable(request, "SCRIPT_NAME");
const char* method = variable(request, "REQUEST_METHOD");
```

The web server passes on everything about the request as variables, which `FCGX_GetParam()` reads. Both addresses arrive at the same loop, and `SCRIPT_NAME` tells them apart. `REMOTE_USER` is the account that logged in, which the app uses for its log line.

### 4. Answer

```c
FCGX_FPrintF(request->out,
             "Status: %s\r\n"
             "Content-Type: application/json\r\n"
             ...
             "\r\n"
             "%s\n",
             status, text ? text : "{}");
```

An answer is a few header lines, an empty line, and the text. `Status` becomes the HTTP status code. `Cache-Control: no-store` keeps browsers from showing an old status.

The text comes from Jansson: `json_pack()` builds the JSON, and `json_dumps()` writes it, with quotes and other special characters escaped. Never build an answer by pasting what somebody sent into it. In JSON, one `"` breaks it. In HTML, it's worse: a text such as `<script>...</script>` would run in the browser of whoever opens the page. This is called **cross-site scripting**.

### 5. Never trust what comes in

```c
char body[MAX_BODY + 1];
int length = FCGX_GetStr(body, sizeof(body), request->in);
if (length > MAX_BODY) {
    return NULL;
}
```

The app reads at most one byte more than it accepts, so it notices a body that's too long without ever keeping it. Then `json_loadb()` checks that it is JSON, `json_string_value()` that the label is a text, and `label_is_valid()` that it has 1 to 40 characters and no line break.

### 6. Stop other websites

```c
if (!g_str_has_prefix(variable(request, "CONTENT_TYPE"), "application/json")) {
    send_error(request, "415 Unsupported Media Type", "Send application/json");
```

This check looks like a detail, but it protects you. While you are logged in to the camera, your browser adds your login to *every* request to it, also when another website makes the request. A page somewhere on the internet could hold a hidden form that posts to `http://<camera address>/local/web_fcgi/label.cgi`. This is **cross-site request forgery**.

A form can only send three content types, and `application/json` isn't one of them. A script on that page can try, but then the browser first asks the camera whether that website may do so, and the camera doesn't say yes. So a request with this type comes from a page on the camera itself, or from a program such as curl. It also means that a `GET` must never change anything, because any website can make your browser send one.

## Try it yourself

1. **Another value.** Add the available memory to `status.cgi`. The line `MemAvailable:` in the file `/proc/meminfo` has it.
2. **Operators too.** Change the access of `label.cgi` to `operator`, and install the app again. Which accounts can change the label now?
3. **A page.** Add a folder `app/html` with an `index.html` that shows the status, as in Foundations lesson 4. The address in `fetch()` is `status.cgi`, without a slash in front.

## Build it yourself

Would you rather write the code than read it? The `exercise` folder is this lesson's app with the important pieces taken out, and a `TODO` comment where each one was. Fill them in, with *How the code works* above as your guide, then build it. Install and start it the same way as above, with the package from the `exercise` folder:

```sh
cd ~/acap/Axis_ACAP_Tutorial_WebApps/lessons/01-fastcgi/exercise
./build.sh
```

<!-- exercise-steps -->

1. `app/manifest.json`: Add the address label.cgi to httpConfig, for administrators only.

   <details><summary>Hint</summary>

   It looks like the entry for status.cgi, with another name and access. A comma goes between the two.

   </details>

2. `app/main.c`: Return NULL when the body is longer than MAX_BODY bytes.

   <details><summary>Hint</summary>

   FCGX_GetStr() has read at most MAX_BODY + 1 bytes, and length says how many.

   </details>

3. `app/main.c`: Return FALSE when the label has less than 1 or more than MAX_LABEL characters.

   <details><summary>Hint</summary>

   length counts characters, not bytes: an å is one character, but two bytes.

   </details>

4. `app/main.c`: Refuse a request that isn't application/json: answer with the status 415 Unsupported Media Type and the text Send application/json, and return.

   <details><summary>Hint</summary>

   variable(request, "CONTENT_TYPE") gives the type, which can have more behind it, such as a character set. So compare only the start, with g_str_has_prefix().

   </details>

5. `app/main.c`: Answer the request with answer(), and then send the answer with FCGX_Finish_r().

   <details><summary>Hint</summary>

   Both take &request, and answer() also needs &app.

   </details>

<!-- /exercise-steps -->

## Build it with AI

An AI assistant can explain this app, change it, and help when something breaks. [Foundations lesson 6](https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/) shows how. Try the *Change it* exercise below yourself first, then with the assistant, and compare.

**Understand it.** In **Ask** mode:

```text
In lessons/01-fastcgi/app/main.c, follow a POST to label.cgi from FCGX_Accept_r() to the answer. Name every check it passes, and say what each one protects against.
```

**Change it.** This is exercise 1 from *Try it yourself*. In **Agent** mode:

```text
In lessons/01-fastcgi, add the available memory in MB, from MemAvailable in /proc/meminfo, to the answer of status.cgi. Then build the lesson with ./build.sh and fix any errors.
```

**Check its work** before you keep it:

- `MemAvailable` is in kB: the answer must be divided by 1024.
- The app still answers when the file can't be read.
- `json_pack()` has one more `s:i` in its format, and one more name and value after it. The compiler can't check that they match.

**When it goes wrong**, paste the exact lines, not a description of them:

```text
status.cgi doesn't answer. Here is the app's log:
<paste the log lines>
```

> [!NOTE]
> **What we saw.** Claude's change built and worked without a fix from us. On our camera, `status.cgi` answered with `"available_mb": 520` next to the other values, and `label.cgi` worked as before. The prompt doesn't name the new value, so your assistant may choose another name. When `/proc/meminfo` can't be read, the code sends `-1` and logs a warning. We didn't see that happen on a camera.

## If something goes wrong

<details>
<summary><code>Could not start FastCGI</code></summary>

`FCGI_SOCKET_NAME` isn't set. The camera sets it only when the manifest has an `httpConfig` entry with the type `fastCgi`, and only when it starts the app itself.

</details>

<details>
<summary>The camera answers 503</summary>

The web server can't reach the app. Check that the app is running, and that the log has the line `Waiting for requests on ...`.

</details>

<details>
<summary>The camera answers 404</summary>

The address is `/local/web_fcgi/status.cgi`: the app's name, then the `name` from the manifest. After a change in the manifest, install the app again.

</details>

<details>
<summary><code>{"error":"Use GET status.cgi or POST label.cgi"}</code></summary>

The method is wrong. A browser's address bar always sends a `GET`, so you can't open `label.cgi` there.

</details>

## Axis's examples

Axis's own example code for the same thing, to compare with:

- [`http-requests-using-fastcgi`](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/web-server/http-requests-using-fastcgi): answers with a small HTML page, and reads values from the address with the uriparser library. It puts the text from the address into the page as it is, so escape it before you use that idea in an app of your own.

## Next

FastCGI is the simplest way to a web API, but each request waits for the one before. [Lesson 2](../02-civetweb/README.md) puts a real web server in the app, which can send live values to many browsers at once.
