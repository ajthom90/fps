#!/usr/bin/env python3
"""Benchmark driver for the packaged STORMGLASS Mac build (docs/PERFORMANCE.md, Tools/perf/README.md).

  bench.py baseline --host studio|mini --res 1280x720|default --tag NAME [--build 2026-12-04-perf] [--fresh] [--delay 60] [--epic]
  bench.py ab       --host studio|mini --res ... --view A --tag NAME [--set sg|r|x|combo | --varfile FILE.json]
  bench.py script   --host ... --res ... --script FILE --tag NAME      (any sg.Debug.Script file)
  bench.py query | soak | collect

--res default passes only -windowed, so the game uses its saved (or first-run) resolution in a window.
--fresh moves the saved GameUserSettings.ini aside for the run, so the game starts as on a new machine;
the file is put back afterwards. --delay waits before the first step (first-run calibration needs about 50 s).
--epic forces every quality group to Epic at the engine's own default render scale, as phase 1 measured.

Writes an sg.Debug.Script file into the app's sandbox container, launches the app, waits for it to
quit, and copies its CSVs, log and screenshots to ~/projects/fps-perf-out/runs/<tag>/.
The app is sandboxed, so the script has to live inside its container.
"""
import argparse, json, os, shlex, signal, subprocess, sys, time

