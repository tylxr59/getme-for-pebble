# Changelog

## 3.3.0

- Made loading, adding, checking off, and clearing items much faster by packing synced items into batched Bluetooth messages instead of sending one message per item.
- Started fetching your list as soon as the phone bridge wakes up so the server request overlaps with the initial watch handshake, and skipped re-transferring items when the list revision has not changed (including conditional 304 responses with getme 3.2+).
- Reduced watch flash writes and cached row heights for faster startup, smoother scrolling, and less storage wear.
- Fixed checked item strikethroughs so every wrapped line and scrolling marquee row is centered cleanly across the text width.

## 3.2.0

- Added slow scrolling for names that do not fit their row. Leave an item highlighted for 0.75 seconds to start scrolling.
- Extended synced names to the full 160 UTF-8 bytes supported by getme. The offline cache still shows up to 89 bytes after a restart.
- Improved the contrast of checked items and kept the strike-through visible while names scroll.
- Added checks for invalid settings and malformed sync messages. Pending edits stay queued when the server response does not confirm the save.

## 3.1.0

- Moved checked items to the end of the list and unchecked items back to the top, matching the getme web app.

## 3.0.0

- Required getme 3, the Docker version of the server. To keep using a getme 2 server, stay on getme for Pebble 2.1.1.
- Added an API token setting for getme servers that require sign-in. Create a token in getme under Settings → API tokens, and items you add from the watch show they came from your Pebble.
- Kept edits waiting to sync when the token is missing or wrong, or the server hasn't been upgraded yet, so they go through once that's fixed.
- Accepted getme addresses without a trailing slash, including bare domains like `https://list.example.com`.

## 2.1.1

- Fixed the downloadable 2.1.0 build being unable to reach your getme server: the app now declares the network access it needs under Pebble's new app permissions, and the Pebble app asks you to allow it when you install.

## 2.1.0

- Added an optional Quick Launch shortcut that opens getme straight into voice input for adding an item.
- Added touch support: swipe to scroll, tap a row to highlight it, and tap again to act on it.
- Added wrap-around scrolling, on by default, so UP from the top jumps to the bottom of the list and DOWN from the bottom returns to the top.
- Added a Larger text setting for easier reading.

## 2.0.0

- Required the upgraded getme server with the versioned sync API. Deploy the server first, uploading `index.php`, `server/`, and `web/` together; existing list data is preserved.
- Preserved pending edits across app restarts and connection failures, with duplicate-safe retries after uncertain saves.
- Reported conflicting edits and refreshed the list instead of silently overwriting changes from another device.
- Showed the total item count when a list exceeds the watch's 52-item view, and limited clear checked to the specific visible items selected for removal.
- Prevented pending edits from being sent to a different server after changing the configured URL.
- Fixed pending saves stalling when reusing watch storage and showed an error when an unfinished sync blocks an action.

## 1.3.0

- Made checking items off instant: changes save in the background, so you can keep checking items without waiting.
- Kept list rows in place while checking items off, so a background save no longer shifts the next item under the cursor.
- Restored an item's previous state and showed one error when a change cannot be saved.

## 1.2.0

- Fixed long item names being cut in the middle of accented characters or emoji.
- Removed trailing periods from dictated item names.
- Kept the list selection in range after a sync removes items.
- Fixed server URL changes being ignored when a previous URL was cached, including switching from HTTP to HTTPS.
- Fixed clearing an invalid server URL so it no longer restores the previous setting.

## 1.1.0

- Fixed list persistence at the 52-item limit and rejected damaged saved data safely.
- Improved phone synchronization with ordered, timeout-protected transfers that preserve the last good list when a refresh fails.
- Changed getme requests to use the documented JSON API and added clearer errors for oversized or invalid lists.
- Reduced the app's watch resources by removing unused inherited checklist animation assets.
- Added clearer security guidance for self-hosted getme URLs.

## 1.0

- Added the initial Pebble Time 2 client for syncing, adding, checking, and clearing items on a self-hosted getme list.
