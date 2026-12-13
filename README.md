# DSAirPlay

[Download the v0.2 hardware test ZIP](downloads/DSAirPlay-0.2-test.zip) · [Installation and testing guide](TESTING.md)

An experimental direct gameplay sender for New 3DS XL with Luma3DS. The Homebrew Launcher app finds local AirPlay receivers and saves the layout. A per-game plugin captures frames while you play and uses the console's own Wi-Fi. No computer or internet service participates in streaming.

**Private hardware test only.** The video mode asks the receiver to play a live HLS URL using the legacy AirPlay playback protocol. This requires a receiver that accepts unauthenticated playback requests. Modern Apple TV or smart TV software may reject them. No Apple TV or console has been verified. AirPlay screen mirroring, pairing, audio and DS/DSi mode are outside this build.

See [installation and hardware checks](TESTING.md). For development, run `bash setup.sh` and `bash build.sh` from this directory on Linux with Docker, Git, Python with pip, GCC/G++, Make, FFmpeg and FFprobe. Run `make test` for native checks only.

## Implementation

- The launcher queries `_airplay._tcp.local` and accepts private IPv4 addresses. Manual entry uses port 7000.
- The plugin requests one frame at a time through CTRPluginFramework. Video samples every other row and column during the game callback. The sender loop converts RGB to YUV420, encodes H.264 with [minih264](https://github.com/lieff/minih264) (CC0), and builds MPEG-TS segments in memory. No gameplay footage is written to SD.
- Each segment starts with an independent frame. After three nominal seconds the sender issues a legacy AirPlay POST /play request. The selected TV can fetch a rolling four-segment HLS playlist over HTTP. The encoder targets roughly 256 kb/s before container and transport overhead. A slow console may produce segments slower than playback.
- Photo mode sends native-resolution JPEGs to the legacy PUT /photo endpoint. Repeated photos can flicker or be rejected.

The goal is to keep the game responsive. Display delay depends on capture, encoding, Wi-Fi and receiver buffering. Frame rates are targets, not hardware benchmarks.

## Acknowledgments

Built with devkitARM, libctru, CTRPluginFramework, minih264 and libjpeg-turbo. This software is based in part on the work of the Independent JPEG Group.
