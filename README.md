# ChatUI

ChatUI in Beat Saber. It shows Twitch, YouTube, or TikTok live chat in the game.

Original ChatUI mod by **laynia_x**. This version adds YouTube and TikTok chat support.

## Beat Saber versions

Use the ChatUI version that matches your Beat Saber version:

* Beat Saber `1.45.3_30054` → ChatUI `v0.2.0`
* Beat Saber `1.40.8_7379` → ChatUI `v0.1.0`

If you use `v0.1.0` on Beat Saber `1.40.8_7379`, MBF may show an update for ChatUI.
**Do not install that update.** It is the old Twitch-only mod. YouTube and TikTok chat will stop working.
Close the update prompt or skip the update. Keep `v0.1.0` installed.

## Install with MBF (ModsBeforeFriday)

1. Download `ChatUI.qmod` from the [Releases page](https://github.com/Riley-BS/ChatUI/releases).
   Pick the release for your Beat Saber version (see above).
2. Open [ModsBeforeFriday (MBF)](https://mbf.bsquest.xyz/) in Chrome or Edge.
   Connect your Quest with a USB cable and let MBF mod Beat Saber (version `1.45.3_30054` for `v0.2.0`).
3. Drag `ChatUI.qmod` into the MBF window, or click **Add Files** and select it.
4. Wait until MBF reports that the install is complete. MBF also installs the needed libraries.
5. Start Beat Saber and open **Mod Settings → ChatUI**.
6. Do not delete `/sdcard/ModData/com.beatgames.beatsaber/Mods/ChatUI/cacert.pem`. YouTube needs it for HTTPS.

## Build

Run `qpm restore` once (it downloads the dependencies, including libcurl for HTTPS).
Use `qpm s build` to build.
Same goes for `qpm s copy` and `qpm s qmod`

The mod builds for Beat Saber `1.45.3_30054` with beatsaber-hook 9, BSML 0.6 and C++23.
For builds on Windows, use the NDK version from `qpm.json`.

## Chat platforms

Open the ChatUI settings in Beat Saber and set **Chat Platform (0 Twitch 1 YouTube 2 TikTok)**.

### Twitch (0)

Set **Twitch Channel Name** to the channel name, for example `darknight1050`.

### YouTube (1)

Set **YouTube Video (ID URL or @handle)** to one of these:

* a video ID, for example `dQw4w9WgXcQ`
* a live URL, for example `https://www.youtube.com/watch?v=dQw4w9WgXcQ`
* a channel live URL or handle, for example `@SomeChannel`

The stream must be live and its live chat must be enabled.
YouTube chat uses the public live chat interface of youtube.com.
The mod bundles `cacert.pem` and copies it to the Quest, so HTTPS works on the Quest.

### TikTok (2)

TikTok has no official API for live chat. Its live chat needs a signed WebSocket.
ChatUI uses a small bridge program on a PC for TikTok.
**Detailed guide with pictures:** [TikTok Bridge Tutorial](docs/tiktok-bridge.md)

1. Install Python 3.9 or newer on a PC in the same Wi-Fi network as the Quest.
2. Install the bridge dependencies:
   ```
   pip install -r bridge/requirements.txt
   ```
3. Start the bridge with the streamer name:
   ```
   python bridge/tiktok_bridge.py --user @streamer_name
   ```
   Add `--events` to also show gifts, follows, and shares.
4. The bridge prints an address like `192.168.1.50:8765`.
   Set **TikTok Bridge (PC IP:8765)** in the ChatUI settings to that address.
5. Keep the bridge running during the stream.

## Credits

* **laynia_x** - original ChatUI mod
* [zoller27osu](https://github.com/zoller27osu), [Sc2ad](https://github.com/Sc2ad) and [jakibaki](https://github.com/jakibaki) - [beatsaber-hook](https://github.com/sc2ad/beatsaber-hook)
* [raftario](https://github.com/raftario)
* [Lauriethefish](https://github.com/Lauriethefish), [danrouse](https://github.com/danrouse) and [Bobby Shmurner](https://github.com/BobbyShmurner) for [this template](https://github.com/Lauriethefish/quest-mod-template)
* [darknight1050](https://github.com/darknight1050) for [libcurl for Android](https://github.com/darknight1050/openssl-curl-android)
* [isaackogan](https://github.com/isaackogan) for [TikTokLive](https://github.com/isaackogan/TikTokLive)
