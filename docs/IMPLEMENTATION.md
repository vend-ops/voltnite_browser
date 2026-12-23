# Implementation plan

[Stack and board port](FIRMWARE.md) · [Memory](MEMORY.md) · [HTTP and cache](CACHE.md) · [Screen map](ui/README.md)

## Delivery target

Read ordinary server-rendered articles, documentation, illustrated stories and simple galleries directly over Wi-Fi. The browser must stay responsive when images are large, Wi-Fi disappears or a page exceeds its budget. Prefer readable content over showing an empty page. A page that depends on an unavailable script must report that limitation.

The first demonstration on hardware should show two articles sharing a logo. Count network requests, navigate between the articles, then close and reopen the site. A single logo fetch before close and a new fetch after reopening demonstrate the intended lifecycle. Use a controlled HTTPS fixture server for testing only. The device performs parsing and rendering itself.

## Baseline and gaps

| Area | Current evidence | Work before public browsing |
|---|---|---|
| Local demo | [engine.c](../firmware/main/engine.c) reads packed HTML fragments, one shared stylesheet and a trusted script. | Separate source from parser. Add incremental parsing, defensive error handling, layout and content limits. |
| Limits | 16 KiB HTML, 64 elements, 11 div levels, simple selectors, baseline JPEG at supplied size. | Remove hard reliance on a whole document string. Keep explicit per-profile ceilings and readable partial-page errors. |
| Events | Click handlers use device.openPage and device.setText. A new trusted Duktape heap is created per page. | Add structured navigation and focus. Keep all device bindings invisible to website code. |
| Cache | [Host tests](../tests/cache_test.c) exercise two independent slots, expiry, LRU, replacement rejection, late completion and close/reopen. | Integrate with requests, HTTP rules, cancellation, decoded tiles and the UI owner. |
| Device | [Port](../firmware/main/port.c) has headless weak hooks. | Supply the actual pinout and screen sequence. Build and measure on both targets. |
| Product UI | [14 frames](ui/README.md) and offline hotspots. | Build native widgets from the designs. External services and calls remain concept screens. |

## Work packages in dependency order

### M1 · Reproducible build and board bring-up

- **Firmware engineer** — capture ESP-IDF commit, compiler, sdkconfig, module suffix and flash/PSRAM reports. Run host tests, then compile S3 and P4 using the [build instructions](FIRMWARE.md). Add target build checks to CI after the first reproducible builds.
- **Hardware engineer** — publish a reviewed board pin table, power sequence, bus mapping and touch part number. Implement the board hooks. Do not infer wiring from product renders.
- **Exit** — cold boot ten times on the primary board, verify color bars and five touch points, render the three local pages and run a 30-minute scanout test under Wi-Fi traffic. Save heap minimum and stack high-water reports. Record secondary-board compile or bring-up failures separately.

### M2 · Browser owner and memory accounting

- Introduce browser_manager, memory_manager and a fixed tab table. Keep application state in the browser owner. Separate active document, site and retained user assets. Add typed queue messages and generation checks before accepting any event.
- Wrap allocations by owner. Introduce a page arena, checked block pool, emergency native error view and optional allocation failures. Connect site_begin and site_close to a tab controller using fixture URLs first.
- **Exit** — close during every simulated state, immediately reuse the slot and confirm zero cache hits from old tokens. Repeat under the smallest [budget](MEMORY.md). No leaked leases, stuck input or cross-tab data.

### M3 · Wi-Fi and bounded website downloads

- Implement wifi_manager, URL resolver, HTTPS transport, certificate verification and event-based loading. Start with a controlled server, public anonymous GET, identity encoding and scripts disabled. Never feed untrusted HTML to the current demo interpreter.
- Define a source interface providing open, read, cancel and close for embedded files, HTTPS fixtures and later user-approved files. Send response metadata before body chunks. Show connecting, loading, stop, offline and retry states.
- **Exit** — validate split headers, split UTF-8, chunked and unknown-length responses, bad certificates, clock errors, loops, disconnects and truncated transfers. Confirm resource counters return to baseline after cancellation.

### M4 · Resource reuse and deletion

- Implement the header policy, request coalescing, cache keys, freshness arithmetic and close protocol in [CACHE.md](CACHE.md). Route all mutations through the browser owner. Instrument hit, miss, bypass reason, bytes avoided, pending blocks and close-to-drain time.
- Build two fixture origins with request counters. Serve a fresh shared stylesheet and logo plus no-store, expired and incomplete variants. Test delayed responses after tab ID reuse. Avoid disk caching.
- **Exit** — reproduce the worked trace exactly. Verify the same URL in two slots has two owners. Capture a directory listing before and after browsing. No website files should appear. Test ETag validation separately only after full refetch works.

