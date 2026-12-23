# Memory and display engineering

[Architecture](FIRMWARE.md) · [Cache lifetime](CACHE.md) · [Test gates](IMPLEMENTATION.md)

## Allocation envelopes

Treat these as proposed **upper bounds in KiB**, not measurements or promises of usable RAM. Flash capacity is independent of PSRAM. HAL must measure what is actually available after SDK initialization. On boot, choose the smallest profile that meets the use case and fits the measured heaps. If even the 8 MiB profile fails, start a local diagnostic screen and disable network loads. Avoid reserving every arena at its maximum.

| PSRAM owner | S3 8 MiB | S3 16 MiB | P4 32 MiB | Release point |
|---|---:|---:|---:|---|
| RGB565 scanout | 750 | 1,500 | 1,500 | Display shutdown |
| UI, fonts, paint list | 512 | 768 | 1,536 | Frame acknowledgement or LRU |
| Network payloads and external TLS allocations | 512 | 768 | 1,024 | Request/connection close |
| Streaming HTML and strings | 512 | 1,024 | 2,048 | Page exit |
| Nodes, CSS and layout | 1,024 | 2,048 | 4,096 | Page exit |
| Decoder workspace and visible tiles | 1,024 | 2,048 | 4,096 | Scroll, pressure, exit |
| Optional JS heap | 1,024 | 2,048 | 4,096 | VM teardown |
| Resource bodies, all slots | 512 | 1,024 | 2,048 | Eviction or site close |
| Tabs, preview and cache metadata | 256 | 512 | 1,024 | Tab close |
| Other application allocations | 512 | 1,024 | 2,048 | Owner specific |
| **Unassigned headroom** | **1,554** | **3,620** | **9,252** | Never count this as free until measured |
| **Physical profile** | **8,192** | **16,384** | **32,768** | |

For four slots, set a fixed per-slot body cap of 128, 256 or 512 KiB respectively. A 200 KiB object on the smallest profile may stream to the decoder but bypass storage. Never reserve four active DOMs or four script heaps. Only the foreground document gets those budgets. The optional script allowance remains unused during public document tests.

## Internal SRAM and bandwidth

- Track MALLOC_CAP_INTERNAL with MALLOC_CAP_8BIT, internal DMA-capable blocks, and MALLOC_CAP_SPIRAM separately. Capability sets overlap. Never add them to estimate physical free memory.
- Reserve internal space for ISR data, driver descriptors, radio buffers, task stacks, RTOS queues and allocations that cannot use external RAM. Measure TLS internal peak in addition to the PSRAM row. The current prototype asks for a 32 KiB browser task stack and a static 16-line RGB565 draw buffer of 15,360 bytes. This is separate from scanout.
- Example optional bounce pair at ten lines each costs 19,200 bytes. Confirm supported memory type and alignment for each board. Do not allocate these on every navigation. A single 480 × 800 × 2 frame consumes 768,000 bytes. At 60 Hz the active payload alone is 46.08 MB/s. Actual panel timing must be validated.
- RGB DMA, CPU copies, flash reads and cache writes compete for bandwidth. Measure under concurrent radio, scrolling and flash activity. If scanout shifts, inspect PCLK and timings, use smaller tile updates, evaluate internal bounce buffers, and avoid flash writes in the hot path. Reducing repaint frequency alone does not stop scanout.
- Allocate required framebuffers before the network starts, using the display driver's allocation path. Reject an optional second framebuffer when the largest suitable block is too small. Fall back to a single framebuffer with synchronized updates.

## Ownership rules

| Lifetime | Examples | Rule |
|---|---|---|
| Boot | Display, persistent native chrome, fixed slot table | Stable addresses throughout uptime. Never allocate the slot table on a task stack. |
| Site | Resource bodies, validators, ephemeral site permissions | Belong to one slot and one top-level origin. Never shared. |
| Document | Node arena, text, layout, transient JS, form values | Free as a group after last renderer reference retires. |
| Request | Headers, compressed input, decoder scratch | Return every leased block on EOF, error, cancellation or timeout. |
| Frame | Draw list, visible glyph and image references | Hold a bounded lease until flush acknowledgement. |

Use checked arithmetic for offsets, dimensions and stride. Store offsets into arenas rather than pointers into moving arrays. Deduplicate tag names and shared computed styles. Use indexed nodes and 32-bit document Y positions. Reuse a four-block 4 KiB transfer pool initially. Fixed blocks reduce churn. Avoid any allocation based only on a response's advertised length.

The existing demo embeds local files in flash. Its default Duktape heap has no application quota. The proposed memory manager must intercept native and VM allocations before running untrusted documents. In the standalone cache, used counts body bytes only. Account separately for the slot struct, allocator overhead and temporary duplicate of the input during site_put. The caller retains its input. Charge both copies or bypass insertion.

## Image example

A 1920 × 1080 JPEG expanded to full RGB565 occupies 4,147,200 bytes, even when the compressed file is small. A 480 × 270 output occupies 259,200 bytes. One 480 × 32 RGB565 tile costs 30,720 bytes. Prefer a responsive source near the viewport width. Read headers before decoding, retain aspect ratio, reserve the layout box, and decode scaled blocks where supported. A format that requires a full-size canvas must pass a peak-memory check first. Otherwise use alt text and a retry action. Do not retain full decoded images in the HTTP cache.

## Pressure and instrumentation

1. At boot, before TLS, after first paint, after decode and after close, log free bytes, largest block and minimum free by capability, per-owner current and peak bytes, task stack high-water marks, active leases, queue depth and elapsed milliseconds. Use anonymous slot numbers. Never log credentials, URLs with queries or bodies.
2. Initial warning criterion is less than 20% free measured external heap or a largest block smaller than the next required contiguous allocation. Stop prefetch, discard off-screen tiles and stale entries, then unpinned least-recently-used compressed data. Retain room for an error screen.
3. At less than 10% free or a failed required reservation, suspend background slots, reduce decode size and retry once. If the required allocation still fails, cancel the document, release its resources and show a native low-memory message. Keep the input loop alive.
4. Establish an internal SRAM floor from measured maximum radio, TLS and display demand plus margin. Refuse new work below that floor even when PSRAM is plentiful. Recheck after each SDK, board or codec change.
5. After warm-up, compare settled free memory and largest blocks across 1,000 cycles. Require zero outstanding application leases for closed slots and investigate any downward trend. A stable total with shrinking largest block suggests fragmentation. Run heap tracing on board and leak instrumentation on a supported host.

[ESP-IDF heap capabilities and diagnostics](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/system/mem_alloc.html) · [RGB DMA and bounce buffers](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/peripherals/lcd/rgb_lcd.html)