OUT = os.path.expanduser(os.environ.get("SG_PERF_OUT", "~/projects/fps-perf-out/runs"))
BUILD = "2026-12-03"
CONT = "Library/Containers/com.YourCompany.Stormglass/Data"
SAVED = CONT + "/Library/Application Support/Epic/Stormglass/Saved"
LOG = CONT + "/Library/Logs/Stormglass/Stormglass.log"
HOSTS = {
    # {build} is the folder under ~/StormglassBuilds (--build). The Studio keeps UAT's Mac/ level; the Mini's copy does not.
    "studio": dict(ssh=None, app="StormglassBuilds/{build}/Mac/Stormglass.app"),
    "mini": dict(ssh="andrews-mac-mini.local", app="StormglassBuilds/{build}/Stormglass.app"),
}
# metres, z at the feet, yaw, pitch (Tidewall.json "views": eye z - 1.7)
VIEWS = {
    "A": ("basin", "60 54.5 0.0 55 -16"),        # basin_and_bridge
    "S": ("sea", "70 53.6 0.0 90 -6"),           # from the rim, straight out over the basin to the sea
    "B": ("crane", "63.5 4.5 7.0 0 -2"),         # crane_deck
    "C": ("hall", "42.5 44.5 0.0 -18 2"),        # hall_from_west_main_door (pump hall)
}
QUERY = """r.ScreenPercentage r.ScreenPercentage.Default r.ScreenPercentage.Default.Desktop.Mode r.AntiAliasingMethod
r.TSR.History.ScreenPercentage r.DynamicGlobalIlluminationMethod r.ReflectionMethod r.Shadow.Virtual.Enable
r.Shadow.Virtual.ResolutionLodBiasDirectional r.Shadow.Virtual.ResolutionLodBiasLocal r.Shadow.Virtual.SMRT.RayCountDirectional
r.Shadow.Virtual.SMRT.SamplesPerRayDirectional r.VolumetricCloud r.VolumetricCloud.ViewRaySampleMaxCount
r.VolumetricCloud.ReflectionRaySampleMaxCount r.VolumetricCloud.ShadowMap r.VolumetricRenderTarget r.VolumetricRenderTarget.Mode
r.VolumetricFog r.VolumetricFog.GridPixelSize r.VolumetricFog.GridSizeZ r.VolumetricFog.HistoryMissSupersampleCount
r.SkyLight.RealTimeReflectionCapture r.SkyLight.RealTimeReflectionCapture.TimeSlice r.SkyAtmosphere.FastSkyLUT
r.Lumen.DiffuseIndirect.Allow r.Lumen.Reflections.Allow r.Lumen.ScreenProbeGather.DownsampleFactor
r.Lumen.ScreenProbeGather.TracingOctahedronResolution r.Lumen.Reflections.DownsampleFactor r.Lumen.TraceMeshSDFs
r.Lumen.HardwareRayTracing r.LumenScene.SurfaceCache.AtlasSize r.Lumen.ScreenProbeGather.ShortRangeAO
r.Lumen.TranslucencyVolume.Enable r.Lumen.TranslucencyReflections.FrontLayer.Enable r.Water.SingleLayer.Reflection
r.Nanite r.RayTracing r.MeshDrawCommands.DynamicInstancing r.GPUScene.ParallelUpdate r.Mobile.SupportGPUScene
r.DistanceFieldAO r.AmbientOcclusionLevels r.SSR.Quality r.BloomQuality r.MotionBlurQuality r.DepthOfFieldQuality
r.Tonemapper.Quality r.SeparateTranslucency
r.SeparateTranslucencyScreenPercentage r.VSync t.MaxFPS r.Mac.HighDPI? sg.Rain
sg.ResolutionQuality sg.ViewDistanceQuality sg.AntiAliasingQuality sg.ShadowQuality sg.GlobalIlluminationQuality
sg.ReflectionQuality sg.PostProcessQuality sg.TextureQuality sg.EffectsQuality sg.FoliageQuality sg.ShadingQuality
r.VolumetricCloud.ShadowMap.MaxResolution r.VolumetricCloud.ShadowMap.RaySampleMaxCount r.VolumetricCloud.ShadowMap.SpatialFiltering
r.VolumetricCloud.ShadowMap.TemporalFiltering.NewFrameWeight r.VolumetricCloud.SkyAO r.VolumetricCloud.SkyAO.MaxResolution
r.VolumetricCloud.Shadow.ViewRaySampleMaxCount r.VolumetricCloud.Shadow.ReflectionRaySampleMaxCount r.VolumetricCloud.HighQualityAerialPerspective
r.VolumetricCloud.DistanceToSampleMaxCount r.VolumetricCloud.SampleMinCount r.VolumetricCloud.StepSizeOnZeroConservativeDensity
r.TSR.History.UpdateQuality r.TSR.RejectionAntiAliasingQuality r.TSR.ShadingRejection.Flickering r.TSR.History.R11G11B10
r.LumenScene.Radiosity r.Lumen.ScreenProbeGather.RadianceCache r.Lumen.ScreenProbeGather.RadianceCache.ProbeResolution
r.Lumen.ScreenProbeGather.RadianceCache.NumProbesToTraceBudget r.Lumen.RadianceCache.NumFramesToKeepCachedProbes
r.Lumen.ScreenProbeGather.ScreenTraces r.Lumen.ScreenProbeGather.FullResolutionJitterWidth r.Lumen.ScreenProbeGather.Temporal.MaxFramesAccumulated
r.LumenScene.Radiosity.ProbeSpacing r.LumenScene.Lighting.UpdateFactor r.LumenScene.Radiosity.UpdateFactor r.LumenScene.DirectLighting.UpdateFactor
r.LumenScene.GlobalSDF.Resolution r.Lumen.TraceDistanceScale r.LumenScene.FarField r.Shadow.Virtual.Stats r.Shadow.Virtual.ShowStats
r.DistanceFields.MaxPerMeshResolution r.AOGlobalDistanceField r.GenerateMeshDistanceFields r.Shadow.DistanceScale r.SkyLight.RealTimeReflectionCapture.DepthBuffer
r.SkyLight.RealTimeReflectionCapture.ShadowFromOpaque r.SkyLight.CubemapMaxResolution""".split()


EPIC = [f"sg.{g}Quality 3" for g in ("ViewDistance", "AntiAliasing", "Shadow", "GlobalIllumination", "Reflection", "PostProcess",
                                        "Texture", "Effects", "Foliage", "Shading")] + ["r.ScreenPercentage 0"]


