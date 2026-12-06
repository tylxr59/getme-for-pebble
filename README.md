<p align="center">
  <img src="logo-144.png" alt="getme for Pebble logo" width="112" height="112">
</p>

<h1 align="center">getme for Pebble</h1>

<p align="center">
  Your self-hosted getme grocery list, on your Pebble Time 2.
</p>

<p align="center">
  <a href="https://github.com/tylxr59/getme-for-pebble/actions/workflows/ci.yml"><img alt="Release status" src="https://github.com/tylxr59/getme-for-pebble/actions/workflows/ci.yml/badge.svg"></a>
  <a href="https://github.com/tylxr59/getme-for-pebble/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/tylxr59/getme-for-pebble?display_name=tag&sort=semver"></a>
  <a href="https://apps.repebble.com/6f7de6d295fa464aa9bc7ab8"><img alt="Pebble Appstore" src="https://img.shields.io/badge/Pebble%20Appstore-getme-ff4700"></a>
  <a href="#-requirements"><img alt="Pebble Time 2" src="https://img.shields.io/badge/Pebble-Time%202-ff4700"></a>
  <a href="LICENSE"><img alt="MIT license" src="https://img.shields.io/badge/license-MIT-97ca00"></a>
</p>

<p align="center">
  <a href="#-features">Features</a> ·
  <a href="#-quick-start">Quick start</a> ·
  <a href="#-controls">Controls</a> ·
  <a href="#-troubleshooting">Troubleshooting</a>
</p>

---

