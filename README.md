# STORMGLASS

Cross-platform multiplayer FPS built on Unreal Engine 5. The design is in [docs/DESIGN.md](docs/DESIGN.md).

## Layout

| Path | What |
|---|---|
| `Stormglass.uproject` | Unreal project file |
| `Source/SGCore` | Shared types and constants; no platform or online code |
| `Source/SGNet` | Netcode helpers (lag compensation, replication policy) |
| `Source/SGOnline` | `ISGPlatformServices`: the only door to store/platform features |
| `Source/SGGameplay` | Primary game module: characters, weapons, game modes |
| `Source/SGUI` | HUD and menus (client only); see [docs/MENUS.md](docs/MENUS.md) |
| `Source/SGAudio` | Game audio (client only); see [docs/AUDIO.md](docs/AUDIO.md) |
| `Source/*.Target.cs` | Game, Editor, Client and Server targets |
| `ci/`, `.github/workflows/` | CI scripts and workflows ([docs/CI.md](docs/CI.md)) |

## Requirements

- Unreal Engine 5 (the version is pinned in `Stormglass.uproject` once the engine is installed).
  - The Epic Games Launcher build is enough for the **Editor** and **Game** targets.
  - The **Client** and **Server** targets need a **source-built engine**. CI builds the Server on every PR, so the team standard is a source engine.
- Xcode (macOS/iOS/tvOS), Visual Studio 2022 (Windows) or the UE Linux toolchain (Linux).
- Git LFS (`git lfs install`) before adding any `.uasset`/`.umap` or art.

## CI

Every pull request runs repo checks on GitHub and compiles on self-hosted runners. See [docs/CI.md](docs/CI.md); run `python3 ci/check_repo.py` before pushing.

## Building (macOS example)

```sh
"/Users/Shared/Epic Games/UE_5.x/Engine/Build/BatchFiles/Mac/Build.sh" \
  StormglassEditor Mac Development -Project="$PWD/Stormglass.uproject" -WaitMutex
```
