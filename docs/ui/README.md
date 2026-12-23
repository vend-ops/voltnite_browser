# Interface gallery

These are high-resolution design references for the 480 × 800 interface. The outer enclosure is part of each illustration. Implement the controls using logical screen coordinates rather than measuring the surrounding product photograph.

Open [index.html](index.html) from a local checkout, choose **Show clickable areas** and click the controls. The selector opens every frame. The gallery only switches images. All names, connections, websites and playback states are illustrative.

| Wireframe | Home | Open tabs |
|---|---|---|
| ![Wireframe](00-Wireframe.png) | ![Home](01-Home.png) | ![Tabs](02-Tabs.png) |
| [00 · Page layout](00-Wireframe.png) | [01 · Search and resume](01-Home.png) | [02 · Suspended tabs](02-Tabs.png) |

| YouTube | Instagram | Marvel Comics | Movies |
|---|---|---|---|
| ![YouTube](03-YouTube.png) | ![Instagram](04-Instagram.png) | ![Marvel](05-Marvel.png) | ![Movie](06-Movie.png) |
| [03 · Watch](03-YouTube.png) | [04 · Feed](04-Instagram.png) | [05 · Catalogue](05-Marvel.png) | [06 · Player](06-Movie.png) |

| Settings | Wi-Fi | Bluetooth | Library |
|---|---|---|---|
| ![Settings](07-Settings.png) | ![Wi-Fi](08-Wi-Fi.png) | ![Bluetooth](09-Bluetooth.png) | ![Library](13-Library.png) |
| [07 · Preferences](07-Settings.png) | [08 · Networks](08-Wi-Fi.png) | [09 · Pairing](09-Bluetooth.png) | [13 · Saved items](13-Library.png) |

| Contacts | Keypad | Active call |
|---|---|---|
| ![Contacts](10-Contacts.png) | ![Dialer](11-Dialer.png) | ![Call](12-Active-call.png) |
| [10 · Contacts](10-Contacts.png) | [11 · Dial](11-Dialer.png) | [12 · In call](12-Active-call.png) |

## Interaction contract for the firmware

| Action | Effect | Failure or recovery |
|---|---|---|
| Address field | Open keyboard, validate URL, then begin navigation on submit. Show the real origin in trusted chrome. | Cancel returns to current document. Unsupported schemes display a local error. |
| Tap link or Back | Resolve URL, compare origin and dispatch navigation. Restore scroll after layout on a same-site return. | Show retry for a failed load. Never automatically resubmit a form. |
| Tap Tabs | Show one active page plus capped suspended entries. Use an icon if no preview fits. | If suspended state was evicted, indicate reload. |
| Tap × on a card or tab | Close that exact slot. Remove its preview and cached body before admitting events. Select the neighboring tab or Home. | A late image callback must not repaint Home. |
| Tap Home | Leave the current site and clear its session. | Confirm first only when unsaved input would be lost. |
| Open device settings | Overlay native UI. Preserve the tab. A network change cancels pending requests. | Explain offline, TLS clock and pairing failures separately. |
| Save or bookmark | Explicit action creates a user-owned item in Library. | Cancel on insufficient storage. Never silently persist regular browsing. |
| Select a contact | Future companion app requests confirmation on linked phone. Phone handles audio. | Hide Calls until paired integration exists. A website cannot initiate a call. |

The 4-tab visual does not imply four active page heaps. Media, third-party services and phone integration are aspirational. In unsupported cases show a clear limitation or a readable fallback. Do not display a false padlock, connected state or playback indicator.