getme for Pebble is a Pebble Time 2 app for [getme](https://github.com/tylxr59/getme), a dead-simple self-hosted grocery list.

<p align="center">
  <img src="demo_animation.gif" alt="getme for Pebble demo" width="216" height="252">
</p>

This is a new Pebble app based on a fork of [Checklist](https://github.com/freakified/PebbleChecklist). It keeps the fast, button-first checklist experience from Checklist, but changes the storage model so your self-hosted getme server is the source of truth.

> [!TIP]
> Don't have a getme server yet? [Set one up](https://github.com/tylxr59/getme#-quick-start) first. It's one small Docker container.

> [!NOTE]
> getme for Pebble 3 works with getme 3 servers. Still running the PHP version of getme? Use [getme for Pebble 2.1.1](https://github.com/tylxr59/getme-for-pebble/releases/tag/v2.1.1).

## 🎯 Features

| Feature                        | What it does                                                        |
| ------------------------------ | ------------------------------------------------------------------- |
| 🔄 **Sync**                    | Your getme list, on your watch.                                     |
| 📴 **Works offline**           | Shows the last synced list when the phone or server is unavailable. |
| 🎙️ **Dictation**               | Add new items by voice with Pebble dictation.                       |
| ✅ **Instant check-off**       | Items toggle immediately and save to getme in the background.       |
| 🧹 **Clear checked**           | Remove checked items from getme in one step.                        |
| 🛡️ **Safe syncing**            | Incomplete or stale syncs never replace the last good list.         |
| ⚙️ **Simple setup**            | Enter your getme address and, if it requires sign-in, an API token. |
| 🤝 **Coexists with Checklist** | Its own UUID, so both apps can be installed.                        |

## 🔍 How it works

getme for Pebble talks to getme through PebbleKitJS on the paired phone. The watch sends add, toggle, clear, and refresh requests to the phone; the phone calls the getme JSON API; then the watch receives a fresh copy of the server list.

Checking items off is shown on the watch immediately and saved in the background, so you can keep checking items while earlier changes save. Like the getme web app, a checked item moves to the end of the list and an unchecked item moves back to the top, so the next item slides under the cursor. Background saves don't reorder rows; a refresh puts the list in getme's order. Temporary connection failures keep edits pending for retry after a refresh or reopen. Rejected or conflicting edits show an error and reconcile with the server.

The watch keeps a cached list and a persistent outbox of pending edits. getme remains the canonical list.

## 📋 Requirements

- Pebble Time 2 / `emery`
- A self-hosted [getme 3](https://github.com/tylxr59/getme) server, reachable from the paired phone ([2.1.1](https://github.com/tylxr59/getme-for-pebble/releases/tag/v2.1.1) supports getme 2)
- Pebble SDK / Pebble Tool, only when building locally

## 🚀 Quick start

Install getme for Pebble from the [Pebble Appstore](https://apps.repebble.com/6f7de6d295fa464aa9bc7ab8), or download a tagged PBW from [GitHub Releases](https://github.com/tylxr59/getme-for-pebble/releases).

1. Set up a [getme 3](https://github.com/tylxr59/getme#-quick-start) server, and check that it loads in your phone's browser.
2. If your getme requires sign-in, create a token in getme under **Settings → API tokens**. The getme setup wizard can make one for you too.
3. Open getme for Pebble's settings in the Pebble companion app.
4. Enter your getme address and the token, then save.

```text
getme URL:  https://list.example.com/
API token:  getme_…
```

Use the same address you open getme at in a browser, including any subpath like `https://example.com/getme/`. Leave the token blank if your list is open to anyone with the link.

The token acts as your getme account. In getme, items you add from the watch are credited to you and the token, like "alice via getme for Pebble". If you lose your phone, revoke the token in getme's settings.

### Upgrading to 3.0.0

getme for Pebble 3 works only with getme 3 servers. Upgrade the server first: see [Upgrading from getme 2](https://github.com/tylxr59/getme#-upgrading-from-getme-2). Your list carries over. Then update the app and add a token in settings if you turned on sign-in.

Edits waiting to sync when you upgrade are kept and sent to the new server. If you're staying on a getme 2 server, keep getme for Pebble [2.1.1](https://github.com/tylxr59/getme-for-pebble/releases/tag/v2.1.1).

### Syncing

The watch persists pending actions and retries the same operation after a
connection failure or app restart. A completed snapshot confirms a server save;
Bluetooth delivery alone does not. Refresh or reopen to retry a pending action.
A conflicting edit is reported and the list reconciles with the server; it is
not silently reapplied. Changing servers discards pending edits with an error.

Lists longer than 52 items show the first 52 server-ordered items and a total count.
Clear checked deletes only the specific checked items visible on the watch.

## 🎮 Controls

- **UP/DOWN**: Move through list items and actions. With wrap-around scrolling on (the default), pressing past either end jumps to the other end with a short buzz. Holding the button stops at the end.
- **SELECT**: Add an item, toggle the selected item, or clear completed items.
- **BACK**: Close a message, return to the list, or exit the app.
- **Touch** (when touch navigation is on in your watch settings): Swipe to scroll. Tap a row to highlight it, then tap it again to act on it, so a stray tap can't check an item off.

### Display settings

In getme's companion settings, **Wrap-around scrolling** controls the UP/DOWN wrap and **Larger text** shows list items in a bigger font.

### Quick Launch shortcut

To add an item straight from your watchface:

1. In the Pebble app, open your watch's **Settings → Quick Launch** and assign getme to the long press of a button.
2. In getme's companion settings, turn on **Quick Launch adds an item** and save.

Holding that button on the watchface now opens getme with voice input already started. Cancel dictation to see the list instead. Opening getme from the app menu is unchanged.

## 🩺 Troubleshooting

- **Network permission**: getme needs **Internet** access to reach your server, or **Local network** if the server is on your home network. The Pebble app asks when you install getme; if you declined, allow it on getme's page in the Pebble app.
- **Set GetMe URL**: Open companion settings and enter your getme address.
- **Set API token** or **Check API token**: Your getme requires sign-in. Create a token in getme under **Settings → API tokens** and paste it into the app's settings. If the token was revoked or its account removed, create a new one. Pending edits are kept until it works.
- **Needs getme 3 server**: The address answered, but not with the getme 3 API. Upgrade the server to [getme 3](https://github.com/tylxr59/getme), or check the address points at getme. Pending edits are kept.
- **Bad server response**: The server answered with something other than getme's JSON, often a login page from a proxy or a redirect to a different address. Use the final HTTPS address you see in your browser.
- **Phone timeout** or **Message dropped**: Confirm the phone is connected, then reopen the app to retry. The last good list remains available.
- **Showing 52 of N**: The watch displays the first 52 server-ordered items. Other items remain on the server. Clear checked affects only the visible checked items.
- **Not saved; refresh to retry**: Reopen or refresh with the phone connected to retry pending edits.
- **List changed**: The server rejected a stale edit. Let the list refresh, then retry your intended change.
- **Invalid server item** or **Invalid sync data**: Update getme and check that `/api/list` returns positive item IDs and non-empty names.
- If the app shows stale items, reopen it with the phone connected to trigger another sync.
- Include the full getme path in settings, including any subdirectory used by the browser version.

## 👋 Development

Install dependencies, then build with the Pebble SDK:

```bash
npm ci
npm test
npm run build
```

The compiled package is written to `build/getme-for-pebble.pbw`.

Install it in the Time 2 emulator with:

```bash
npm run install:emery
```

Modules: `src/pkjs/{settings,http-client,sync,watch-transport}.js` handle phone work;
`src/c/{sync_state,pending_store,watch_protocol}.*` isolate durable state, journal,
and request encoding from the sync lifecycle in `messaging.c`. The existing list
model and windows remain responsible for storage/rendering and interaction.

Run `npm test` for restart, conflict, URL settings, UTF-8, and native journal fault
tests, then `pebble build` for emery. Physical disconnect/reconnect, dictation,
settings changes, and display behavior still need emulator/device testing.

### Project layout

```text
src/c/                 Pebble C app, windows, and list behavior
src/pkjs/              PebbleKitJS bridge and Clay settings
resources/images/      Menu and interface graphics
CHANGELOG.md            Versioned user-facing release notes
tools/                  Release-note extraction helper
package.json           Pebble metadata, scripts, and message keys
wscript                Pebble SDK build script
pebble-appstore.md     Version-controlled Pebble Appstore listing copy
```

## 📦 Releases

Pushing a version tag such as `v1.1.0` runs the GitHub Actions release workflow. The workflow verifies that the tag matches `package.json`, builds the PBW, uploads it as a workflow artifact, and attaches it to the matching GitHub Release. The release notes start with the matching section of `CHANGELOG.md`, followed by GitHub's generated notes (merged PRs, new contributors, and a compare link).

To repair a missing or outdated PBW for an existing tag, open **Actions → Release PBW → Run workflow** and enter that tag. Manual runs check out the exact tag before rebuilding and replacing the release asset. Release current code with a new version and tag instead of reusing an older tag.

## 🤝 Acknowledgements

Based on [Checklist](https://github.com/freakified/PebbleChecklist) by freakified.

AI assistance was used during development for code review, UI polish, documentation drafting, and implementation support. The app behavior, configuration choices, and release decisions were reviewed by the project maintainer.

## 📃 License

getme for Pebble is licensed under the [MIT License](LICENSE). It is based on [Checklist](https://github.com/freakified/PebbleChecklist); see the repository history and license for attribution.