def baseline_script(views, seconds=20, settle=5, delay=0.0, pre=(), warmed=()):
    L = ["1 cmd r.VSync 0", "1 cmd t.MaxFPS 0"]
    t = 2.0 + delay
    for c in pre:
        L.append(f"{t} cmd {c}"); t += 0.05
    if pre:
        t += 8
    for v in views:                      # throwaway pass: compile shaders, fill caches
        L.append(f"{t} tp {VIEWS[v][1]}"); t += 4
    for c in warmed:                     # after the throwaway pass (e.g. hold the sky capture)
        L.append(f"{t} cmd {c}"); t += 0.05
    segs = []
    for v in views:
        name = VIEWS[v][0]
        L.append(f"{t} tp {VIEWS[v][1]}"); t += settle
        L.append(f"{t} shot before-{name}"); t += 1.5
        L.append(f"{t} cmd CsvProfile Start"); t += seconds
        L.append(f"{t} cmd CsvProfile Stop"); t += 1.5
        L.append(f"{t} cmd ProfileGPU"); t += 2
        segs.append(name)
    for q in QUERY:
        if q.endswith("?"):
            continue
        L.append(f"{t} cmd {q}"); t += 0.02
    t += 1
    L.append(f"{t} quit")
    return L, segs


SG = [("sg.GlobalIlluminationQuality", "GI"), ("sg.ReflectionQuality", "Refl"), ("sg.ShadowQuality", "Shadow"),
      ("sg.EffectsQuality", "Effects"), ("sg.PostProcessQuality", "Post")]
PPV = "set PostProcessVolume Settings (LumenSceneLightingQuality={0},LumenSceneDetail={0},LumenFinalGatherQuality={0},LumenReflectionQuality={0})"


