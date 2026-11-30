# Engine pin

STORMGLASS builds against a source-built Unreal Engine (DESIGN.md §3.0). This file pins the version.
Engine source and binaries never go into this repo or any public storage.

For now workstations clone Epic's tag directly. The private engine fork and the shared Installed
Build described in DESIGN.md §3.0 come later; when they exist, this file pins the fork commit instead.

| | |
|---|---|
| Engine | Unreal Engine **5.8.4** |
| Tag | `5.8.4-release` (github.com/EpicGames/UnrealEngine, private, needs an Epic-linked GitHub account) |
| Commit | `f45729c0b6f097038e72b52d366a62baeca3275b` (2026-10-20) |
| Engine ID | `{D8CFFDC1-6B07-4838-868C-108BB7AF6A8D}` (the `EngineAssociation` in `Stormglass.uproject`) |
| Pinned | 2026-11-30 (M0) |

Why 5.8.4: it was the newest `5.x.y-release` tag on 2026-11-30, and its `Engine/Config/Apple/Apple_SDK.json` accepts
Xcode 15.2.0–27.9.0. The 5.7.4-release copy of that file stops at Xcode 26.9.0, so 5.7 can't
build with Xcode 27.

## Verified toolchain (Mac Studio, M2 Ultra)

- macOS 27.0 (26A428)
- Xcode 27.2 (27B48), plus the Metal Toolchain component (27B47):
  `xcodebuild -downloadComponent MetalToolchain`
- git 2.54, git-lfs 3.8.1

## Engine ID

`Build.sh`/RunUAT with `-Project=...`, and launching the editor with the `.uproject` path, do not use
the engine ID; UBT only reads the field. The ID matters for double-clicking the `.uproject`, "Generate
Project Files" from Finder or Explorer, the editor's project browser and UnrealVersionSelector.

On macOS the editor only accepts a GUID as an engine identifier, and normal registration makes a new
random one on every machine. To avoid per-machine edits to `Stormglass.uproject`, machines register
their engine under the **same fixed GUID** above. Until a setup script exists, add it by hand,
**after** the engine is built.

**macOS:** `~/Library/Application Support/Epic/UnrealEngine/Install.ini`

```
[Installations]
{D8CFFDC1-6B07-4838-868C-108BB7AF6A8D}=/Users/<you>/UnrealEngine
```

- The value must be the exact real path: absolute, no `~`, no trailing slash, no symlink.
- Remove any other line that points at the same directory.
- macOS only returns the entry once LaunchServices knows `Engine/Binaries/Mac/UnrealEditor.app`
  (launch it once, or reveal it in Finder). Until then the ID does not resolve, and the editor may
  append a random GUID for the same directory; delete that line.

**Windows:** add a REG_SZ value named `{D8CFFDC1-6B07-4838-868C-108BB7AF6A8D}` with the engine root path
under `HKEY_CURRENT_USER\Software\Epic Games\Unreal Engine\Builds`, and remove older values for the same
directory.

**Linux: the fixed ID does not resolve.** The Linux editor rewrites `Install.ini` keys without braces,
so `{D8CF…}` in the `.uproject` never matches. On Linux, build with `-Project=` and open the editor
with the `.uproject` path. Never commit an `EngineAssociation` change made by Linux tooling
(UnrealVersionSelector rewrites it without braces).

## Building the engine from source (macOS)

```
git clone --depth 1 -b 5.8.4-release https://github.com/EpicGames/UnrealEngine.git ~/UnrealEngine
cd ~/UnrealEngine
./Setup.sh                    # ~31 GB of dependencies
./GenerateProjectFiles.sh
Engine/Build/BatchFiles/Mac/Build.sh UnrealEditor Mac Development -WaitMutex
Engine/Build/BatchFiles/Mac/Build.sh ShaderCompileWorker Mac Development -WaitMutex
```

Measured on the Mac Studio (M2 Ultra, 64 GB), 2026-11-30:

| Step | Time |
|---|---|
| Shallow clone | 1 min |
| `Setup.sh` | 9 min |
| `GenerateProjectFiles.sh` | 1 min |
| UnrealEditor | 30.5 min |
| ShaderCompileWorker | 1 min |

The engine folder is about 227 GB after these steps, before any game targets.

## Building STORMGLASS (macOS)

From the repo root, with `UE=~/UnrealEngine`:

```
$UE/Engine/Build/BatchFiles/Mac/Build.sh StormglassEditor Mac Development -Project="$PWD/Stormglass.uproject" -WaitMutex
$UE/Engine/Build/BatchFiles/Mac/Build.sh StormglassServer Mac Development -Project="$PWD/Stormglass.uproject" -WaitMutex
$UE/Engine/Build/BatchFiles/Mac/Build.sh StormglassClient Mac Development -Project="$PWD/Stormglass.uproject" -WaitMutex
```

Measured 2026-11-30, first build after the engine: StormglassEditor 32 s, StormglassServer 6 min,
StormglassClient 6 min. Server and Client are monolithic, so each recompiles the engine modules it
uses. All three built with no errors or warnings in our modules. Build products in the repo
(`Binaries/`, `Intermediate/`, ignored) take about 40 GB.

The first build also writes `Build/Mac/Resources/` (plist template and entitlements, copied from the
engine's defaults) and `Build/Mac/*.PackageVersionCounter`. The counter is per-machine and ignored.
Leave `Resources/` untracked until we customise signing, hardened runtime and entitlements
(DESIGN.md §3.2). Committing it now would make the engine defaults (for example
`NSAllowsArbitraryLoads=true`) project policy.

Linux targets (including the `StormglassServer` Linux build) can't be built from macOS (DESIGN.md §3.2).
They build on a Linux x64 host.

## Upgrading

At most one engine upgrade per milestone. Update the tag, commit, toolchain and timings here in the
same change that moves the project to the new engine. Keep the same engine ID unless two engine
versions must be installed side by side.
