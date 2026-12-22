---
title: A settings page
summary: Build a page with live values, a chart and a form, and the API behind it that checks and saves the settings.
time: 60 to 90 minutes
needs: Lesson 2
code: yes
---

# Lesson 3: A settings page

## What you'll learn

- How to replace the camera's standard settings window with **your own page**
- How to split a page in small **JavaScript modules**, without a framework or a build step
- How to save a form without loading the page again, and show what's wrong
- How to check settings in the app, and save **none of them** when one is wrong
- How to show text from others without running it

## The idea

The settings window that the camera makes for you, as in [Foundations lesson 2](https://axis.mohome.net/Axis_ACAP_Tutorials/02-parameters/), is quick, but it's a plain list. It can't show whether a value makes sense, explain a mistake, or show what the app is doing. Your own page can.

This app is the load monitor of lesson 2, now with a page. It shows the load as it changes, draws a line at a limit you choose, and has three settings:

| Setting | Meaning | Allowed |
| --- | --- | --- |
| Name | The title of the page | 1 to 40 characters |
| Load limit | Above it, the load turns red | 0.1 to 100, with one decimal |
| Seconds between measurements | How often the app measures | 1 to 10 |

Two parts work together. The **page** in `app/html/` runs in your browser, and the **API** in `app/main.c` runs on the camera:

| Address | Method | What it does |
| --- | --- | --- |
| `api/history` | `GET` | The last measurements, for the chart |
| `api/live` | `GET` | Each new measurement, as in lesson 2 |
| `api/settings` | `GET` | The settings |
| `api/settings` | `POST` | Saves new settings, and answers with them |

Only administrators may open an app's settings, so the whole API has the access level `admin`.

![1: the browser gets the page's files, HTML, CSS and JavaScript, from the camera's web server. 2: the page asks the app's API for the settings and the last measurements. 3: the app sends each new measurement to the page. 4: when you save, the page sends the settings, and the app checks them and stores them as parameters.](images/how-it-works.webp)

## Build, install and run

If you opened a new terminal, load `camera.env` first. Then go to this lesson's folder, and build, install and start the app:

<!-- tabs:install -->
### cam.sh

```sh
cd ~/acap/Axis_ACAP_Tutorial_WebApps/lessons/03-settings-page
./build.sh
cam.sh install build/Web_3_Settings_page_1_0_0_aarch64.eap
cam.sh start web_page
cam.sh logs web_page
```

### curl

```sh
cd ~/acap/Axis_ACAP_Tutorial_WebApps/lessons/03-settings-page
./build.sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -F packfil=@build/Web_3_Settings_page_1_0_0_aarch64.eap \
  "http://$CAM/axis-cgi/applications/upload.cgi"
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=start&package=web_page"
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/admin/systemlog.cgi" | grep -i web_page
```
<!-- /tabs -->

Then open the page: on the camera's web page, go to **Apps**, and open the app's settings. Or go straight to `http://<camera address>/local/web_page/index.html`.

## What you should see

![The page: the name Hallway camera, the load now with a chart and a dashed line at the limit, and a form with the name, the load limit and the seconds between measurements. Below the Save button it says Saved.](images/page.webp)

The chart moves with every measurement. Change the name and the limit, and select **Save**: the title and the line follow at once, without loading the page again. The log says who did it:

```text
web_page[692535]: admin changed the settings
```

On AXIS OS 11.11, the line starts with `Somebody`: that version doesn't tell an app behind the reverse proxy who logged in.

Three things to try:

- **Restart the app** while the page is open. The page says *No connection to the app*, and *Live* again a moment later. What you typed is still there.
- **Name it** `<b>Hall</b>`. The page shows exactly those characters.
- **Open the page on your phone**, or switch your computer to dark mode.

## Use the API without the page

The page has no special rights. A script can use the same API:

```sh
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" -H 'Content-Type: application/json' \
  -d '{"name": "Load monitor", "limit": 2, "every": 0}' "http://$CAM/local/web_page/api/settings"
```

```text
{"error":"The time between measurements must be 1 to 10 whole seconds"}
```

The form in the page doesn't let you type a 0 there. But as you see, a request doesn't have to come from the page. That's why the app checks everything itself. The checks in the page are only there to help you.

## How the code works

The page is in [`app/html/`](app/html), and the API is [`app/main.c`](app/main.c), in C.

```tree
app/
├── manifest.json     settingPage: which page opens as the app's settings
├── main.c            the API
└── html/
    ├── index.html    what is on the page
    ├── style.css     how it looks, light and dark
    ├── app.js        connects everything
    ├── server.js     talks to the app
    └── chart.js      draws the chart
```

### 1. Your own settings page

```json
"settingPage": "index.html",
"reverseProxy": [
  { "apiPath": "api", "target": "http://localhost:2312", "access": "admin" }
]
```

`settingPage` names a file in `html/`, which the camera opens as the app's settings. The camera's web server sends these files itself; only the addresses under `api` go to the app.

> [!WARNING]
> The camera passes on every address that **starts with** `api`, not only those with a slash after it. A file with the name `api.js` never reaches the browser: the request goes to the app, which answers `404`. That's why the file here is called `server.js`.

The parameters have the type `hidden:string`, so the camera doesn't show them in a list of its own. The app stores them, and checks them first.

### 2. Modules

```html
<script type="module" src="app.js"></script>
```

```js
import { getHistory, getSettings, saveSettings, watch } from "./server.js";
```

With `type="module"`, a script can import functions from other files. Every current browser can do this by itself, so there is nothing to build. `server.js` knows the addresses, `chart.js` knows how to draw, and `app.js` connects them to the page.

All scripts are files of their own, and the page says that nothing else may run:

```html
<meta http-equiv="Content-Security-Policy" content="default-src 'self'" />
```

This rule, the **Content-Security-Policy**, tells the browser to use scripts, styles and data only from the camera. A script written inside the page doesn't run, so even if somebody gets HTML into it, it stays harmless. It also means that the page loads nothing from the internet, which would fail on a camera without internet anyway. The camera sends such a rule with the answers of your app, but not with the files in `html/`, so the page needs its own.

### 3. Talk to the app

```js
const response = await fetch(`api/${path}`, options);
const answer = await response.json().catch(() => ({}));
if (!response.ok) throw new Error(answer.error ?? `The camera answered ${response.status}`);
```

The address is relative, without a slash in front, so it belongs to the folder the page is in. `fetch()` doesn't fail when the app answers with an error, so the code looks at `response.ok` itself, and turns the app's own message into an error that the page can show.

### 4. Save without loading again

```js
form.addEventListener("submit", async (event) => {
  event.preventDefault(); // no page load: the script sends the settings
  if (saving) return;
  saving = button.disabled = true;
  typed = false;
```

While the request is on its way, `saving` and the button make sure that a double click doesn't save twice. You can go on typing: `typed` remembers that, and then the answer doesn't overwrite the form. When it works, the page uses the settings that the app sent back, not the ones it sent: what you see is what is stored. When it fails, the text stays in the form and the button comes back, so you can correct it.

### 5. Text is text

```js
$("name").textContent = document.title = settings.name;
```

`textContent` shows the name as it is. With `innerHTML`, the browser would read it as HTML, and a name such as `<img src=x onerror=...>` would run a script in the browser of every administrator who opens the page.

### 6. None of them when one is wrong

```c
const char* wrong = json ? read_settings(json, &settings) : "Send the settings as JSON";
json_decref(json);
if (wrong) {
    return send_error(connection, 400, wrong);
}
```

`read_settings()` checks all three settings before anything changes, and returns the reason when one is wrong. So a mistake in one never leaves you with half of the new settings.

`store()` then saves them with `ax_parameter_set()`, one after the other. If that goes wrong halfway, the app writes the old ones back. Storing can take a while, so it has a lock of its own, and the live values go on. At the next start, `load_settings()` runs the same checks on the stored values, and uses the standard ones if somebody has put something else there.

## Try it yourself

1. **Highest.** Show the highest load in the chart next to the memory. The page has everything it needs, so the app doesn't change.
2. **Another setting.** Add a memory limit: in the manifest, in `Settings`, in the form, and in everything that reads, checks, stores or sends the settings: search for `every` in `main.c` and `app.js` to find all the places.
3. **Standard values.** Add a button that fills the form with the standard settings, but doesn't save them yet.

## Build it with AI

An AI assistant can explain this app, change it, and help when something breaks. [Foundations lesson 6](https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/) shows how. Try the *Change it* exercise below yourself first, then with the assistant, and compare.

**Understand it.** In **Ask** mode:

```text
In lessons/03-settings-page, what happens from the moment I select Save until the page says Saved? Name each function in app.js, server.js and main.c, and say what happens when one setting is wrong.
```

**Change it.** This is exercise 1 from *Try it yourself*. In **Agent** mode:

```text
In lessons/03-settings-page, show the highest load of the measurements in the chart next to the available memory, for example "highest 2.31". Change only the files in app/html. Then build the lesson with ./build.sh and fix any errors.
```

**Check its work** before you keep it:

- It uses `textContent`, not `innerHTML`.
- It uses the measurements the page already has, and doesn't ask the app for them again.
- It adds no library, and nothing that comes from the internet.

**When it goes wrong**, paste the exact lines, not a description of them. For a page, the browser's console (F12) often says more than the app's log:

```text
The chart stays empty. Here is the browser's console, and the app's log:
<paste the lines>
```

> [!NOTE]
> **What we saw.** Claude changed only `app.js`, and the page worked without a fix from us. With the load above the limit, our page said `above the limit, highest 3.64, 525 MB memory available`, next to a current load of 2.40. The code takes the highest value from `history`, the measurements the chart draws, and writes it with `textContent`. The build doesn't check JavaScript: `./build.sh` also succeeds with a mistake in `app.js`. So open the page after a change like this one.

## If something goes wrong

<details>
<summary>The page stays at <code>Connecting</code></summary>

A script didn't load. Open the browser's developer tools (F12) and look for a red line in the **Console**. A `404` for a `.js` file means that its name is wrong, or that it starts with `api`.

</details>

<details>
<summary><code>No connection to the app</code></summary>

The page is open, but the app doesn't answer. Check that it runs, and read its log. Ten others watching at the same time also gives this message. The page keeps trying by itself.

</details>

<details>
<summary>Your change in the page doesn't show</summary>

The page's files are in the package: build and install the app again, and then reload the page.

</details>

<details>
<summary><code>Using the standard settings: ...</code></summary>

A stored parameter has a value the app doesn't accept. The rest of the line says which one. Save the settings once in the page to replace it.

</details>

<details>
<summary><code>Could not listen on port 2312</code></summary>

Another program uses the port. Change it in both places: `PORT` in `main.c` and `target` in `manifest.json`.

</details>

## Next

This is the last lesson of this track so far. For more ideas, look at the [other tracks](https://axis.mohome.net/Axis_ACAP_Tutorials/).