def ab_variants(which, defaults):
    """(name, [set cmds], [restore cmds]). `defaults` maps cvar -> value string read from a baseline log."""
    d = lambda k: defaults[k]
    V = []
    if which in ("sg", "all"):
        for cv, n in SG:
            V.append((f"{n}=High", [f"{cv} 2"], [f"{cv} 3"]))
            V.append((f"{n}=Medium", [f"{cv} 1"], [f"{cv} 3"]))
        V.append(("AllFive=High", [f"{cv} 2" for cv, _ in SG], [f"{cv} 3" for cv, _ in SG]))
        V.append(("AllFive=Medium", [f"{cv} 1" for cv, _ in SG], [f"{cv} 3" for cv, _ in SG]))
    if which in ("r", "all"):
        def one(name, cv, val):
            V.append((name, [f"{cv} {val}"], [f"{cv} {d(cv)}"]))
        one("ScreenPct25", "r.ScreenPercentage", 25)
        one("ScreenPct50", "r.ScreenPercentage", 50)
        one("ScreenPct67", "r.ScreenPercentage", 67)
        one("ScreenPct75", "r.ScreenPercentage", 75)
        one("ScreenPct100", "r.ScreenPercentage", 100)
        one("CloudOff", "r.VolumetricCloud", 0)
        one("CloudRays/2", "r.VolumetricCloud.ViewRaySampleMaxCount", max(8, int(float(d("r.VolumetricCloud.ViewRaySampleMaxCount")) / 2)))
        one("CloudRays/4", "r.VolumetricCloud.ViewRaySampleMaxCount", max(8, int(float(d("r.VolumetricCloud.ViewRaySampleMaxCount")) / 4)))
        for m in (0, 1, 2, 3):
            if str(m) != d("r.VolumetricRenderTarget.Mode"):
                one(f"CloudRTMode{m}", "r.VolumetricRenderTarget.Mode", m)
        one("CloudShadowMapOff", "r.VolumetricCloud.ShadowMap", 0)
        one("VolFogOff", "r.VolumetricFog", 0)
        one("VolFogPixel16", "r.VolumetricFog.GridPixelSize", 16)
        one("VolFogZ64", "r.VolumetricFog.GridSizeZ", 64)
        V.append(("VolFogPixel16+Z64", ["r.VolumetricFog.GridPixelSize 16", "r.VolumetricFog.GridSizeZ 64"],
                  [f"r.VolumetricFog.GridPixelSize {d('r.VolumetricFog.GridPixelSize')}", f"r.VolumetricFog.GridSizeZ {d('r.VolumetricFog.GridSizeZ')}"]))
        one("RainOff", "sg.Rain", 0)
        one("SkyCaptureOff", "r.SkyLight.RealTimeReflectionCapture", 0)
        ts = d("r.SkyLight.RealTimeReflectionCapture.TimeSlice")
        one("SkyCaptureTimeSlice" + ("0" if ts == "1" else "1"), "r.SkyLight.RealTimeReflectionCapture.TimeSlice", 0 if ts == "1" else 1)
        V.append(("PPVLumenQuality1", [PPV.format("1.0")], [PPV.format("2.0")]))
        one("LumenReflOff", "r.Lumen.Reflections.Allow", 0)
        one("LumenGIOff", "r.Lumen.DiffuseIndirect.Allow", 0)
        V.append(("LumenGI+ReflOff", ["r.Lumen.DiffuseIndirect.Allow 0", "r.Lumen.Reflections.Allow 0"],
                  ["r.Lumen.DiffuseIndirect.Allow 1", "r.Lumen.Reflections.Allow 1"]))
        one("VSMOff", "r.Shadow.Virtual.Enable", 0)
        one("VSMDirBias1", "r.Shadow.Virtual.ResolutionLodBiasDirectional", 1)
        one("WaterReflOff", "r.Water.SingleLayer.Reflection", 0)
    if which == "x":
        def one(name, cv, val):
            V.append((name, [f"{cv} {val}"], [f"{cv} {d(cv)}"]))
        one("AA=High", "sg.AntiAliasingQuality", 2)
        one("AA=Medium", "sg.AntiAliasingQuality", 1)
        one("TSRHistory100", "r.TSR.History.ScreenPercentage", 100)
        V.append(("TAAinsteadOfTSR", ["r.AntiAliasingMethod 2"], ["r.AntiAliasingMethod 4"]))
        one("CloudShadowRes1024", "r.VolumetricCloud.ShadowMap.MaxResolution", 1024)
        one("CloudShadowRes512", "r.VolumetricCloud.ShadowMap.MaxResolution", 512)
        one("CloudShadowRays/4", "r.VolumetricCloud.ShadowMap.RaySampleMaxCount", max(4, int(float(d("r.VolumetricCloud.ShadowMap.RaySampleMaxCount")) / 4)))
        one("CloudShadowFilterOff", "r.VolumetricCloud.ShadowMap.SpatialFiltering", 0)
        one("CloudSkyAOOff", "r.VolumetricCloud.SkyAO", 0)
        one("CloudSecondaryRays/4", "r.VolumetricCloud.Shadow.ViewRaySampleMaxCount", max(1, int(float(d("r.VolumetricCloud.Shadow.ViewRaySampleMaxCount")) / 4)))
        V.append(("CloudOff+ShadowMapOff", ["r.VolumetricCloud 0", "r.VolumetricCloud.ShadowMap 0"], ["r.VolumetricCloud 1", "r.VolumetricCloud.ShadowMap 1"]))
        one("RadiosityOff", "r.LumenScene.Radiosity", 0)
        one("RadianceCacheOff", "r.Lumen.ScreenProbeGather.RadianceCache", 0)
        one("LumenScreenTracesOff", "r.Lumen.ScreenProbeGather.ScreenTraces", 0)
        one("TranslucencyVolumeDim32", "r.TranslucencyLightingVolumeDim", 32)
        one("LumenTranslucencyVolOff", "r.Lumen.TranslucencyVolume.Enable", 0)
        one("ViewDistance=High", "sg.ViewDistanceQuality", 2)
        one("Shading=High", "sg.ShadingQuality", 2)
        ALL = ["sg.GlobalIlluminationQuality", "sg.ReflectionQuality", "sg.ShadowQuality", "sg.EffectsQuality", "sg.PostProcessQuality", "sg.AntiAliasingQuality"]
        V.append(("AllSix=High", [f"{c} 2" for c in ALL], [f"{c} 3" for c in ALL]))
        V.append(("AllSix=Medium", [f"{c} 1" for c in ALL], [f"{c} 3" for c in ALL]))
        V.append(("AllSix=Low", [f"{c} 0" for c in ALL], [f"{c} 3" for c in ALL]))
    if which == "combo":
        ppv1, ppv2 = PPV.format("1.0"), PPV.format("2.0")
        def combo(name, on, off):
            V.append((name, on, off))
        cs = (["r.VolumetricCloud.ShadowMap 0"], ["r.VolumetricCloud.ShadowMap 1"])
        tsr = (["r.TSR.History.ScreenPercentage 100"], ["r.TSR.History.ScreenPercentage 200"])
        gih = (["sg.GlobalIlluminationQuality 2"], ["sg.GlobalIlluminationQuality 3"])
        gim = (["sg.GlobalIlluminationQuality 1"], ["sg.GlobalIlluminationQuality 3"])
        pp = ([ppv1], [ppv2])
        cl = (["r.VolumetricCloud 0"], ["r.VolumetricCloud 1"])
        sky = (["r.SkyLight.RealTimeReflectionCapture 0"], ["r.SkyLight.RealTimeReflectionCapture 1"])
        sp50 = (["r.ScreenPercentage 50"], ["r.ScreenPercentage 0"])
        def add(name, *parts):
            combo(name, sum((p[0] for p in parts), []), sum((p[1] for p in parts), []))
        add("C1:CloudShadowOff", cs)
        add("C2:C1+PPVLumen1", cs, pp)
        add("C3:C2+TSRHist100", cs, pp, tsr)
        add("C4:C3+GI=High", cs, pp, tsr, gih)
        add("C5:C3+GI=Medium", cs, pp, tsr, gim)
        add("C6:C5+CloudsOff", cs, pp, tsr, gim, cl)
        add("C7:C4+CloudsOff", cs, pp, tsr, gih, cl)
        add("C8:C4+ScreenPct50", cs, pp, tsr, gih, sp50)
        add("C9:C5+ScreenPct50", cs, pp, tsr, gim, sp50)
        add("C10:C6+ScreenPct50", cs, pp, tsr, gim, cl, sp50)
        add("C11:C3+SkyCaptureOff", cs, pp, tsr, sky)
    return V


