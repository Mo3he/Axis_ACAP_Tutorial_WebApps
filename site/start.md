---
title: Web apps
---

## What you'll build

Three small apps with a web side, each behind the camera's own login:

1. **A web API with FastCGI.** The camera's web server passes requests to the app. Anyone who can log in may look, and only administrators may change something.
2. **A web server in the app.** With the CivetWeb library, the app answers many browsers at once, and sends each new measurement the moment it's there.
3. **A settings page.** A page with live values, a chart and a form, which saves without loading again and explains what's wrong.

## Before you start

Do [Foundations lessons](https://axis.mohome.net/Axis_ACAP_Tutorials/) 0 to 4 first (lesson 5, debugging, and lesson 6, coding with an AI assistant, are recommended too). This track uses the same computer setup, `build.sh`, `cam.sh` and `camera.env`, and builds on settings and on the web page of lesson 4.

You need an Axis device with AXIS OS 11.11 up to 13. If your camera only accepts HTTPS, as new AXIS OS 13 cameras do, use `https://` and `-k` in the `curl` commands, as [Foundations lesson 0](https://axis.mohome.net/Axis_ACAP_Tutorials/00-setup/) explains.

## Which way in?

A request from a browser always goes to the camera's own web server first. There are three ways from there to your app:

| | Your own small server (Foundations 4) | FastCGI (lesson 1) | A web server library (lessons 2 and 3) |
| --- | --- | --- | --- |
| Who reads the HTTP request | Your code | The camera's web server | The library |
| Reaches the app through | A port on `127.0.0.1` | A socket file | A port on `127.0.0.1` |
| Many requests at once | No | Only with threads of your own | Yes |
| Live values | No | Not a good fit | Yes |
| Choose it for | Learning how it works | A small API | Live pages and bigger APIs |

In all three, the manifest says who may use which address, and the camera checks the login.

> [!NOTE]
> Older examples use a fourth way, the `axhttp` library. Axis has replaced it with the ways above, so don't start a new app with it.
