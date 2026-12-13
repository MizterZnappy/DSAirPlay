# DSAirPlay 0.2 · private hardware test

This is an unverified New 3DS XL prototype. Keep a backup of your SD card and saves. Use an offline 3DS game with no unsaved progress. Plugins can crash or interfere with games, especially those using networking. Do not publish this build as a working AirPlay sender.

## What it attempts

Use a trusted private LAN. Both modes send unencrypted gameplay, including any menus or personal information on the captured screen. There is no audio or pairing. Use normal receiver security settings. This prototype supports New 3DS family systems in native 3DS mode only. It does not require BootNTR. Do not run other streaming tools alongside it.

Start with **H.264 live video**. The plugin asks the TV to fetch a live stream from the 3DS. Expect several seconds of buffering. If the receiver rejects playback, try **JPEG photos** separately. Modern AirPlay devices can reject both legacy protocols. Native AirPlay screen mirroring is not implemented.

## Install on a console already running Luma3DS

1. Turn off the console before removing its SD card. Copy the included 3ds folder into the SD root, merging folders. Keep existing files backed up.
2. Find the selected 3DS game's 16-digit hexadecimal Title ID, for example in FBI under Titles. Create the folder `/luma/plugins/<TITLEID>/` using that ID in uppercase. Copy DSAirPlay.3gx into it as its only plugin. Avoid installing globally.
3. Enable AirPlay on the TV and find its Wi-Fi or Ethernet IPv4 address. Keep your normal security settings. Connect the 3DS to the same LAN.
4. Run DSAirPlay in Homebrew Launcher. Press Y to search, then R to select or cycle through TVs. Confirm the address matches your TV. X lets you enter its IP manually on port 7000. B switches mode. Left/right selects top, bottom, stacked or side by side. Up/down selects 1–5 fps. Start with top only and 5 fps. Press A to save /DSAirPlay.bin, then START to exit. Re-save settings if upgrading from 0.1.
5. Enable the plugin loader in Luma's Rosalina menu (normally L + D-pad Down + Select). Launch the configured game. Look for the DSAirPlay notification. Hold L + R + D-pad Down together briefly to start, then release. Repeat to stop. The TV may finish buffered video or retain the last photo. Close the game before changing settings.
6. To remove, power off and remove only the two DSAirPlay binaries and /DSAirPlay.bin. If a game stops launching, disable the plugin loader first.

## Record the result before release

- Record Luma version, game and region, TV model and software version. Check whether a moving scene updates for at least a minute. A successful HTTP reply alone does not demonstrate display.
- Look for “Buffering video”, then “TV requested video”. The second message confirms a segment transfer only. Confirm motion on the TV independently. “Sender” measures console output every ten seconds, not TV display speed. If the sender cannot sustain its target, select a lower rate and restart the game.
- “TV did not fetch video” means no segment transfer within 15 seconds after the playback request. Check that both devices can communicate on the same Wi-Fi network. “Network unavailable” can indicate that the game already uses the socket service. Test an offline title first.
- Report any on-screen number. Negative codes mean socket setup (-1), connection (-2), send (-3), timeout or invalid reply (-4), or JPEG encoding (-5). HTTP 401/403 often means authorization is required. 404 may mean no photo endpoint. Stop testing that receiver if pairing is required. Do not disable receiver protections.
- Try all four layouts. Check orientation, edges, text, color, and both screens updating. Some titles never redraw one screen. Try top only if capture stalls.
- Test stop/restart, HOME and resume, loss of Wi-Fi, game exit, and 15 minutes of continuous motion. Check that input stays responsive and stopping prevents further updates. Note any freezes or crashes.
- Film the console and TV together at 60 fps or faster during abrupt visual changes. Count the frame difference for at least ten changes and divide by the camera frame rate. Record typical and worst delay, dropped updates and game slowdown. At 1 fps even capture alone can add almost a second.
- Before redistribution verify licenses and required notices for CTRPluginFramework, the template and linked libraries. No redistribution clearance is implied.

## Development

From the DSAirPlay repository root on Linux with Docker, Git, Python 3 with pip, GNU Make, FFmpeg with FFprobe, GCC and g++, run `bash setup.sh` and then `bash build.sh`. The setup pins the CTRPF toolchain image and Git revisions for the plugin headers, linker script and the native JPEG test library, plus the minih264 encoder. The build runs local TCP tests and cross-compiles both binaries in build/. Run `make test` for host checks only. Tests use synthetic pixels and a mock HTTP receiver. The 3DS framebuffer callback, SD I/O, socket service and real TV are hardware checks.