def soak_script(seconds):
    return ["1 cmd r.VSync 0", "1 cmd t.MaxFPS 0", "2 tp 63.5 4.5 7.0 0 -2", f"{seconds} quit"], []


def query_script():
    L = ["1 cmd r.VSync 0"]; t = 4.0
    for q in QUERY:
        if not q.endswith("?"):
            L.append(f"{t} cmd {q}"); t += 0.02
    L.append(f"{t} tp 63.5 4.5 7.0 0 -2"); t += 4
    L.append(f"{t} cmd r.MeshDrawCommands.LogDynamicInstancingStats 1"); t += 1
    L.append(f"{t} cmd r.MeshDrawCommands.LogDynamicInstancingStats 1"); t += 1
    L.append(f"{t} cmd stat SceneRendering"); t += 0.2
    L.append(f"{t} cmd stat RHI"); t += 3
    L.append(f"{t} shot stats-crane"); t += 1
    L.append(f"{t} tp 42.5 44.5 0.0 -18 2"); t += 4
    L.append(f"{t} cmd r.MeshDrawCommands.LogDynamicInstancingStats 1"); t += 1
    L.append(f"{t} shot stats-hall"); t += 1
    L.append(f"{t} quit")
    return L, []


def ab_script(view, variants, seconds=8, settle=4, base_every=5, pre=()):
    L = ["1 cmd r.VSync 0", "1 cmd t.MaxFPS 0", f"2 tp {VIEWS[view][1]}"] + [f"3 cmd {c}" for c in pre]
    t = 10.0
    segs = []

    def capture(name, shot=True):
        nonlocal t
        L.append(f"{t} cmd CsvProfile Start"); t += seconds
        L.append(f"{t} cmd CsvProfile Stop"); t += 0.7
        if shot:
            L.append(f"{t} shot ab-{len(segs):02d}-{name.replace('/', '_').replace('=', '-').replace('+', '_').replace(':', '_')}")
        t += 0.8
        segs.append(name)

    capture("BASE")
    for i, (name, on, off) in enumerate(variants):
        for c in on:
            L.append(f"{t} cmd {c}")
        t += settle
        capture(name)
        L.append(f"{t} cmd ProfileGPU") if name in ("CloudOff", "VolFogOff", "RainOff", "PPVLumenQuality1", "SkyCaptureOff") else None
        t += 1.2
        for c in off:
            L.append(f"{t} cmd {c}")
        t += settle
        if (i + 1) % base_every == 0 or i == len(variants) - 1:
            capture("BASE", shot=False)
    t += 1
    L.append(f"{t} quit")
    return L, segs


