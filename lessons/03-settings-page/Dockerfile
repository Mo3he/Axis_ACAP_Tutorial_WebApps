# Web apps 3: a settings page with a web API, with CivetWeb built from its source code.
# Build it with ./build.sh in this folder, or by hand as in Foundations lesson 1.
ARG ARCH=aarch64
ARG SDK_VERSION=12.10.0
ARG UBUNTU_VERSION=24.04

FROM docker.io/axisecp/acap-native-sdk:$SDK_VERSION-$ARCH-ubuntu$UBUNTU_VERSION

# CivetWeb as a static library, without the parts the app doesn't use: TLS (the
# camera's web server does that), CGI and serving files.
ARG CIVETWEB_VERSION=v1.16
RUN git clone --quiet --depth 1 --branch "$CIVETWEB_VERSION" https://github.com/civetweb/civetweb.git /opt/civetweb && \
    . /opt/axis/acapsdk/environment-setup* && \
    make -C /opt/civetweb lib COPT="-DNO_SSL -DNO_CGI -DNO_FILES"

WORKDIR /opt/app
COPY app/ ./
# The manifest has placeholder vendor details. Set your own with
# VENDOR="Your Company" VENDOR_ID=<your Developer Mode vendorId> ./build.sh
ARG VENDOR
ARG VENDOR_ID
RUN if [ -n "$VENDOR" ]; then \
        jq --arg v "$VENDOR" '.acapPackageConf.setup.vendor = $v' manifest.json > m.tmp && mv m.tmp manifest.json; \
    fi && \
    if [ -n "$VENDOR_ID" ]; then \
        jq --arg id "$VENDOR_ID" '.acapPackageConf.setup.vendorId = $id' manifest.json > m.tmp && mv m.tmp manifest.json; \
    fi
# CivetWeb becomes part of the app, so its license goes into the package too.
RUN { printf '\n\nThis app contains CivetWeb:\n\n'; cat /opt/civetweb/LICENSE.md; } >> LICENSE
RUN . /opt/axis/acapsdk/environment-setup* && acap-build .
