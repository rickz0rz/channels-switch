# chanswitch

A Channels DVR client for the Nintendo Switch. The UI uses [Borealis](https://github.com/xfangfang/borealis), the same UI library as Switchfin. The app also builds for macOS, so you can test it without a Switch.

## Status

The app shows the live TV channels of a server, with the program that is on now. It has no player yet.

## Folders

| Folder | Contents |
|---|---|
| `app/` | The app: views, activities and the configuration. |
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
sudo dkp-pacman -S switch-dev switch-curl switch-glfw switch-libmpv
```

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

`log_file` is optional. Use it on the Switch without nxlink, or in Ryujinx.

On macOS, the `-s <url>` argument and the `CHANSWITCH_SERVER` environment variable replace the value in the file.

Other arguments:

| Argument | Function |
|---|---|
| `-d` | Show debug messages in the log. |
| `-o <file>` | Write the log to a file. |
| `-v` | Show the Borealis debug view. |

## Controls

| Button | Function |
|---|---|
| A | Show the stream URL of the channel. The player will use it. |
| Y | Get the channels again. |
| + | Exit. |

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