def home(host):
    h = HOSTS[host]
    if "home" not in h:
        try:
            r = sh(host, "echo $HOME", timeout=20)
        except subprocess.TimeoutExpired:
            sys.exit(f"cannot reach {host}: no answer over ssh in 20 s")
        if r.returncode != 0 or not r.stdout.strip():
            sys.exit(f"cannot reach {host}: {r.stderr.strip()[:200]}")
        h["home"] = r.stdout.strip()
    return h["home"]


def copy(args, check=False):
    """scp with a limit: a host that went away must not hang the run with the settings moved aside."""
    try:
        return subprocess.run(["scp", "-q", "-o", "ConnectTimeout=15"] + args, check=check, timeout=300)
    except subprocess.TimeoutExpired:
        if check:
            raise SystemExit(f"scp did not finish in 300 s: {args[-1]}")
        print(f"scp did not finish in 300 s: {args[-1]}")
        return None


def sh(host, cmd, **kw):
    h = HOSTS[host]
    kw.setdefault("timeout", 90)      # only the game launch runs longer, and it passes its own
    if h["ssh"]:
        return subprocess.run(["ssh", h["ssh"], cmd], capture_output=True, text=True, **kw)
    return subprocess.run(cmd, shell=True, capture_output=True, text=True, **kw)


PROCS = "ps -Ao pid,pcpu,comm | egrep 'MacOS/(Stormglass|UnrealEditor|UnrealGame|ShaderCompileWorker|UnrealBuildTool)|dotnet|clang' | grep -v egrep | cut -c1-160"


def binary(h):
    return f"{h['app'].format(build=BUILD)}/Contents/MacOS/Stormglass"


def kill_game(host, h):
    """Stop the game this tool started (matched by the build's own path), and wait for it to go."""
    # [S] keeps the pattern from matching the shell that runs this very command line
    pat = binary(h).replace("MacOS/Stormglass", "MacOS/[S]tormglass")
    sh(host, f"pkill -f '{pat}'; for i in 1 2 3 4 5 6 7 8 9 10; do pgrep -f '{pat}' >/dev/null || break; sleep 1; done; pkill -9 -f '{pat}'; true")


def launch(host, h, args, timeout):
    # the binary itself, as the .command launcher does
    wake = "caffeinate -u -t 3; cd /tmp; " if h["ssh"] else ""
    try:
        return sh(host, f"{wake}caffeinate -d -i ~/{binary(h)} {args} > /dev/null 2>&1", timeout=timeout)
    except subprocess.TimeoutExpired:
        print(f"the game did not quit within {timeout:.0f} s; stopping it")
        kill_game(host, h)
        return subprocess.CompletedProcess([], -9, "", "timed out")


def script_seconds(lines):
    return max(float(l.split()[0]) for l in lines if l)


def _terminated(signum, frame):
    # kill and a closed terminal end the run through the same clean-up as Ctrl-C
    raise SystemExit(f"stopped by signal {signum}")


