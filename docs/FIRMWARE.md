# Firmware architecture and technology decisions

[Project](../README.md) · [Milestones](IMPLEMENTATION.md) · [Memory](MEMORY.md) · [Cache policy](CACHE.md)

## Scope and board boundary

One source tree builds separate target binaries. Start with the S3 N16R8, a DWIN LI48800T043TD3098 ST7701S panel and touch hardware if fitted. Next qualify a 16 MiB PSRAM S3 variant and a P4 board with a wireless companion. Confirm the exact module suffix, flash mode, IO voltage and PSRAM configuration from the board BOM before reusing a schematic. The P4 needs an external Wi-Fi path such as a C6. Its JPEG peripheral can accelerate supported JPEG streams. Keep a software path for the S3.

Use the same core on the desktop with monotonic time, fixture files and a framebuffer sink. Keep all GPIOs, memory capabilities, panel timings and radio details behind board-specific adapters. The browser itself never touches a pin.

## Layer by layer

“Demo” means present in the local source. “Plan” and “evaluate” denote work still required. No additional per-layer task is implied.

| Layer | Technology | Responsibility and interface | State |
|---|---|---|---|
| Build | ESP-IDF 5.5.x, CMake, C11, Python | Generate a read-only demo asset table, choose target, declare components and pin versions. Record sdkconfig per board. | Demo, target builds pending |
| Boot | app_main, NVS, esp_timer | Bring up diagnostics, check PSRAM, initialize display and show native Home before starting network work. NVS stores approved settings only. | Partial |
| Scheduling | FreeRTOS tasks, queues, task notifications | Pass bounded messages with slot and generation. Never wait on TLS or files inside a paint callback. | Plan |
| Display | esp_lcd, ST7701S control channel + parallel RGB | Configure panel and timings before attaching the initialized panel. Copy complete RGB565 rectangles, release LVGL draw buffers after completion. | Adapter only |
| Input | I²C touch or actual board controller, GPIO | Calibrate orientation, debounce, classify drag vs tap, route keyboard and focus. Boot and reset remain service controls. | Demo coordinate injection |
| Browser chrome | LVGL 9.2.2 | Native back, address, cancel, tabs, settings, keyboard, errors and trusted origin indicator. Separate it from page pixels. | LVGL demo, UI concepts |
| Radio | esp_wifi, esp_netif, event loop, lwIP | Connect with bounded retries, wait for IP, cancel on disconnect, then resume user-selected safe requests. P4 uses expansion adapter. | Plan |
| HTTPS | esp_http_client, mbedTLS, certificate bundle, SNTP | Require valid time, hostname and trust chain. Expose status, headers and byte chunks. Recheck redirects. | Plan |
| Resource scheduler | Small priority queue + reusable byte blocks | Resolve URLs, deduplicate requests within one document, apply limits, backpressure and cancellation. | Plan |
| Resource cache | C site_cache, ESP heap capabilities | Store small complete responses under a tab token and variant key. Enforce byte/entry caps. No global URL cache. | Standalone, host tested |
| HTML | Current fragment parser, planned streaming tokenizer | Handle UTF-8 split across chunks, entities, malformed tags, void elements and a bounded open-element stack. Produce compact nodes. | Demo subset |
| DOM | Index-based C arrays, string arena | Track parent, sibling, source text and attributes. Invalidate dirty subtrees on mutation. Use 32-bit document offsets and scroll coordinates. | Plan |
| CSS | Small cascade and computed-style table | Parse tag/class/id, inheritance, specificity, order, box model, responsive widths, typography, flex rows and columns. Ignore unsupported declarations. | Demo subset |
| Layout | Custom block and inline flow with text measurement | Compute line breaks, boxes and link hit regions. Reserve image dimensions. Reflow anchored to the visible paragraph when image size changes. | Plan |
| Paint | LVGL draw primitives + clipped display list | Keep native controls as widgets. Batch web text and image draw operations per viewport. Avoid one permanent widget for every page node. | Demo uses widgets |
| Fonts | Montserrat baseline, evaluate subset fonts and shaping | Cache glyphs. Test Devanagari conjuncts and matras before claiming Hindi support. Use fallback glyphs for unsupported runs. | Latin demo |
| Images | LVGL TJpgDec, evaluate libpng, libwebp, P4 JPEG | Inspect header, choose source for target width, bound scratch space and decode scaled tiles where supported. | Baseline JPEG demo |
| JavaScript | Duktape 2.7.0, evaluate QuickJS behind a VM interface | Trusted demo callbacks only. Measure stack, quotas and termination before changing runtime. DOM and fetch bindings belong to the host. | Demo only |
| Local files | Embedded assets, later FATFS microSD | Read approved books and user saves by ID. Enforce path limits, file caps and removal handling. Browser cache stays in RAM. | Packed demo |
| Preferences | NVS + native settings | Persist Wi-Fi provisioning only with consent. Keep passwords, URLs and tokens out of logs. Separate chrome preferences from site state. | Plan |
| Bluetooth | ESP-IDF NimBLE + companion protocol | Later optional authenticated pairing, explicit user approval for contacts and actions. Keep private data outside page JS. | Concept |
| Diagnostics | esp_timer, heap_caps, task watermarks, watchdog | Record latency, peak bytes, largest block, queue depth, failures and render statistics by opaque navigation ID. | Plan |

