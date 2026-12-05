# chanswitch

A Channels DVR client for the Nintendo Switch. The UI uses [Borealis](https://github.com/xfangfang/borealis), the same UI library as Switchfin. The app also builds for macOS, so you can test it without a Switch.

## Status

The app shows the guide of a Channels DVR server. Select a channel to watch it. Select a program to see its details. Press − to watch recordings. The player uses [mpv](https://mpv.io/).

## Folders

| Folder | Contents |
|---|---|
| `app/` | The app: views, activities, the player and the configuration. |
| `channels/` | A C++ client for the HTTP API of Channels DVR. It does not use Borealis. |
| `resources/` | XML layouts and text for the app. The build adds the Borealis resources that the app needs. |
| `tests/fixtures/` | JSON responses from a real server, for the tests. |
| `library/borealis/` | Borealis, as a git submodule. |
| `docs/channels-dvr-api.md` | The endpoints of the Channels DVR API. |

## Get the source

```sh
git clone --recurse-submodules <url>
```

If you cloned without submodules, run this command:

```sh
git submodule update --init --recursive --depth 1
```

## Build for macOS

Install mpv first:

```sh
brew install mpv
```

Then build:

```sh
cmake -B build -DPLATFORM_DESKTOP=ON
cmake --build build -j
cd build && ./chanswitch -s http://<server>:8089
```

Run the app from the build folder. It reads its resources from `./resources`.

If the display of the Mac is asleep, the app stops at start. GLFW finds no monitor and Borealis does not check for this. Wake the display first.

## Build for the Switch

Install the devkitPro packages:

```sh
sudo dkp-pacman -S switch-dev switch-curl switch-glfw switch-libmpv switch-libjpeg-turbo
```

The `switch-libmpv` package needs `switch-libjpeg-turbo`, but it does not install it.

Then build:

```sh
export DEVKITPRO=/opt/devkitpro
cmake -B build_switch -DPLATFORM_SWITCH=ON
cmake --build build_switch -j
```

The result is `build_switch/chanswitch.nro`.

## Configuration

The app reads `server_url` from a JSON file:

- Switch: `sdmc:/config/chanswitch/config.json`
- macOS: `~/.config/chanswitch/config.json`

```json
{
  "server_url": "http://192.0.2.10:8089",
  "log_file": "sdmc:/config/chanswitch/chanswitch.log"
}
```

Only `server_url` is necessary. The other values are optional:

| Value | Function |
|---|---|
| `log_file` | Write the log to this file. Use it on the Switch without nxlink, or in Ryujinx. |
| `hwdec` | The mpv `hwdec` value. The default is `nvtegra-copy` on the Switch and `auto-safe` on macOS. |
| `deinterlace` | The mpv `deinterlace` value. The default is `no` on the Switch and `auto` on macOS. |
| `audio_channels` | The mpv `audio-channels` value. The default is `stereo` on the Switch and `auto-safe` on macOS. The Switch default keeps the center channel of 5.1 audio. |
| `mpv_log_level` | The level of the mpv messages in the log, for example `v`. The default is `info`. |
| `play_url` | Open the player with this stream at start. Use it for tests. |

On macOS, the `-s <url>` argument and the `CHANSWITCH_SERVER` environment variable replace the value in the file.

Other arguments:

| Argument | Function |
|---|---|
| `-d` | Show debug messages in the log. |
| `-o <file>` | Write the log to a file. |
| `-v` | Show the Borealis debug view. |
| `-p <url>` | Open the player with this stream at start. |

## Controls

In the guide:

| Button | Function |
|---|---|
| D-pad | Move in the guide. Left from the first program goes to the channel. |
| A | On a channel: watch it. On a program: show its details. |
| X | Watch the channel of the focused row. |
| L, R | Go up or down one page. |
| Y | Get the guide again. |
| − | Open the recordings. |
| + | Exit. |

In the recordings:

| Button | Function |
|---|---|
| D-pad | Move in the list. Right goes from a show to its episodes. |
| A | On a show: go to its episodes. On an episode: play it from the saved position. |
| X | Play the episode from the start. |
| L, R | Go up or down one page. |
| Y | Get the recordings again. |
| B | Go back to the guide. |

In the player:

| Button | Function |
|---|---|
| A | Pause or continue. |
| B | Close the player. |
| X | Open the options: captions, audio track, technical info and the commercial skip. |
| Up, down | Go to the next or the previous channel or episode. |
| Left, right | Go back 10 seconds or forward 30 seconds. This works only for recordings. |

The progress bar of a recording shows the commercial breaks in yellow. The player skips a break when playback goes into it. To watch a break, seek into it, or set "Skip commercials" to Off in the options. The app does not send the watch position to the server.

## Test with button input on macOS

The `CHANSWITCH_TEST_INPUT` environment variable presses buttons after the start. Use it to test screens without a controller. The value is a list of `up`, `down`, `left`, `right`, `a`, `b`, `x`, `y`, `lb`, `rb`, `plus`, `minus` and `wait`. The first button comes after 5 seconds. Each other button comes 0.5 seconds later. `wait` adds 1 second.

```sh
CHANSWITCH_TEST_INPUT="down,down,right,a" ./chanswitch -s http://<server>:8089
```

## Test in Ryujinx

Ryujinx can run the app, but it has two limits for the player:

- Its NVDEC emulation cannot decode MPEG-2. Set `"hwdec": "no"` in the configuration to use software decoding.
- Version 1.4.0 stops with an error in its socket code when FFmpeg reads an HTTP stream. To test the player, copy a stream to the SD card and set `play_url` to its path, for example `/config/chanswitch/test.ts`.

## Test the client library

```sh
cmake -S channels -B build-tests -DCHANNELS_BUILD_TESTS=ON
cmake --build build-tests -j
ctest --test-dir build-tests
```

The build also makes `channels_probe`. It reads a live server and prints the time of each request:

```sh
./build-tests/channels_probe http://<server>:8089
```
