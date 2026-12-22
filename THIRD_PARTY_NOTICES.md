# Third-party notices

Lesson 1's package (`.eap`) contains only code from this repository. The packages of lessons 2 and 3 also contain CivetWeb. All of them link at run time against libraries that are part of AXIS OS (GLib, Jansson, fcgi, axparameter), which are not distributed here.

## Contained in the packages

| Component | License | Use |
| --- | --- | --- |
| [CivetWeb](https://github.com/civetweb/civetweb) 1.16 | MIT | The web server in lessons 2 and 3, linked into the app. Its license text is in the package's `LICENSE` file |

## Used to build the lessons

| Component | License | Use |
| --- | --- | --- |
| [AXIS ACAP Native SDK](https://github.com/AxisCommunications/acap-native-sdk) container image | Axis license terms | Compiler, libraries and `acap-build`, downloaded at build time |

## Used to build the website (development only, not distributed)

| Component | License |
| --- | --- |
| [marked](https://github.com/markedjs/marked) | MIT |
| [Playwright](https://github.com/microsoft/playwright) | Apache-2.0 |
| [sharp](https://github.com/lovell/sharp) | Apache-2.0 |

## References

The lesson code was written for this tutorial. The use of FastCGI and of CivetWeb behind the camera's reverse proxy follows the [ACAP Native SDK `web-server` examples](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/web-server) (Apache-2.0).