def run(host, tag, lines, segs, res, extra="", fresh=False, autodetect=False):
    signal.signal(signal.SIGTERM, _terminated)
    signal.signal(signal.SIGHUP, _terminated)
    h = HOSTS[host]
    out = os.path.join(OUT, tag)
    os.makedirs(out, exist_ok=True)
    script = os.path.join(out, "script.txt")
    open(script, "w").write("\n".join(l for l in lines if l) + "\n")
    json.dump(dict(host=host, res=res, segs=segs, extra=extra, build=BUILD, fresh=fresh, started=time.strftime("%F %T")), open(os.path.join(out, "meta.json"), "w"), indent=1)
    hm = home(host)
    ini = f"~/'{SAVED}/Config/Mac/GameUserSettings.ini'"
    kept = f"~/{CONT}/bench/GameUserSettings.kept.ini"
    lock = f"~/{CONT}/bench/lock"
    # Nothing is touched while a game is running or another bench.py holds the machine.
    others = sh(host, PROCS).stdout.strip()
    open(os.path.join(out, "other-processes-before.txt"), "w").write(others + "\n")
    if "MacOS/Stormglass" in others:
        sys.exit(f"a Stormglass game is running on {host}; not starting:\n{others}")
    if sh(host, f"mkdir -p ~/{CONT}/bench && mkdir {lock}").returncode != 0:
        sys.exit(f"another bench.py holds {host} (or one died: check no game is running there, then remove {lock})")
    try:
        # The player's saved settings are copied aside for the run and put back after it, whatever the game
        # wrote. A copy still there now was left by a run that died (no game is running and the lock was
        # free): it is the player's file, so it goes back first and is never snapshotted over.
        sh(host, f"if [ -f {kept} ]; then cp -p {kept} {ini}; elif [ -f {ini} ]; then cp -p {ini} {kept}; fi")
        if fresh:
            sh(host, f"rm -f {ini}")
        # clean the container's previous capture output (only this app's own Saved/Profiling and Saved/Demo)
        sh(host, f"rm -rf ~/'{SAVED}/Profiling/CSV' ~/'{SAVED}/Demo'")
        remote_script = f"{hm}/{CONT}/bench/{tag}.txt"
        if h["ssh"]:
            copy([script, f"{h['ssh']}:{remote_script}"], check=True)
        else:
            subprocess.run(["cp", script, remote_script], check=True)
        resargs = "" if res == "native" else "-windowed" if res == "default" else "-windowed -ResX={} -ResY={}".format(*res.split("x"))
        # 2: detect and calibrate as on a first start, and time frames without keyboard focus too (nobody is at the machine)
        args = (f"/Game/Maps/Tidewall {resargs} -nosplash -unattended -NoSound -csvGpuStats {extra} "
                f"-dpcvars=sg.Bots.Count=4,sg.Bots.Teams=2,sg.Bots.IgnoreHumans=1,sg.Video.AutoDetect={2 if fresh or autodetect else 0},sg.Debug.Script={remote_script}")
        limit = script_seconds(lines) + 120
        for attempt in range(4):
            t0 = time.time()
            r = launch(host, h, args, limit)
            if time.time() - t0 > 20:
                break
            print(f"{tag}: exited after {time.time() - t0:.0f} s rc={r.returncode} (startup crash?), retrying")
            if fresh:
                sh(host, f"rm -f {ini}")     # the start that died may have written one; the retry is a first start too
            time.sleep(3)
        print(f"{tag}: game exited after {time.time() - t0:.0f} s rc={r.returncode} {r.stderr.strip()[:200]}")
        after = sh(host, PROCS).stdout.strip()
        open(os.path.join(out, "other-processes-after.txt"), "w").write(after + "\n")
        collect(host, out, segs, tag)
    finally:
        # Also on Ctrl-C, kill or a closed terminal: the game must be gone before the settings go back, or it
        # would write its own on exit. A second signal must not cut the clean-up short.
        signal.signal(signal.SIGTERM, signal.SIG_IGN)
        signal.signal(signal.SIGHUP, signal.SIG_IGN)
        try:
            kill_game(host, h)
        finally:
            try:
                r = sh(host, f"[ -f {kept} ] && cp -p {kept} {ini} && rm -f {kept}; rmdir {lock}")
                problem = r.stderr.strip()[:200] if r.returncode != 0 else None
            except subprocess.TimeoutExpired:
                problem = "no answer in time"
            if problem is not None:
                print(f"clean-up on {host} did not finish ({problem}): check {kept} and {lock}")


def collect(host, out, segs, tag):
    h = HOSTS[host]; home = globals()["home"](host)
    for sub in ("csv", "shots"):
        d = os.path.join(out, sub)
        os.makedirs(d, exist_ok=True)
        for old in os.listdir(d):         # a tag run twice: only the latest run's files count
            os.remove(os.path.join(d, old))
    if h["ssh"]:
        copy([f"{h['ssh']}:{home}/{SAVED}/Profiling/CSV/*.csv".replace(" ", "\\ "), os.path.join(out, "csv")])
        copy([f"{h['ssh']}:{home}/{SAVED}/Demo/*.png".replace(" ", "\\ "), os.path.join(out, "shots")])
        copy([f"{h['ssh']}:{home}/{LOG}", os.path.join(out, "game.log")])
        copy([f"{h['ssh']}:{home}/{SAVED}/Config/Mac/GameUserSettings.ini".replace(" ", "\\ "), os.path.join(out, "GameUserSettings.after.ini")])
    else:
        subprocess.run(f"cp ~/'{SAVED}'/Profiling/CSV/*.csv '{out}/csv/'; cp ~/'{SAVED}'/Demo/*.png '{out}/shots/'; cp ~/'{LOG}' '{out}/game.log'; "
                       f"cp ~/'{SAVED}/Config/Mac/GameUserSettings.ini' '{out}/GameUserSettings.after.ini'", shell=True)
    n = len(os.listdir(os.path.join(out, "csv")))
    print(f"{tag}: {n} CSVs for {len(segs)} segments -> {out}")