### M5 · Document reader and layout

- Implement an incremental tokenizer with split-token tests, safe handling of unclosed elements and bounded entity expansion. Support headings, paragraphs, inline emphasis, links, lists, divs, article structure and image alt text. Discard active scripts.
- Build a compact document, cascade, block/inline layout, wrapping and hit testing. Resolve relative links and CSS. Start with colors, inherited fonts, width limits, padding, margins and simple flex. Add mobile viewport rules and reader fallback. Preserve scroll anchor during reflow.
- **Exit** — scroll a document taller than 32,767 pixels, follow links, use Back, handle long words and malformed markup. Test Latin and Hindi fixtures separately. Report missing glyphs or shaping as a limitation.

### M6 · Images and the first useful online release

- Add responsive image selection, dimension checks, lazy loading within one viewport ahead, placeholders, cancellation and a decoded-tile budget. Start with baseline JPEG. Test PNG alpha and WebP before enabling each codec. Include progressive JPEG detection and a fallback.
- Render content before images complete. Test scaled photos, repeated logos, mixed orientations and a failed image between two working ones. Track time to first text, visible image completion and peak heap independently.
- **Exit** — an illustrated article remains readable during a slow image load. An over-budget image yields a placeholder. A failed decoder does not interrupt the next image. Re-run M4 with real painted pages.

### M7 · Browser application and persistence

- Implement Home, keyboard, tab strip, overview, close, Wi-Fi UI and library against the [interaction contract](ui/README.md). Cache native chrome assets separately from website resources. Handle one active and up to three suspended slots.
- Implement explicit bookmarks and user saves with free-space checks. Ordinary history is volatile. Add a native clear-data command. Add basic GET forms only after URL encoding, navigation and focus tests.
- **Exit** — switch among four tabs under memory pressure, close in different orders, restart and inspect storage. Explicitly completed saves remain. Pending or implicit downloads do not.

### M8 · Optional scripting and compatibility review

- Evaluate QuickJS against the trusted demo with a controlled allocator, process-interrupt callback and stack limit. Map a small document interface, event listeners and timers. Destroy jobs with their document. Measure peak RAM, stack and latency against scripting disabled.
- Public scripts remain disabled until origin isolation, restricted host bindings, quotas, permission boundaries and an independent security review pass. Treat authenticated forms, cookies and cross-origin fetch as separate reviews. No direct hardware or file APIs for page code.
- **Exit** — an infinite loop is stopped without losing browser input, an allocation failure stays within its page and stale callbacks cannot affect a replacement document. Retain the read-only profile if the isolation target is unmet.

### M9 · Qualification and release decision

Run the same corpus on each qualified board. Use 100 recorded pages spanning 25 articles, 20 documentation pages, 15 public product pages, 15 illustrated stories, 10 galleries, 10 simple forms and 5 script-dependent controls. Record server date, URL or fixture revision, target build and expected content. Do not publish user credentials, saved page content or personal query strings.

Score each page as original layout usable, readable fallback, explicit unsupported, or failure. Report counts per category. Verify actual visible images and working links rather than relying on HTTP success. Publish a regression list. Do not infer universal compatibility from the controlled corpus.

| Measurement | Initial target | Evidence |
|---|---|---|
| First visible text | Under 3 s at p95 on a fixed local HTTPS fixture network | Navigation start to first text flush, 30 cold loads |
| Input | Under 100 ms at p95 | Tap to visible feedback during decode |
| Scrolling | At least 15 content updates/s | 10 s continuous drag with image loads |
| Cleanup | Zero old entries on close, zero leases after drain | Per-generation counters and delayed completion tests |
| Reliability | 1,000 navigation cycles plus 24 h soak without reset | Heap traces, largest free block, watchdog and crash logs |
| Storage | Zero implicit browsing artifacts after restart | Compare namespaces, SD tree and log output |

These targets are acceptance criteria, not measured device performance. If hardware misses a target, reduce concurrency, tile size or optional features before increasing the board specification.

## Next engineering handoff

Start M1 and the host side of M2 in parallel. M3 can use the fixture source before physical display readiness. M4 requires both the token lifecycle and the HTTP adapter. M5 can advance on recorded fixtures. Gate public traffic on safe parsing, HTTPS validation, resource limits and cancellation tests. Media playback, proprietary services, companion calling and JavaScript games have no dependency on the first reading milestone and are deferred.
