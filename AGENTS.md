# AGENTS.md

## Stack

Pebble Time 2 (`emery`) watchapp: native C (`src/c/`) for UI, local cache, and pending-edit journal; PebbleKitJS (`src/pkjs/`) with `@rebble/clay` for settings and HTTP sync to getme 3's JSON API.

## Commands

```sh
npm ci
npm test              # node --test tests/*.test.js
npm run build         # writes build/getme-for-pebble.pbw
npm run install:emery # emulator with --vnc
npm run --silent release:notes -- <version>
```

## Conventions and pitfalls

- **Target platform.** `emery` (Pebble Time 2) only.
- **Server is canonical; never lose edits silently.** The watch keeps a cached list plus a durable outbox of pending edits. A completed server snapshot confirms a save (Bluetooth ACK alone does not). Keep stale/incomplete syncs from replacing the last good list, report conflicting edits and reconcile instead of silently reapplying them, and discard pending edits with an error if the user switches servers.
- **Display cap and clear-checked semantics.** The watch displays at most 52 items. **Clear checked** must only delete the specific checked item IDs currently visible on the watch, never unchecked or off-screen items.
- **Background save UX.** Checking an item moves it to the end locally (and unchecking moves it back to the top) immediately, while background saves must not reorder rows mid-interaction; full server ordering applies on refresh.
- **Emulator vs hardware.** Unit tests cover restart, conflict, URL settings, UTF-8, and journal faults, but Bluetooth disconnects, dictation, settings changes, and display behavior require emulator or device verification.
- **Appstore copy.** Keep `pebble-appstore.md` in sync when user-facing capabilities or permissions change.

## Releases

1. Update `version` in `package.json` and add the matching section to `CHANGELOG.md`.
2. Push a matching `v<version>` tag. CI verifies the version, runs tests, builds the `.pbw`, and publishes a GitHub Release using the matching `CHANGELOG.md` entry plus generated notes.
3. **Publish every new GitHub release to the Pebble Appstore by default** unless the user requests GitHub only. Download the tagged GitHub PBW, check its version and UUID, and confirm the signed-in developer owns the [existing listing](pebble-appstore.md). Use `pebble publish --pbw` with that exact file, `--is-published`, and `--release-notes` from the matching changelog entry. Preserve existing screenshots.
4. Verify the version in the dashboard and on the public download page. [Pebble caches listings for up to ten minutes](https://developer.repebble.com/guides/appstore-publishing/publishing-an-app/). If the dashboard already shows the release, recheck the public listing without uploading again. Report both release links and any remaining delay.
5. To rebuild a PBW for an existing tag, run **Actions → Release PBW → Run workflow** with that tag. Never reuse tags for new code.
