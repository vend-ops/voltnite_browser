# Voltnite Browser

An independent embedded browser experiment for the ESP32-S3 and ESP32-P4. The reference screen is a portrait 4.3-inch DWIN 480 × 800 IPS panel. The primary use case is reading image-rich articles and comics directly on the device without a rendering server.

**First online milestone** · Load a public HTTPS article, render text before off-screen images, follow a link on the same site without downloading a fresh shared image twice, then discard the site's cache on departure or tab close.

| [Wireframe](docs/ui/00-Wireframe.png) | [Home](docs/ui/01-Home.png) | [Tab overview](docs/ui/02-Tabs.png) |
|---|---|---|
| ![Wireframe](docs/ui/00-Wireframe.png) | ![Home](docs/ui/01-Home.png) | ![Tabs](docs/ui/02-Tabs.png) |

[All 14 screens and interaction notes](docs/ui/README.md) · [Implementation plan](docs/IMPLEMENTATION.md) · [Firmware and stack](docs/FIRMWARE.md) · [Memory budgets](docs/MEMORY.md) · [Download, reuse and deletion](docs/CACHE.md)

## What runs today

| Part | Evidence and limits |
|---|---|
| [Local renderer](firmware/main/engine.c) | Host-tested C renderer using LVGL, embedded baseline JPEGs, a small HTML/CSS subset and trusted Duktape handlers. 25 demo navigation cycles. |
| [Resource cache](firmware/components/site_cache) | Standalone C component tested on host for 1,000 cycles. The network loader and tab controller still need to call it. |
| [Clickable design](docs/ui/index.html) | Open locally after cloning. The PNG screens simulate user journeys. No device actions, live websites or calls. |
| ESP-IDF board port | Build definitions and a framebuffer adapter exist. Target builds, pin mapping, PSRAM fit and display bring-up remain unverified. Default board hooks are headless. |

Use only trusted local assets in this revision. The demo has no isolation for downloaded scripts. The goal is useful document browsing with an explicit compatibility report. Large JavaScript applications, protected playback, games and independent telephone calls are outside the first release.

## Try it

From the repository root on a development machine with a C11 compiler, make and Python 3, run the cache suite without network access.

```sh
make test
```

To exercise the local renderer, use the following commands. The setup step downloads hash-pinned LVGL 9.2.2 and Duktape 2.7.0 sources and their licenses. It writes only under firmware/components. An offline directory containing lv.tar.gz and duk.tar.xz can be passed to setup.py instead.

```sh
cd firmware
python3 setup.py
make -j4 test
python3 preview.py
```

The optional preview requires Tkinter. For a headless run, use `./build/reader home.ppm 240,656 panel.ppm 240,603 end.ppm` inside firmware. Edit [the test site](firmware/site) and rebuild. Do not embed docs/ui in the device binary.

## What happens to my data?

The proposed default is one private RAM cache per open tab and top-level origin. A same-origin page may reuse fresh assets. Leaving the origin, going Home or closing the tab immediately revokes access and drops its resource entries. Switching tabs can suspend the document without closing the site. Explicitly saved files and bookmarks are separate. [Read the exact lifecycle](docs/CACHE.md) for in-flight transfers, redirects and errors.