def read_defaults(logfile):
    import re
    d = {}
    for line in open(logfile, errors="replace"):
        m = re.search(r'^(?:\[[^\]]*\]\[[ \d]*\])?(\S+) = "([^"]*)"', line)
        if m:
            d[m.group(1)] = m.group(2)
    return d


def cmds(path):
    return [l.strip() for l in open(path) if l.strip() and not l.startswith("#")] if path else []


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("mode", choices=["baseline", "ab", "query", "collect", "soak", "script"])
    ap.add_argument("--host", required=True)
    ap.add_argument("--res", required=True)
    ap.add_argument("--tag", required=True)
    ap.add_argument("--views", default="ASBC")
    ap.add_argument("--view", default="A")
    ap.add_argument("--set", default="all")
    ap.add_argument("--defaults", help="game.log of a baseline run on the same host/res (for restore values)")
    ap.add_argument("--seconds", type=float, default=None)
    ap.add_argument("--extra", default="")
    ap.add_argument("--dry", action="store_true")
    ap.add_argument("--only", help="comma list of variant names, run in this order")
    ap.add_argument("--build", default=BUILD, help="folder under ~/StormglassBuilds")
    ap.add_argument("--fresh", action="store_true", help="start with no saved GameUserSettings.ini (restored afterwards)")
    ap.add_argument("--autodetect", action="store_true", help="leave the first-run detection on without --fresh (to test it against saved settings)")
    ap.add_argument("--delay", type=float, default=0.0, help="seconds to wait before the first step")
    ap.add_argument("--epic", action="store_true", help="baseline: force every quality group to Epic first")
    ap.add_argument("--pre", help="file of console commands to run before the first view (baseline: after --epic's)")
    ap.add_argument("--warmed", help="baseline: file of console commands to run after the throwaway pass over the views")
    ap.add_argument("--script", help="script: an sg.Debug.Script file to run as it is (time, then tp / cmd / shot / quit)")
    ap.add_argument("--varfile", help="JSON list of [name, [console commands], [restore commands]] to use instead of --set")
    a = ap.parse_args()
    BUILD = a.build
    if a.mode == "collect":
        o = os.path.join(OUT, a.tag)
        collect(a.host, o, json.load(open(os.path.join(o, "meta.json")))["segs"], a.tag); sys.exit()
    if a.mode == "script":
        lines, segs = [l.strip() for l in open(a.script) if l.strip()], []
    elif a.mode == "soak":
        lines, segs = soak_script(a.seconds or 660)
    elif a.mode == "query":
        lines, segs = query_script()
    elif a.mode == "baseline":
        lines, segs = baseline_script(a.views, seconds=a.seconds or 20, delay=a.delay, pre=(EPIC if a.epic else []) + cmds(a.pre), warmed=cmds(a.warmed))
    else:
        if a.varfile:
            variants = [tuple(v) for v in json.load(open(a.varfile))]
        else:
            dflt = read_defaults(a.defaults)
            variants = [v for st in a.set.split(",") for v in ab_variants(st, dflt)]
        if a.only:
            byname = {v[0]: v for v in variants}
            variants = [byname[n] for n in a.only.split(",")]
        lines, segs = ab_script(a.view, variants, seconds=a.seconds or 8, pre=cmds(a.pre))
    if a.dry:
        print("\n".join(l for l in lines if l)); print(segs); sys.exit()
    run(a.host, a.tag, lines, segs, a.res, a.extra, fresh=a.fresh, autodetect=a.autodetect)
