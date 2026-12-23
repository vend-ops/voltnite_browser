# Website download, cache reuse and immediate deletion

[Architecture](FIRMWARE.md) · [Memory envelopes](MEMORY.md) · [C component](../firmware/components/site_cache/site_cache.c) · [Tests](../tests/cache_test.c)

## User-visible policy

A website session is one open tab visiting one **top-level origin**. The origin is the scheme, normalized host and effective port. A different subdomain, scheme or non-default port starts another session. A path or query change is a page change within the session. A third-party image never changes the tab's top-level owner.

The default cache is private, temporary and RAM-only. Maintain a stable slot plus a monotonically increasing document generation. Reuse applies to complete, eligible responses inside the current tab's current site. A tab switch keeps the site open. Closing its website by visiting Home or a different origin ends the session even if the tab itself stays open.

| Event | Keep | Discard immediately |
|---|---|---|
| Fragment jump | Current document and site entries | Nothing |
| Follow same-origin link | Fresh eligible bodies under existing keys | Old page state and old jobs, subject to frame release |
| Reload | Entries eligible for revalidation | Obsolete document and in-flight work |
| Switch tab | Bounded metadata, optionally eligible bodies and a small preview | Active VM, DOM and tiles on suspension |
| Resume | Reload from fresh entries where possible | Old worker results |
| Cross-origin navigation, redirect or Home | Other open slots and deliberate user saves | All departing site data in this slot, including linked CDN assets |
| Close tab or last tab | Other slots, settings and user saves | This slot's site data, URL, history stack and preview |
| Clear browsing data | Explicit files, bookmarks and device settings | All browsing slots and transient state |
| Restart | Explicit files, bookmarks and preferences only | No page cache or session restoration from flash |

Selecting another page on the same origin is the reuse window. For stricter privacy a future option can call site_close on every document change. Normal history is tab-local and temporary. Cross-origin Back is unavailable in the initial privacy profile because the previous URL is dropped. Offer an explicit bookmark before leaving if the user wants to keep it.

## Fetch pipeline

```mermaid
flowchart TD
    A["Navigation intent"] --> B{"Origin changed?"}
    B -->|Yes| C["Revoke old session"]
    B -->|No| D["Advance document generation"]
    C --> D
    D --> E{"Fresh matching entry?"}
    E -->|Yes| F["Feed parser or decoder"]
    E -->|No| G["Open verified HTTPS request"]
    G --> H{"Response valid?"}
    H -->|No| I["Drop partial body and release blocks"]
    H -->|Yes| J["Stream bounded chunks"]
    J --> F
    J --> K{"Complete and eligible?"}
    K -->|Yes| L["Publish in slot cache"]
    K -->|No| M["Discard staging buffer"]
```

1. Resolve relative references against the document base. For public browsing accept HTTPS only initially. Reject embedded credentials and unsupported schemes. Keep a path's case and query order. Drop fragments from resource keys. Never truncate keys or use a hash alone to assert equality.
2. Confirm Wi-Fi, IP and valid system time. Use esp_http_client with server verification and the certificate bundle. Disable automatic redirects and evaluate each Location. Stop after five hops, reject downgrade and loops, and close the previous top-level session before following a new origin. Never forward credentials across origins.
3. Start with public GET only, one active transfer and a bounded queue. Prioritize document, blocking CSS, visible images, then below-fold assets. Coalesce identical requests only within the current generation. Pause background work while scrolling. Keep Stop available.
4. Use open, fetch_headers and incremental read. Check status, MIME type, size and encoding before dispatch. Start with identity encoding. Add bounded gzip support after split-stream tests. Reject unsupported encodings without passing compressed bytes to the HTML parser. Never assume a single read contains an entire tag or image.
5. Initial limits for the 8 MiB profile are 4 KiB read blocks, 8 KiB cumulative headers, 256 KiB expanded HTML, 64 KiB CSS per file, 2 MiB compressed image input, 4 megapixels source, 64 resources and 4 MiB cumulative wire payload per navigation. Reject integer overflow and charge actual bytes even for chunked or unknown lengths. These are experimental ceilings. The memory manager can decline earlier.
6. Set a 5 s connect deadline, 5 s idle deadline, 30 s per resource and 60 s page ceiling for fixtures. Retry a transient safe GET once with backoff if no body was consumed. Otherwise reset parser state before an explicit retry. Never retry a certificate error automatically.
7. Deliver streaming tokens or pixels as available. Keep tentative bodies separate. Publish only on validated completion after checking response length, decoder integrity and the token. Partial, cancelled, corrupted and rejected bodies never enter the reusable cache. Close transport and return all blocks on every exit.

## HTTP rules and implementation boundary

