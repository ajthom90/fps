# Engine patches

Local patches for the pinned engine (see `docs/ENGINE.md`, "Engine patches"). Nothing here is applied automatically: each machine that builds the engine has to be given the patch by hand.

## uht-referenced-flag-race.patch

| | |
|---|---|
| Engine | Unreal Engine 5.8.4, commit `f45729c0b6f097038e72b52d366a62baeca3275b` |
| File | `Engine/Source/Programs/Shared/EpicGames.UHT/Types/UhtHeaderFile.cs` (C# only; removes one term from an `if` and rewrites its comment) |
| Status | Applied to the Mac Studio's engine on 2026-12-03 (see "Applied" below). Not yet on the Windows ProBook or the Linux iMac. |

### Main hazard: patch and rebuild are one step, with everything idle

`Engine/Intermediate/Build/UnrealBuildTool.dep.csv` records a content hash of every UnrealBuildTool source
file, including this one. As soon as the patched file is on disk, the next run of any of these scripts
rebuilds UnrealBuildTool, and the rebuild first deletes `Engine/Binaries/DotNET/UnrealBuildTool/*`, under
whatever else is running on that engine:

- `RunUBT.sh` (lines 29-31)
- `Mac/GenerateProjectFiles.sh` and `Linux/GenerateProjectFiles.sh` (line 26)
- `Mac/XcodeBuild.sh` (line 42)
- `RunUAT.sh` -> `BuildUAT.sh` -> `BuildUBT.sh`
- Windows: `Build.bat`, `RunUBT.bat`, `GenerateProjectFiles.bat`, `BuildUAT.bat` (all call `BuildUBT.bat`)

So: stop everything, apply the patch, rebuild straight away, then let work resume. `FORCE` is not needed;
the changed hash is enough.

This is not a precaution. While UnrealBuildTool was being rebuilt on the Mac Studio, a build that started
in that window crashed with `FileNotFoundException: System.ServiceProcess.ServiceController`: `BuildUBT`
empties `Engine/Binaries/DotNET/UnrealBuildTool` before it publishes, so for those seconds the tool is
there in part or not at all.

`-buildubt` (`Mac/Build.sh`, `Linux/Build.sh`) is not a substitute. It is a bare `dotnet build` with no
publish step, so `Engine/Binaries/DotNET/UnrealBuildTool` is not updated by it.

AutomationTool is affected too. `RunUAT` rebuilds itself unless given `-nocompileuat`,
`AutomationTool.dep.csv` tracks the same 141 EpicGames.UHT source files, and there are 26 copies of
`EpicGames.UHT.dll` under `Engine/Binaries/DotNET/AutomationTool` on the Mac Studio. `BuildUAT.sh` / `.bat`
calls `BuildUBT` first and then rebuilds and republishes AutomationTool (deleting
`Engine/Binaries/DotNET/AutomationTool/*`) when its hashes differ. Run `BuildUAT` as the rebuild step: it
does both, so a later `RunUAT` does not start rebuilding in the middle of someone's build.

### Idle checklist (per machine, before applying)

Nothing of the following may be running against this engine:

- any `dotnet .../UnrealBuildTool.dll` (builds, UHT, project file generation); `pgrep -fl UnrealBuildTool.dll`
- `Build.sh` / `Build.bat`, `RunUBT`, `RunUAT`, `GenerateProjectFiles`, `XcodeBuild.sh`, Xcode or IDE builds
- `UnrealEditor` and `UnrealEditor-Cmd` (commandlets, cooks, automation tests)
- `ShaderCompileWorker`
- CI runner workers: pause the runner so no job starts in between
- other agents or worktrees that build with this engine

### Symptom

With identical inputs, UnrealHeaderTool sometimes writes
`Engine/Intermediate/Build/<Platform>/UnrealEditor/Inc/NetCore/UHT/NetCore.init.gen.cpp` with package body
hash `0x858D5FE0` instead of the usual `0x015E0A5C` (line 21, and again in `CONSTRUCT_RELOAD_VERSION_INFO`).
No other generated file changes. When the value flips, UBT rewrites the file, recompiles and relinks
engine NetCore, and the engine BuildId changes for every project on that engine.

Measured with the engine's own tool on the Mac Studio: 30 of 100 normal runs gave `0x858D5FE0`. With
`-NoGoWide` (single-threaded) every run gave `0x858D5FE0` (91 of 91 when this was written; the loop was
still going).

### Cause

A header with no UHT types is exported only if it carries the `Referenced` flag
(`UhtHeaderFile.ShouldExport`, `UhtHeaderFile.cs:224`). The flag is set on the included header while an
including header of the same module is parsed (`AddReferencedHeader`, `UhtHeaderFile.cs:382-385`). It is
cleared by the included header's own `Read()` -> `Reset()` (`UhtHeaderFile.cs:280`, `:574`). Both happen in
the parallel parse step (`UhtSession.StepParseHeaders`, `UhtSession.cs:2149-2156`), so the result depends
on which thread gets there first. Nothing sets the flag again later: `CollectReferences` returns at the
duplicate check in `AddReferencedHeader`, and the re-propagation in `Resolve()` (`UhtHeaderFile.cs:461`)
only runs when the input cache is read, which is off for our targets.

`ShouldExport` decides which headers go into the package body hash
(`UhtCodeGenerator.GetSortedHeaderFiles`, `UhtCodeGenerator.cs:564-576`, combined in
`UhtPackageCodeGeneratorCppFile.cs:59-69`). The header's own `.gen.cpp` is written the same either way, so
only the package hash moves.

NetCore: `Net/Core/PushModel/PushModel.h` has no active UHT types and is included by exactly one NetCore
header, `FastArraySerializer.h`. If `PushModel.h` is read after `FastArraySerializer.h` reached that
include, the flag is lost and the hash becomes `0x858D5FE0`. Single-threaded, headers are read in manifest
order, Classes before Public, so `FastArraySerializer.h` (Classes) always comes before `PushModel.h` (Public)
and the flag is always lost. That is a property of NetCore's layout, not a general rule.

The only other header of this kind in our editor target is IrisCore `Iris/Serialization/NetSerializer.h`,
included by about 20 IrisCore headers. It loses its flag only if it is read after all of them, which was
never seen here (IrisCore stayed `0x8EA52917` in every run, single-threaded included). Manifest order
differs per target, so it can flip elsewhere. The patch fixes that case as well.

### Fix

Always re-propagate the flag in the `InvalidCheck` resolve phase, which runs after all parsing. The code
already did this, but only with the input cache enabled. The result is the "flag set" state, which is
today's common output: NetCore stays `0x015E0A5C`.

### Apply

All platforms, from the engine root, with the checklist above satisfied:

```
git apply --check <repo>/Tools/engine-patches/uht-referenced-flag-race.patch
git apply <repo>/Tools/engine-patches/uht-referenced-flag-race.patch
```

Then immediately:

- **Mac:** `Engine/Build/BatchFiles/BuildUAT.sh`
- **Linux:** `Engine/Build/BatchFiles/BuildUAT.sh`
- **Windows:** `Engine\Build\BatchFiles\BuildUAT.bat`

Expect "Rebuilding: Found updated files" for UnrealBuildTool, then the same for AutomationTool. Check that
`Engine/Binaries/DotNET/UnrealBuildTool/EpicGames.UHT.dll` has a new timestamp before letting builds resume.
That is the only file to look at: the publish step leaves the old timestamp on files whose contents did not
change, so `UnrealBuildTool.dll` and `AutomationTool.dll` keep their old dates (on the Mac Studio,
30 November, next to an `EpicGames.UHT.dll` of 3 December).

### Verify

1. Before applying, note line 21 of `NetCore.init.gen.cpp` for each platform and target you build.
2. Build a target. UHT runs once more for every target, because the tool is newer than the generated
   code. UHT only writes files whose text changed (`SaveIfChanged`, `UhtSession.cs:433-437`), so where the
   file already held the common value it is expected to report `0 generated files written` (this was not
   run against a real build here).
3. Run UHT in reference mode, once with `-NoGoWide` and once without, and compare line 21. This writes
   under `Engine/Programs/UnrealHeaderTool/Saved/ReferenceExports/` only (plus UBT's usual log and trace
   files under `Engine/Programs/UnrealBuildTool`); delete `ReferenceExports` afterwards. Use a copy of the
   target's `.uhtmanifest` with `ExternalDependenciesFile` pointed at a scratch path.

   ```
   # Mac. Linux: Engine/Binaries/ThirdParty/DotNet/10.0/linux-x64/dotnet
   # Windows: Engine\Binaries\ThirdParty\DotNet\10.0\win-x64\dotnet.exe
   Engine/Binaries/ThirdParty/DotNet/10.0/mac-arm64/dotnet Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll \
     -Mode=UnrealHeaderTool <project>.uproject <manifest copy> -WriteRef -NoOutput -NoLog -NoGoWide
   sed -n 21p Engine/Programs/UnrealHeaderTool/Saved/ReferenceExports/CodeGen/NetCore.init.gen.cpp
   ```

   - **Mac editor target:** both runs must print `0x015E0A5C`. Unpatched, `-NoGoWide` prints `0x858D5FE0`.
   - **Linux and Windows:** the values are unknown until the first run there. The check is that the
     `-NoGoWide` run and the parallel run print the same value, for NetCore and for IrisCore.

### What a rollout rebuilds

- UnrealBuildTool and AutomationTool (C# only). Compiling EpicGames.UHT alone took about 3 s in the
  scratch test. The full `BuildUAT.sh` took 13 s on the Mac Studio.
- One UHT pass per target on its next build (about 5 s for StormglassEditor on the Mac Studio).
- Engine modules: none where `NetCore.init.gen.cpp` already holds the value the patched tool produces.
  The Mac Studio's `Mac/UnrealEditor` copy held `0x015E0A5C` on 2026-12-02. A machine or target that holds
  the other value gets one last NetCore recompile and relink (and BuildId change), then stays put.
- `UnrealBuildTool.dll` itself is not newer afterwards (see "Apply": unchanged files keep their dates), so
  nothing keys off a new tool date beyond `EpicGames.UHT.dll`. On the Mac Studio the engine BuildId was the
  same before and after.

### Applied

| Machine | Date | How | Result |
|---|---|---|---|
| Mac Studio | 2026-12-03 | `git apply`, then `Engine/Build/BatchFiles/BuildUAT.sh` (13 s), with everything idle | Engine BuildId unchanged (`d0dcaea9-905e-4e24-b503-d24b4202961e`). NetCore `0x015E0A5C` and IrisCore `0x8EA52917`, unchanged and the same from run to run. `EpicGames.UHT.dll` dated 2026-12-03; `UnrealBuildTool.dll` kept its old date. |
| Windows ProBook | not yet | | |
| Linux iMac | not yet | | |

### Revert

Same conditions as applying (everything idle, one step):

```
git checkout -- Engine/Source/Programs/Shared/EpicGames.UHT/Types/UhtHeaderFile.cs
```

then the same `BuildUAT.sh` / `BuildUAT.bat`.

### Test record (Mac Studio, 2026-12-02)

The patch was compiled in a scratch folder against the engine's prebuilt assemblies and run from a copy
of the UBT binaries with `-rootdirectory=<engine>`, under a sandbox that denied every write to the engine
tree (no write was denied). Target: StormglassEditor manifest, 19,766 generated files per run. The scratch
build also carried test-only code (output directory override, a dump of type-less headers, and for the
forced-race rows a 1.5 s delay before `PushModel.h` is read).

| Test | Unpatched (scratch build) | This patch |
|---|---|---|
| `-NoGoWide` | 1 of 1 `0x858D5FE0`, PushModel.h not exported | 1 of 1 `0x015E0A5C`, PushModel.h exported |
| Parallel with forced race | 5 of 5 `0x858D5FE0` | 5 of 5 `0x015E0A5C` |
| Parallel, normal | 3 of 60 `0x858D5FE0` | 25 of 25 `0x015E0A5C` |

IrisCore was `0x8EA52917` in every run. Each of the 31 patched runs was compared file by file (sha1) with
an unpatched run that had the common hash: all 19,766 files identical. An earlier variant of the patch
with a lock around the loop gave 72 of 72 `0x015E0A5C` in normal parallel runs.
