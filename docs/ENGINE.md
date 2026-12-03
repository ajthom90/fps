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
directory. `Setup.bat` registers the engine under a random GUID with a forward-slash path (`C:/UE`);
delete that value. Run this after `Setup.bat` (it creates the `Builds` key):

```powershell
$k = 'HKCU:\Software\Epic Games\Unreal Engine\Builds'
$id = '{D8CFFDC1-6B07-4838-868C-108BB7AF6A8D}'
New-ItemProperty $k -Name $id -Value 'C:\UE' -PropertyType String -Force
(Get-Item $k).Property | Where-Object { $_ -ne $id -and ((Get-ItemPropertyValue $k $_) -replace '/', '\') -eq 'C:\UE' } |
  ForEach-Object { Remove-ItemProperty $k -Name $_ }
```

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

### Packaging the Mac game

Package the **Game** target (`Stormglass`) to play on a Mac. It can host a match itself, so bots
(`SGAI`, a server-only module) are in it. The `StormglassClient` target can only join a server: it
has no bots and no solo play. From the repo root:

```
$UE/Engine/Build/BatchFiles/RunUAT.sh BuildCookRun -project="$PWD/Stormglass.uproject" \
  -platform=Mac -target=Stormglass -clientconfig=Development -build -cook -stage -pak -package \
  -archive -archivedirectory="$HOME/StormglassBuilds/$(date +%F)" \
  -map=/Game/Maps/Tidewall+/Game/Maps/Dev_Empty+/Engine/Maps/Entry -unattended -utf8output
```

The result is one self-contained app, `<archive>/Mac/Stormglass.app`: about 1 GB, arm64 only, with
an ad-hoc signature.

- **Keep `-package`.** It puts the cooked content inside the app, under `Contents/UE`. Without it, the
  archived app has no paks and won't run by itself.
