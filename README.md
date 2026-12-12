<p align="center">
  <img src="logo-144.png" alt="getme for Pebble logo" width="96" height="96">
</p>

<h1 align="center">getme for Pebble</h1>

<p align="center">
  Check off and dictate items onto your self-hosted getme list from a Pebble Time 2.
</p>

<p align="center">
  <a href="https://apps.repebble.com/6f7de6d295fa464aa9bc7ab8">Pebble Appstore</a> ·
  <a href="https://github.com/tylxr59/getme-for-pebble/releases/latest">Latest release</a> ·
  <a href="LICENSE">MIT License</a>
</p>

---

getme for Pebble is a Pebble Time 2 companion app for [getme](https://github.com/tylxr59/getme), a self-hosted household grocery list. It syncs with your getme server through your paired phone and keeps your list available offline.

<p align="center">
  <img src="demo_animation.gif" alt="getme for Pebble demo" width="216" height="252">
</p>

## Highlights

- **Instant check-off and offline cache.** Items toggle immediately on your wrist and sync in the background; pending edits survive disconnects and retry when you refresh or reopen.
- **Voice dictation.** Add items straight from your watch with Pebble dictation, or map Quick Launch to jump right into adding an item.
- **Safe syncing.** Incomplete syncs never overwrite the last good list, and conflicts reconcile cleanly with the server.

## Quick start

Requires a Pebble Time 2 (`emery`) and a [getme 3](https://github.com/tylxr59/getme) server reachable from your phone. (Still running the archived PHP getme 2? Use [v2.1.1](https://github.com/tylxr59/getme-for-pebble/releases/tag/v2.1.1).)

1. Install **getme for Pebble** from the [Pebble Appstore](https://apps.repebble.com/6f7de6d295fa464aa9bc7ab8) or grab the `.pbw` from [Releases](https://github.com/tylxr59/getme-for-pebble/releases/latest).
2. If your getme server requires sign-in, create a token in getme under **Settings → API tokens**.
3. Open **getme for Pebble** settings in the Pebble phone app, enter your getme URL (including any subpath like `https://example.com/getme/`) and API token, and save.

## Controls

Leave an item highlighted to read a name that does not fit its row. After a short pause, the name scrolls slowly across the screen. Move to another row to stop it. Synced names can use all 160 UTF-8 bytes supported by getme. When reopening offline, the watch shows its cached preview of up to 89 bytes until the next sync.

- **UP / DOWN:** Move through items (wraps around by default; hold to stop at either end).
- **SELECT:** Add an item, toggle the selected item, or clear checked items.
- **BACK:** Dismiss a message or exit.
- **Touch (if enabled on watch):** Swipe to scroll; tap once to highlight and tap again to toggle so stray taps don't check things off.

In companion settings, you can toggle **Wrap-around scrolling**, **Larger text**, and **Quick Launch adds an item** (pair it with a long-press button in your watch's Quick Launch settings to dictate straight from the watchface).

## Troubleshooting

- **Can't reach the server:** Make sure the Pebble app has **Internet** (or **Local network**) permission enabled for getme, and verify the exact URL opens in your phone's browser.
- **`Set API token` / `Check API token`:** Your server has sign-in on, or the token was revoked. Create a new token in getme; pending edits are kept until it reconnects.
- **`Needs getme 3 server` / `Bad server response`:** Check that you're pointing at the final HTTPS URL of a getme 3 server (not a proxy login redirect).
- **`Showing 52 of N`:** The watch displays the first 52 server-ordered items; **Clear checked** only removes the checked items visible on the watch.

## Credits and license

Thanks to [Dan Tilden (@freakified)](https://github.com/freakified) for [Checklist](https://github.com/freakified/PebbleChecklist), the original watch app that getme for Pebble grew from. The two apps have distinct UUIDs and can be installed together.

Released under the [MIT license](LICENSE).