## Ownership and message flow

```mermaid
flowchart TD
    UI["LVGL owner"] -->|intent| B["Browser owner"]
    B -->|request| N["Network worker"]
    N -->|headers and bytes| B
    B --> C["Private resource cache"]
    B --> D["DOM and styles"]
    B -->|image job| I["Decode worker"]
    I -->|tile handle| B
    D --> P["Layout and paint list"]
    P -->|immutable frame| UI
    UI -->|flush complete| B
```

1. Keep the prototype's single rendering task until the board is stable. Split blocking IO first. Start with no fixed core affinity and measure scheduling under Wi-Fi load.
2. Browser task owns slots, URL state, cache metadata, DOM and JS. Native UI owns all LVGL calls. Dispatch typed events such as NAVIGATE, HEADERS, BODY_BLOCK, EOF, FAIL, TILE_READY, CLOSE and RELEASE. Never post a pointer into a destroyable page arena.
3. Each message carries slot ID, monotonic document generation, request ID, event kind and leased block index. A worker owns a block until a successful send transfers ownership. The recipient returns it exactly once even when stale. Reserve a control path for CLOSE so a full data queue cannot block cancellation.
4. Run one TLS transfer and one decode job initially. Use a four-block data queue and a separate control notification. Stop reading when blocks are exhausted. Every worker checks cancellation between bounded operations. Timeouts are errors with cleanup.
5. Let input and display run independently of page parsing. Publish immutable paint buffers, keep the previous one until flush acknowledgement, and release referenced image tiles only after the UI fence. Cancelled generations may return buffers but cannot publish more work.

## Board bring-up

After following the root setup instructions, run the following from firmware with ESP-IDF exported. Use separate config and build directories.

```sh
idf.py -B out-s3 -D SDKCONFIG="$PWD/sdkconfig.s3" -D IDF_TARGET=esp32s3 build
idf.py -B out-p4 -D SDKCONFIG="$PWD/sdkconfig.p4" -D IDF_TARGET=esp32p4 build
```

The bundled defaults use a small demo partition layout. Select real flash size, PSRAM and partition map in menuconfig. Reserve space for a second OTA slot before adding OTA. Do not flash unknown pin mappings.

- Add one board source in [main/CMakeLists.txt](../firmware/main/CMakeLists.txt). Override board_init and board_tap from [port.c](../firmware/main/port.c). Match the module pinout, USB pins, straps, power rails, backlight current driver and FPC orientation to a reviewed schematic.
- Verify the panel's 24-bit input wiring for a 16-bit RGB565 source, unused low bits, IO levels, control sequence, porch timing, clock polarity, reset and backlight sequencing. The connector pin count does not establish compatibility.
- Attach the framebuffer panel with browser_attach_rgb. Current [adapter](../firmware/main/rgb_port.c) assumes synchronous consumption of the source. An asynchronous DMA implementation must postpone flush-ready until transfer completion.
- Run red, green, blue, checkerboard, orientation and corner touch tests. Turn on Wi-Fi traffic and flash writes while watching scan stability. Save measured timing, module suffix and heap traces in a board report before enabling page downloads.

## Dependency experiments

Compare a streaming parser with [Lexbor](https://github.com/lexbor/lexbor) or [litehtml](https://github.com/litehtml/litehtml) on the same local fixtures. Measure linked size, internal and external peak heap, slowest layout slice and text fidelity. Select one implementation per build. Keep QuickJS optional. V8 does not supply the DOM and a V8 platform port would be a separate research effort. Never connect the trusted demo parser or device APIs directly to public content.

### Engineering references

- [Espressif RGB LCD](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/peripherals/lcd/rgb_lcd.html) and [P4 JPEG](https://docs.espressif.com/projects/esp-idf/en/stable/esp32p4/api-reference/peripherals/jpeg.html)
- [DWIN display specification](https://evelta.com/content/datasheets/353-LI48800T043TD3098.pdf) and [P4 Wi-Fi expansion](https://docs.espressif.com/projects/esp-idf/en/stable/esp32p4/api-guides/wifi-expansion.html)
- [QuickJS memory and execution controls](https://bellard.org/quickjs/quickjs.html) and [V8 responsibilities](https://v8.dev/docs)
