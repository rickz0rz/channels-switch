# chanswitch

A Channels DVR client for the Nintendo Switch, in C#. The Switch build uses [nx-dotnet](https://github.com/rickz0rz/nx-dotnet) and Native AOT.

## Projects

| Project | Function |
|---|---|
| `src/ChannelsDvr.Client` | A client for the HTTP API of Channels DVR. It uses no reflection, so Native AOT can compile it. |
| `tools/ChannelsDvr.Probe` | A console tool that reads a server and prints a summary. |
| `tests/ChannelsDvr.Client.Tests` | Unit tests. They use JSON fixtures from a real server and need no network. |

Refer to `docs/channels-dvr-api.md` for the endpoints.

## Build and test

```sh
dotnet test
```

## Probe a server

```sh
dotnet run --project tools/ChannelsDvr.Probe -- http://<server>:8089 --events 10
```

To find AOT problems before a Switch build, publish the probe with Native AOT:

```sh
dotnet publish tools/ChannelsDvr.Probe -c Release -r osx-arm64
```
