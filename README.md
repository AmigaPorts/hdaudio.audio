# hdaudio.audio

AHI playback driver for the GeForce GTX 960 HDMI audio controller on AmigaOS 3.x.
It uses `pcie.library` or `bcmpcie.library` and offers 48 kHz, 16-bit stereo PCM when the connected
display advertises that format. The display driver must publish the monitor's
audio capabilities to the HDMI codec.

Install `hdaudio.audio` in `DEVS:AHI/` and `HDAUDIO` in `DEVS:AudioModes/`.
The current mode uses an experimental AHI ID.

Run `HDAudio/HdaTone` for a two-second stereo listening test.
It selects the HDMI mode directly and leaves the AHI preferences unchanged.

## Building

Use the m68k-amigaos cross-toolchain with the AmigaOS and AHI SDKs.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$PWD/install" \
    -DM68K_CPU=custom -DM68K_FPU=custom -DM68K_CRT=custom
cmake --build build --parallel
cmake --install build
```

## License

MPL-2.0.
