#!/usr/bin/env bash
set -euo pipefail

mkdir -p "$1"
cd "$1"
gh release download v0.7.3 -R webosbrew/ares-cli-rs \
    -p ares-package_0.7.3-1_amd64.deb
gh release download v20261017-2d5a7b6 -R webosbrew/dev-toolbox-cli \
    -p 'webosbrew-toolbox-*_0.10.0-1_amd64.deb'
gh release download webos-b17b4cc -R openlgtv/buildroot-nc4 \
    -p arm-webos-linux-gnueabi_sdk-buildroot.tar.gz

sha256sum -c - <<'SUMS'
42dfc3822d15e73285d3dc537042f34c5ac8474dbea5958e83a0aa9aa91ab1b2  ares-package_0.7.3-1_amd64.deb
91b1415cc791a22b5871e6717cd83ec82d41e54b42442a47f55e5ea9e53badaf  webosbrew-toolbox-elf-verify_0.10.0-1_amd64.deb
25fee8952f02ea570009cfb3aeaa101759036f24245fc6069d9d454e81a605b9  webosbrew-toolbox-fw-symbols_0.10.0-1_amd64.deb
db336d8971e96d94d05f9ae78c4e6eb22c1dbd6cdfa26e73e348d0678954bb0f  webosbrew-toolbox-gen-manifest_0.10.0-1_amd64.deb
eb0faf0f4bf616b14ffb6bdec811a474bb551eff345251aa594066883a8987cf  webosbrew-toolbox-ipk-verify_0.10.0-1_amd64.deb
1f69af43caac4b6898d8f0323c975be60af04abdd1e1c144773072b28c961c20  arm-webos-linux-gnueabi_sdk-buildroot.tar.gz
SUMS
