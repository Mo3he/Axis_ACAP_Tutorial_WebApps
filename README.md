# ACAP Tutorials: Web apps

[![Build](https://github.com/Mo3he/Axis_ACAP_Tutorial_WebApps/actions/workflows/build.yml/badge.svg)](https://github.com/Mo3he/Axis_ACAP_Tutorial_WebApps/actions/workflows/build.yml)
[![License](https://img.shields.io/github/license/Mo3he/Axis_ACAP_Tutorial_WebApps?style=flat)](LICENSE)
[![Super-Linter](https://github.com/Mo3he/Axis_ACAP_Tutorial_WebApps/actions/workflows/super-linter.yml/badge.svg)](https://github.com/Mo3he/Axis_ACAP_Tutorial_WebApps/actions/workflows/super-linter.yml)
[![Sponsor](https://img.shields.io/badge/Sponsor%20My%20Work-EA4AAA?style=flat&logo=github&logoColor=white)](https://github.com/sponsors/Mo3he)
[![Buy Me A Coffee](https://img.shields.io/badge/Buy%20Me%20A%20Coffee-FFDD00?style=flat&logo=buy-me-a-coffee&logoColor=black)](https://www.buymeacoffee.com/mo3he)

Hands-on tutorials for the web side of an [ACAP](https://developer.axis.com/acap/) app: a web API behind the camera's login, live values in the browser, and a settings page of its own. Every lesson is a small app in C.

**[Read the tutorials](https://axis.mohome.net/Axis_ACAP_Tutorial_WebApps/)**

-----
> **Disclaimer:** Independent, community-developed tutorials. Not an official
> Axis product and not affiliated with, endorsed by, or supported by Axis
> Communications AB. Use at your own risk.

## Overview

This is the Web apps track of the [ACAP tutorials](https://github.com/Mo3he/Axis_ACAP_Tutorials). Do the Foundations lessons there first: this track uses the same setup, `build.sh`, `cam.sh` and `camera.env`.

| Lesson | You learn to |
| --- | --- |
| [1. A web API with FastCGI](lessons/01-fastcgi/README.md) | Let the camera's web server pass requests to your app, with an access level for each address, and check everything that comes in |
| [2. A web server in your app](lessons/02-civetweb/README.md) | Use the CivetWeb library behind the camera's login, answer many browsers at once, and send live values |
| [3. A settings page](lessons/03-settings-page/README.md) | Build a page with live values, a chart and a form, and an API that checks and saves the settings |

## Compatibility

| | |
| --- | --- |
| AXIS OS | 11.11 up to 13. AXIS OS 13 needs [Developer Mode](https://axis.mohome.net/Axis_ACAP_Tutorials/00-setup/) for apps you build yourself. |
| Devices | Any Axis device that runs ACAP apps. |
| Architectures | `aarch64` (default) and `armv7hf` (`ARCH=armv7hf ./build.sh`). |
| Your computer | Windows 10/11 (WSL 2), Linux, macOS (Intel and Apple silicon), with Docker or Podman |

Tested on AXIS OS 11.11, 12.11 and 13.

## Installation

Set up your computer and camera with [Foundations lesson 0](https://axis.mohome.net/Axis_ACAP_Tutorials/00-setup/), then build any lesson:

```sh
cd ~/acap
git clone https://github.com/Mo3he/Axis_ACAP_Tutorial_WebApps.git
cd Axis_ACAP_Tutorial_WebApps/lessons/01-fastcgi
./build.sh
cam.sh install build/Web_1_FastCGI_1_0_0_aarch64.eap
cam.sh start web_fcgi
```

### With an AI assistant

The repository is set up for VS Code and AI coding assistants such as GitHub Copilot: [`AGENTS.md`](AGENTS.md) tells an assistant how the lessons build and run, `tools/sdk-headers.sh` copies the SDK's header files into `.sdk/` for code completion, and `.vscode/` has tasks to build, install and read the log. Every lesson has a *Build it with AI* section. [Foundations lesson 6](https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/) explains it all; run `tools/sdk-headers.sh` once in this repository too.

## Configuration

The apps of lessons 1 and 3 have settings, which you change on their own page (lesson 3), through their API, or with `cam.sh set` (then restart the lesson 3 app: it reads its settings when it starts). The lesson pages describe every setting. The tools read the same environment variables as in the [Foundations repository](https://github.com/Mo3he/Axis_ACAP_Tutorials#configuration).

## Ports & security

- The apps open **no ports to the network**. Lessons 2 and 3 listen on `127.0.0.1` only (ports 2311 and 2312); lesson 1 uses a socket file.
- Every request goes through the camera's web server, which checks the login and the access level from the manifest: viewer for reading in lessons 1 and 2, administrator for changes and for everything in lesson 3.
- Other apps on the same device can reach a port on `127.0.0.1` without a login. The lessons say what that means for your own app.
- Changes are accepted only as `application/json`, so another website can't make your browser send them.
- The apps check the length, type and range of everything they receive.
- All apps run as the camera's unprivileged app user, never as root.

## How it works

```text
Axis_ACAP_Tutorial_WebApps/
├── build-all.sh          maintainers: build every lesson into ./out (releases, CI)
├── lessons/NN-name/      one self-contained app per lesson
│   ├── README.md         the lesson text (also rendered on the website)
│   ├── build.sh          builds this lesson into ./build (identical in every lesson)
│   ├── Dockerfile        builds the app in the ACAP Native SDK image
│   └── app/              manifest.json, LICENSE, Makefile, C code
├── tools/
│   ├── cam.sh            install, start, stop, logs and settings over VAPIX
│   ├── devtest.sh        installs every lesson on real cameras and checks it starts
│   └── build-site.mjs    builds the website in docs/ from the lesson READMEs
├── site/                 website config, start page and styles
└── docs/                 the generated website (served at axis.mohome.net)
```

## Build from source

```sh
lessons/02-civetweb/build.sh             # one lesson, into lessons/02-civetweb/build
./build-all.sh                               # every lesson, both architectures, into ./out
RUNTIME=podman ./build-all.sh                # force Podman
```

### Website

```sh
npm ci
npm run site
```

Commit the regenerated `docs/` together with the change.

### Releases

```sh
VENDOR='<maintainer vendor>' VENDOR_ID=<maintainer vendorId> ./build-all.sh
tools/devtest.sh out 'user:password@camera1'
```

The packages and `out/device-tests.json` go on a draft GitHub release, which the maintainer's signing tools sign and publish. See [CONTRIBUTING.md](CONTRIBUTING.md) to add a lesson.

## Links

- Tutorials website: <https://axis.mohome.net/Axis_ACAP_Tutorial_WebApps/>
- Foundations: <https://axis.mohome.net/Axis_ACAP_Tutorials/>
- ACAP documentation: <https://developer.axis.com/acap/>
- Web server integration: <https://developer.axis.com/acap/how-to-guides/web-server-via-reverse-proxy/>
- CivetWeb: <https://github.com/civetweb/civetweb>
- ACAP Native SDK examples: <https://github.com/AxisCommunications/acap-native-sdk-examples>
- More Axis projects: <https://axis.mohome.net/>
- Axis Communications: <https://www.axis.com/>

## License

The code and text in this repository are licensed under BSD 3-Clause (see [LICENSE](LICENSE)). See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