- **Engine patch.** The engine needs the [UHT patch](#engine-patches) first.
- **Timing.** Measured on the Mac Studio, 2026-12-03, with the patch just applied: about 10 minutes.
  Almost all of it (517 s) was compiling, because the patch made the editor, the tools and the game all
  rebuild. The cook took 39 s and staging 16 s.
- **Disk.** Have about 20 GB free.
- **Config change.** Like any editor run, the cook rewrites `Config/DefaultEngine.ini`. Don't commit
  that change.
- **Maps.** `-map` lists `Dev_Empty`, the default map that holds the main menu, as well as the two maps
  in `MapsToCook`: Tidewall and Entry. Entry is the menu's firing range. Keep the list in step if a
  map is added.

**Running it.** `Stormglass.app/Contents/MacOS/Stormglass` takes the same arguments as the editor's
`-game`:

| Command line | Result |
|---|---|
| No arguments | Opens the main menu ([MENUS.md](MENUS.md)) |
| `/Game/Maps/Tidewall -dpcvars=sg.Bots.Count=4` | Solo game against four bots ([BOTS.md](BOTS.md)) |
| `<host>:7777` | Joins a server |

Double-clicking the app opens the main menu. For bots from the menu, click Tidewall first, then open
the console (the backtick key) and run `sg.Bots.Add 4`. Bots added while the menu is showing are lost
when the map opens.

Logs and saved settings are not in `~/Library/Logs`. The app is sandboxed, so they live under
`~/Library/Containers/com.YourCompany.Stormglass/Data/Library/`, in `Logs/Stormglass/` and
`Application Support/Epic/Stormglass/Saved/Config/Mac/`.

**Performance.** The first run on the Mac Mini picked Epic quality at the display's full 3360x1890,
and ran at about 18 fps. A two-team bot match on the Mac Studio ran at about 33 fps at 1280x720.
Lower Graphics quality and Render scale under Settings > Video. Why it is this slow hasn't been
profiled yet.

**Copying it to another Mac.** Zip the app with
`ditto -c -k --norsrc --noextattr --keepParent Stormglass.app Stormglass-mac-arm64.zip`. A plain
ditto zip carries `._*` metadata files, and extracting it with `unzip` leaves them inside the bundle,
which breaks its signature.

How the app gets there decides the first launch:

- **`scp`, `rsync` or an SMB share.** These don't add the quarantine flag, so the app opens normally.
- **AirDrop or a browser download.** These add the quarantine flag (not tested here). Because the app
  has no Developer ID signature, macOS then refuses to open it: it says the app is damaged, or that
  Apple could not verify it. Clear the flag once:

  ```
  xattr -dr com.apple.quarantine /path/to/Stormglass.app
  ```

  If the message is that Apple could not verify the app, you can instead allow it once under System
  Settings > Privacy & Security > Open Anyway.

Verified on the Mac Mini (Apple M6, macOS 27.2.1), 2026-12-03:

- Copied with scp, the app passes `codesign --verify --deep --strict` with no quarantine flag.
- Started from a `.command` launcher with `/Game/Maps/Tidewall -dpcvars=sg.Bots.Count=4`, it played
  with four bots on Metal.
- On the Mac Studio, launching with no arguments opened the main menu.
- On the Mac Studio, a two-team bot match (`sg.Bots.Count=6`, `sg.Bots.Teams=2`) fought. Bots
  scored kills and hits.

## Windows workstation

Verified on the HP ProBook (`JOEHPLT1124`), 2026-12-01:

- Windows 11 Pro 26300, Intel Core Ultra 7 155H (16 cores / 22 threads), 31 GB RAM,
  Intel Arc + RTX 2050
- Git 2.56.1 for Windows, which bundles git-lfs 3.8.1 (the separate `GitHub.GitLFS` winget package
  fails to install when Git isn't on the installer's PATH yet; it isn't needed), GitHub CLI 2.106
- Visual Studio 2022 Community 17.14.45, MSVC toolset folder `14.44.35207` (cl.exe 19.44.35230),
  Windows SDK 10.0.22621.0, bundled clang 19.1.5

### Prerequisites

```powershell
winget install --id Git.Git -e
winget install --id GitHub.cli -e
gh auth login            # the GitHub account must be linked to Epic
gh auth setup-git        # lets git clone the private engine repo over HTTPS
git config --global core.longpaths true
```

Enable Win32 long paths (admin PowerShell):

```powershell
Set-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\FileSystem' -Name LongPathsEnabled -Value 1 -Type DWord
```

Install Visual Studio 2022 with the components from the engine's
`Engine/Config/Windows/Windows_SDK.json` (`VisualStudioSuggestedComponents`, minus `CoreEditor`,
which the workloads pull in, plus the `VisualStudio2022SuggestedComponents` LTSC toolset):

```powershell
$c = 'Microsoft.VisualStudio.Workload.NativeGame','Microsoft.VisualStudio.Workload.NativeDesktop',
     'Microsoft.VisualStudio.Workload.ManagedDesktop','Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
     'Microsoft.VisualStudio.Component.VC.14.44.17.14.x86.x64','Microsoft.VisualStudio.Component.VC.14.44.17.14.ATL',
     'Microsoft.VisualStudio.Component.Windows11SDK.22621','Microsoft.Net.Component.4.6.2.TargetingPack',
     'Microsoft.VisualStudio.Component.VC.Llvm.Clang','Component.Unreal.Ide','Component.Unreal.Debugger'
winget install --id Microsoft.VisualStudio.2022.Community -e --override ("--quiet --wait --norestart " + (($c | % { "--add $_" }) -join ' '))
```

`Windows_SDK.json` bans MSVC 14.44.0–14.44.35210. UBT checks the **cl.exe** version, not the toolset
folder name: 17.14 keeps the folder at `14.44.35207` while cl.exe is 19.44.35230, which is allowed.

### Memory: raise the pagefile first

UBT runs one compile per physical core (16 here), capped at start by free RAM, and each engine
compile commits about 2.8 GB.
UBA kills and retries jobs once committed memory nears the commit limit (RAM + pagefile). The
ProBook's default 2 GB pagefile gave a 33.5 GB limit, and the build crawled at about 7 actions a
minute with constant `Low on memory` kills. Set a fixed 32 GB pagefile on C: (needs 32 GB free; admin
PowerShell, then **reboot**; the new size didn't apply until then):

```powershell
$cs = Get-CimInstance Win32_ComputerSystem; Set-CimInstance -InputObject $cs -Property @{AutomaticManagedPagefile=$false}
$pf = Get-CimInstance Win32_PageFileSetting
if ($pf) { $pf | Set-CimInstance -Property @{InitialSize=[uint32]32768; MaximumSize=[uint32]32768} }
else { New-CimInstance Win32_PageFileSetting -Property @{Name='C:\pagefile.sys'; InitialSize=[uint32]32768; MaximumSize=[uint32]32768} }
Get-CimInstance Win32_PageFileSetting   # should show 32768 / 32768
```

With a 63.5 GB commit limit, 14 parallel actions ran with no kills. Set the cap in
`%APPDATA%\Unreal Engine\UnrealBuildTool\BuildConfiguration.xml`:

```xml
<?xml version="1.0" encoding="utf-8" ?>
<Configuration xmlns="https://www.unrealengine.com/BuildConfiguration">
	<BuildConfiguration>
		<MaxParallelActions>14</MaxParallelActions>
	</BuildConfiguration>
</Configuration>
```

### Building the engine and STORMGLASS

```powershell
git clone --depth 1 -b 5.8.4-release https://github.com/EpicGames/UnrealEngine.git C:\UE
C:\UE\Setup.bat                 # ~31 GB of dependencies; also installs the VC++ and GameInput redistributables
C:\UE\GenerateProjectFiles.bat
$B = 'C:\UE\Engine\Build\BatchFiles\Build.bat'
& $B UnrealEditor        Win64 Development -WaitMutex
& $B ShaderCompileWorker Win64 Development -WaitMutex
$P = '-Project=C:\projects\fps\Stormglass.uproject'
& $B StormglassEditor Win64 Development $P -WaitMutex
& $B StormglassServer Win64 Development $P -WaitMutex
& $B StormglassClient Win64 Development $P -WaitMutex
```

From PowerShell, call the batch files by full path (or `.\Setup.bat`); a bare `Setup.bat` is not
found. `Setup.bat` raises a UAC prompt for the prerequisites installer. After `Setup.bat`, register
the engine ID (see [Engine ID](#engine-id)).

UBT builds are incremental: a stopped build resumes where it left off. All three Stormglass targets
built with no warnings in our modules.

MSVC is stricter than clang about shadowing: a local named `Character` in any `AController`
subclass is error C4458 (it hides the inherited `AController::Character`). The Mac and Linux builds
don't catch this, so Windows is the check for it.

Measured on the ProBook, 2026-12-01:

| Step | Time |
|---|---|
| `Setup.bat` (31 GB download) | 43 min |
| `GenerateProjectFiles.bat` | 1.5 min |
| UnrealEditor | ~4 h 20 min over four runs, 1 h 45 min of it memory-starved; ~45 actions/min after the pagefile fix |
| ShaderCompileWorker | 5 min |
| StormglassEditor | 37 s |
| StormglassServer Win64 | 39 min |
| StormglassClient Win64 | 39 min |

Disk use: the engine folder is 233 GB after the editor build (`Binaries/Win64` 27.6 GB,
`Intermediate/Build/Win64` 26 GB). Outputs land in `C:\projects\fps\Binaries\Win64`
(`StormglassServer.exe`, `StormglassClient.exe`, editor DLLs). The repo's ignored build products
(`Binaries/` and `Intermediate/`) take about 45 GB.

### Packaging the Windows client

BuildCookRun takes about 30 minutes, so start it as a detached process. Then a restarted shell or
session doesn't kill it:

```powershell
$log = 'C:\projects\fps\Saved\Logs\BCR-Win64Client.log'
$a = '/c C:\UE\Engine\Build\BatchFiles\RunUAT.bat BuildCookRun -project=C:\projects\fps\Stormglass.uproject ' +
     '-platform=Win64 -client -clientconfig=Development -noserver -build -cook -stage -pak -prereqs ' +
     '-archive -archivedirectory=C:\projects\fps\Saved\Packaged ' +
     '-map=/Game/Maps/Dev_Empty+/Game/Maps/Tidewall+/Engine/Maps/Entry -unattended -utf8output -nop4 > ' + $log + ' 2>&1'
Start-Process cmd.exe -ArgumentList $a -WindowStyle Hidden
```

The package is `Saved\Packaged\WindowsClient\StormglassClient.exe`. To play on another PC, copy the
whole `WindowsClient` folder (3.0 GB, of which 2.55 GB is `StormglassClient.pdb`, needed only for crash
symbols). That PC needs a DX12 GPU and the VC++ runtime; if it is missing, run
`Engine\Extras\Redist\en-us\vc_redist.x64.exe` from the package once. Join a server by passing its
address: `StormglassClient.exe <host>:7777 -windowed -ResX=1280 -ResY=720`, or type `open <host>:7777`
in the console (backtick key). Without an address it loads `Dev_Empty` offline with a pawn and HUD.

Package the client from the same commit as the server. Both sides read the blockout and tuning JSON
locally, and source builds don't reject a mismatched build, so a stale client gets wrong geometry or
weapon numbers with no error. Repackage whenever the server is rebuilt.

`-map` lists all three maps; `Entry` and `Tidewall` are also in `MapsToCook`, so the server command's
`-map=/Game/Maps/Dev_Empty` cooks the same set.

The cook rewrites `Config/DefaultEngine.ini` like any editor run (see the Linux section). Don't commit
that change.

Measured on the ProBook, 2026-12-01 (first run): 30 min in all. The cook took 22 min, most of it
compiling SM5 and SM6 shaders. Staging took 45 s.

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

## Engine patches

The pinned engine needs one local patch on every machine that builds it. Patches live in
[`Tools/engine-patches/`](../Tools/engine-patches/README.md); nothing applies them automatically.

### uht-referenced-flag-race.patch

**What it fixes.** UnrealHeaderTool parses headers in parallel, and a flag that decides whether one NetCore
header counts towards NetCore's package hash is set by one thread and cleared by another. So with identical
inputs the hash in `NetCore.init.gen.cpp` comes out as one of two values (on the Mac Studio, about 30 runs
in 100 gave the uncommon one). When it flips, UnrealBuildTool rewrites the file, recompiles and relinks the
engine's NetCore module, and the engine gets a new BuildId. Every other worktree's project modules were
built against the old BuildId, so their editors stop loading them ("The game module 'SGCore' could not be
found") until each is rebuilt, and that rebuild can flip the hash again. The patch (C# only, one file in
EpicGames.UHT) settles the flag after all parsing is done, so the hash is always the common value.

**Where it is applied.**

| Machine | Patched |
|---|---|
| Mac Studio | Yes, 2026-12-03 |
| Windows ProBook | Not yet |
| Linux iMac | Not yet |

**Applying it.** Applying the patch and rebuilding UnrealBuildTool are one step, done with nothing else
using that engine: no build, no editor or commandlet, no shader compile worker, no CI job (pause the
runner), no other worktree or agent building. The rebuild empties `Engine/Binaries/DotNET/UnrealBuildTool`
before refilling it, and a build that started during it on the Mac Studio crashed. The README has the full
idle checklist. From the engine root:

```
git apply --check <repo>/Tools/engine-patches/uht-referenced-flag-race.patch
git apply <repo>/Tools/engine-patches/uht-referenced-flag-race.patch
```

then at once:

| Platform | Rebuild |
|---|---|
| macOS | `Engine/Build/BatchFiles/BuildUAT.sh` |
| Linux | `Engine/Build/BatchFiles/BuildUAT.sh` |
| Windows | `Engine\Build\BatchFiles\BuildUAT.bat` |

It rebuilds UnrealBuildTool and then AutomationTool (13 s on the Mac Studio). Before letting work resume,
check that `Engine/Binaries/DotNET/UnrealBuildTool/EpicGames.UHT.dll` has a new date; the other files there
keep their old ones.

**Verifying.** Note the hash on line 21 of
`Engine/Intermediate/Build/<Platform>/UnrealEditor/Inc/NetCore/UHT/NetCore.init.gen.cpp` before applying,
then run UnrealHeaderTool in reference mode twice, once with `-NoGoWide` and once without (the command is
in the README), and compare. On the Mac both runs must give NetCore `0x015E0A5C` and IrisCore
`0x8EA52917`, which is what the Mac Studio gave, with its BuildId unchanged. On Windows and Linux the
values are not known until the first run there: the check is that the two runs agree with each other. A
machine whose generated file held the uncommon value gets one last NetCore relink and BuildId change, and
is stable after that.

**Reverting.** Under the same conditions (everything idle, one step):
`git checkout -- Engine/Source/Programs/Shared/EpicGames.UHT/Types/UhtHeaderFile.cs`, then the same
`BuildUAT` script.

An engine upgrade drops the patch: check whether the new version still needs it (see Upgrading).

## Upgrading

At most one engine upgrade per milestone. Update the tag, commit, toolchain and timings here in the
same change that moves the project to the new engine. Keep the same engine ID unless two engine
versions must be installed side by side. A new engine checkout does not carry the local patches: check each one
in `Tools/engine-patches/` against the new version and apply those it still needs, on every machine.