This is a deliberately conservative subset of [RFC 9111](https://www.rfc-editor.org/rfc/rfc9111.html). The C component accepts opaque keys and monotonic deadlines. The future HTTP layer must parse headers and enforce policy **before** calling it.

| Condition | First implementation |
|---|---|
| GET 200, explicit positive max-age, supported content and no credentials | Compute remaining freshness using response age, Date, Age and transit time. Cap remaining lifetime at 300 s. Convert to monotonic milliseconds with checked arithmetic. |
| No freshness information, invalid time or conflicting directives | Stream without storing. |
| Request or response no-store | Skip lookup where applicable, forget the matching entry, never stage a cache copy or thumbnail. |
| no-cache, max-age=0, private, Authorization, Cookie, Set-Cookie, Vary star, partial responses | Conservative bypass and drop prior matching entry. Site accounts are outside this phase. |
| Supported Vary | Include actual request values of all listed headers. If any field cannot be normalized, bypass storage. Start by bypassing every Vary response until key construction is tested. |
| Expired entry or forced reload | Initial implementation refetches, removing the old entry. Never serve stale after an error. |
| Later validator support | Retain stale data only in an inaccessible validation state within this session. Send If-None-Match or If-Modified-Since. Merge eligible 304 metadata and use the exact retained body. Missing body requires a fresh unconditional GET. 200 replaces it atomically. |

Use a length-delimited key containing method, exact canonical resource URL with query, resource type, credential mode and supported request variant values. The slot and its site session provide the outer partition. For the first milestone use fixed anonymous headers, no cookies and no cross-origin subresources. Later allow approved passive CDN images with separate origin checks, limited redirects and no credential forwarding. Never use page cache as a substitute for a cookie jar.

## C component contract

- Create four zero-initialized site_cache objects with stable addresses for the entire boot. Only the browser task calls them. No allocation of these objects on a worker's stack. Do not zero a slot's generation on close.
- Call site_begin for a validated navigation with a canonical origin and fixed nonzero limit. Same origin advances generation and keeps eligible bodies. Changing origin or budget clears the whole slot. A zero token means failure. Invalid inputs must not be converted into guessed origins.
- Each slot has 12 entries, at most 127 origin bytes and 255 key bytes plus terminators. Bypass overlong keys. Use a no-cache path for overlong origins. The prototype fails closed. Site_get returns a borrowed read-only slice with a length. Consume synchronously or copy into a charged worker block before any other cache operation. Never pass borrowed storage to site_put.
- On site_put, the caller owns the input and releases it even after rejection. The cache copies accepted data, evicts expired and least-recently-used entries as needed, and never exceeds its body limit. An allocation failure can discard older values. Treat it as a miss and continue rendering when possible.
- Current site_get drops an expired match. Stale revalidation, HTTP parsing, worker cancellation, cookie isolation and frame fences are planned integration work. The demo engine does not invoke this component yet.

## Close protocol and races

1. Accept CLOSE on a priority control channel. Mark the slot closing, clear the visible thumbnail and detach the document. Call site_close synchronously on the owner task. It invalidates the token, drops all cached bodies and clears the origin. No TTL wait or routine background sweep.
2. Cancel DNS/HTTP reads, decode jobs, retries, timers and JS execution. Signal the transport owner to close its handles. Do not free another task's live stack or buffer. A late producer submits only its token and an owned block. On mismatch, return the block and do nothing else.
3. Clear the old canvas with a safe frame. Retire all remaining screen references after the display flush fence. Release parser arenas, styles, VM, forms, per-site cookies, thumbnail, pending decode and staged bytes. Zero sensitive owned buffers before release where applicable. Count outstanding leases by generation.
4. The event path must deny all reuse immediately. Worker cleanup can finish later. Target a 100 ms UI response and a 2 s drain on the fixture network, measure both. On timeout quarantine the old leases, record the failure and stop admitting work when quotas are exhausted. Never force-free live DMA memory.
5. Reopen with a new generation. The shared URL alone can never authorize a write. Closing one tab must leave another tab on the same URL intact.

RAM release means loss of browser access, not a forensic wipe of every hardware cache. Do not write browsing bodies to NVS, logs, crash reports or SD in this mode. A future disk cache would need a separate opt-in policy, crash recovery and storage deletion tests. Keep it disabled under this requirement.

## Download versus Save

Regular downloads for rendering are temporary. Only an explicit Save action can create a durable file. Ask for the destination and size, reserve space, sanitize the name, reject traversal and unwanted overwrites, and write to a separate temporary file on user storage. Check completion, sync and rename. Cancel unfinished saves and delete partial files on tab close. On restart remove only application-owned abandoned partials. A completed save survives tab close until the user deletes it. Never silently promote a cache item to Library.

## Worked acceptance trace

| Step | Expected request and state |
|---|---|
| A visits /one, logo has max-age 60 | One network GET for logo. A owns its bytes. |
| A follows /two after 5 s, same variant | Logo is a cache hit. No second GET. |
| B opens the same URL | B fetches its own logo. A and B have distinct tokens. |
| A navigates to another origin while an image is downloading | A's old cache is empty on departure. Late writes fail. B still hits. |
| Close B and reopen the original website | B has zero cached bytes immediately after close. Reopen is a cold GET. |
| Close during a transfer, then restart | No reusable partial response and no browsing files on disk. |

[ESP HTTP client streaming API](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/protocols/esp_http_client.html) · [HTTP semantics](https://www.rfc-editor.org/rfc/rfc9110.html)
