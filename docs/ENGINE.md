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

## Linux build host (dedicated server)

Verified on the Ubuntu iMac (`ajghrunners3`), 2026-11-30:

- Ubuntu 26.04.1 LTS, kernel 7.3, Intel i9-10910 (10 cores / 20 threads), 62 GB RAM
- git 2.53, git-lfs 3.7.1 (`sudo apt-get install git-lfs`), `build-essential`
- Toolchain: the bundled clang **20.1.8** (`v26_clang-20.1.8-rockylinux8`) that `Setup.sh` installs.
  It contains both `x86_64-unknown-linux-gnu` and `aarch64-unknown-linux-gnueabi`, so the same host
  cross-compiles the arm64 server. No system clang is needed.

The machine is also a GitHub Actions runner host. Leave its runners and `/opt/stacks` alone.

### Engine setup (Linux dependencies only)

`Setup.sh` downloads every platform's dependencies by default (about 33 GB, 90 GB on disk). A dedicated-server
host only needs Linux. GitDependencies' `--exclude=<name>` matches **any** folder with that name, so
`--exclude=IOS` also drops files that AutomationTool compiles against
(`Engine/Source/Programs/AutomationTool/IOS/Resources/*`,
`Engine/Binaries/DotNET/EpicGames.Perforce.Native/win-x64/*`), and
BuildCookRun then fails while building UAT. Use a `.gitdepsignore` in the engine root instead,
which supports `!` re-includes:

```
git clone --depth 1 --single-branch -b 5.8.4-release https://github.com/EpicGames/UnrealEngine.git ~/UnrealEngine
cd ~/UnrealEngine
cat > .gitdepsignore <<'EOF'
**/Win64/
**/Win32/
**/Mac/
**/IOS/
**/TVOS/
**/Android/
**/VisionOS/
**/HoloLens/
**/win-arm64/
**/win-x86/
**/win/
**/win32/
**/win64/
**/windows/
**/osx/
**/osx-arm64/
**/osx64/
!/Engine/Source/Programs/
!/Engine/Binaries/DotNET/
EOF
./Setup.sh
./GenerateProjectFiles.sh -project="$HOME/projects/fps/Stormglass.uproject" -game
```

Patterns match case-insensitively against the full path. A leading `/` anchors a pattern to the
engine root; anything else matches anywhere in the path, so write `**/Win64/` (a bare `Win64/` would
also match `NotWin64/`). Later lines override earlier ones, which is what makes the `!` re-includes
work.

Keep `win-x64` and `osx-x64` **out** of the list. Excluding them would also drop the `win-x64` and
`osx-x64` packs inside the bundled .NET SDK (`Engine/Binaries/ThirdParty/DotNet/10.0/*`, about
5,700 files, 0.8 GB), and the builds above were tested with those present.

Check with `Engine/Build/BatchFiles/Linux/GitDependencies.sh --dry-run` before syncing. On a host
that already has dependencies it must list no `Remove` lines.

`Setup.sh` writes its arguments into `.git/hooks/post-checkout` and `post-merge`. With `--force`
those hooks overwrite modified dependency files without asking on every engine pull, and any
`--exclude=` flags you pass stick there too, so pass neither. (The iMac was first set up with
`--exclude=` flags, then topped up with this file and re-run as `./Setup.sh --force`.)
`Setup.sh` only uses sudo to install `build-essential` if it is missing.

### Building and cooking the server

From `~/UnrealEngine`, with `P=-Project=$HOME/projects/fps/Stormglass.uproject`:

```
B=Engine/Build/BatchFiles/Linux/Build.sh
$B StormglassServer Linux      Development $P -WaitMutex
$B StormglassServer LinuxArm64 Development $P -WaitMutex   # cross-compiled; run it on an arm64 host
# The editor is only needed to cook (and to make maps headlessly):
$B UnrealEditor        Linux Development -WaitMutex
$B ShaderCompileWorker Linux Development -WaitMutex
$B StormglassEditor    Linux Development $P -WaitMutex
Engine/Build/BatchFiles/RunUAT.sh BuildCookRun -project=$HOME/projects/fps/Stormglass.uproject \
  -platform=Linux -server -serverplatform=Linux -noclient -cook -build -stage -pak \
  -map=/Game/Maps/Dev_Empty -unattended -utf8output
```

The staged server is `Saved/StagedBuilds/LinuxServer/StormglassServer.sh`. Run it with
`-log -unattended`. It loads `ServerDefaultMap` and listens on UDP 7777.

- **Stage with `-pak`.** Without it, 5.8 stages a build that streams content from the local Zen
  server (`ue.projectstore`, port 8558), which only runs while the editor is open. That build exits with
  `LogStorageServerPlatformFile: Error: Failed to initialize connection`.
- **Server targets can't run uncooked.** `Binaries/Linux/StormglassServer` run straight from the build
  crashes reading the first package (`Assertion failed: ReaderPos + Num <= ReaderSize`). It needs cooked
  content.
- **Headless editor scripts** need the full editor, not the commandlet:
  `UnrealEditor Stormglass.uproject -ExecutePythonScript=<absolute path to script> -nullrhi -unattended`.
  `Tools/Editor/make_dev_empty_map.py` is the worked example; it made `/Game/Maps/Dev_Empty`, a classic
  (non-OFPA) placeholder level. Under
  `-run=pythonscript` there is no editor world, and actor spawns return None. The editor segfaults
  during teardown after "Editor shut down" (exit 139), so check the script's own log line, not the
  exit code. `PythonScriptPlugin` is enabled for Editor targets only.
- Every editor run rewrites `Config/DefaultEngine.ini`. It adds an `AndroidFileServerRuntimeSettings`
  block with a random `SecurityToken`, and blank lines that split comments from their section headers.
  Don't commit these changes. Android isn't a target (DESIGN.md §3.2), so the durable fix is to disable the
  `AndroidFileServer` plugin. That changes the server's module set, so it needs a rebuild and re-stage
  in its own change.

Measured on the iMac, 2026-11-30 (first builds):

| Step | Time |
|---|---|
| Shallow clone | 31 s |
| `Setup.sh` (Linux deps, 21.5 GB download) | 6 min 23 s |
| `GenerateProjectFiles.sh` | 33 s |
| StormglassServer Linux | 22 min 4 s |
| StormglassServer LinuxArm64 | 20 min 13 s |
| UnrealEditor | 92 min 16 s |
| ShaderCompileWorker | 2 min 38 s |
| StormglassEditor | 41 s |
| BuildCookRun, first run (includes compiling UAT) | 3 min 43 s |
| BuildCookRun `-pak`, incremental | 1 min 1 s |

All targets built with no warnings in our modules.

Disk use: the engine folder is 81 GB after `Setup.sh` (24 GB of it is the GitDependencies cache
in `.git/ue-gitdeps`) and 125 GB after the editor build. The repo's ignored build products take
18 GB: `Intermediate/` 12 GB, `Binaries/` 3.7 GB (each server binary is ~250 MB plus a ~1.3 GB
`.debug`), and `Saved/` 2.3 GB, which is mostly the 2.2 GB staged server. Plan for about **150 GB free**
for this setup.

## Upgrading

At most one engine upgrade per milestone. Update the tag, commit, toolchain and timings here in the
same change that moves the project to the new engine. Keep the same engine ID unless two engine
versions must be installed side by side.
