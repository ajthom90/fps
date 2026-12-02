# Continuous integration

Two workflows run on pull requests and on pushes to `main`.

| Workflow | Job | Runs on | What it does |
|---|---|---|---|
| `Checks` ([checks.yml](../.github/workflows/checks.yml)) | Repo checks | GitHub-hosted Ubuntu | [`ci/check_repo.py`](../ci/check_repo.py), actionlint, shellcheck. About a minute, every PR. |
| `Build` ([build.yml](../.github/workflows/build.yml)) | Mac (Editor, Client) | Mac Studio, self-hosted | `StormglassEditor` and `StormglassClient`, Mac Development |
| | Linux (Server) | Ubuntu iMac, self-hosted | `StormglassServer`, Linux Development |
| | Windows (Editor, Client) | HP ProBook, self-hosted | `StormglassEditor` and `StormglassClient`, Win64 Development |

`Build` only runs when code, config, the engine pin or the build scripts change. Each of its jobs is
off until its runner exists and the matching repository variable is set (see
[Turning a machine on](#turning-a-machine-on)). Until then the job shows as skipped.

## What the repo checks catch

`python3 ci/check_repo.py` runs in a second, needs no engine, and is worth running before pushing.

- Build products (`Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/`) or an `Engine/` folder committed.
- Files matching an LFS pattern in `.gitattributes` committed without LFS, and files over 2 MB outside LFS.
- CRLF line endings in source and text files; leftover merge-conflict markers.
- `EngineAssociation` in `Stormglass.uproject` differing from the engine ID pinned in [ENGINE.md](ENGINE.md)
  (Linux tooling rewrites it without braces).
- Modules in `Source/` and in `Stormglass.uproject` out of sync, targets naming unknown modules, and the
  Server target including a client-only module (`SGUI`).
- Module layering (DESIGN.md §3.1): `SGUI, SGAudio → SGGameplay → SGNet/SGOnline → SGCore`, dependencies only
  point down, and `SGNet` and `SGOnline` don't depend on each other. A new `SG*` module must be added
  to `LAYERS` in `ci/check_repo.py`.
- Broken relative links in Markdown files.

## How the build jobs work

- **Checkout.** The repo uses Git's SHA-256 object format, which `actions/checkout` doesn't reliably
  handle, so each job fetches the one commit under test with plain `git` into a SHA-256 repo. LFS
  files stay as pointers; compiling doesn't need assets. A run cancelled mid-checkout can't leave
  the workspace stuck: the next run clears git's lock files first.
- **Incremental.** Each runner keeps its workspace between runs. The checkout removes stray untracked
  files but keeps ignored ones (`Binaries/`, `Intermediate/`), so only changed code recompiles. The
  first run on a machine takes about as long as a clean build (on the Mac Studio, about 7 minutes
  for Editor and Client); later runs are usually a few minutes.
- **Engine.** [`ci/build.sh`](../ci/build.sh) builds against `$UE_ROOT` (default `~/UnrealEngine`) and
  stops if the engine's version differs from [ENGINE.md](ENGINE.md). A different engine commit is a
  warning. It passes `-WaitMutex`, so a CI build waits for a local build or the editor's compile on
  the same machine instead of failing.
- **Separate copy.** The runner builds in its own workspace, not in your working copy, so CI never
  touches uncommitted work. It costs a second set of project build products on each machine (about
  40 GB on the Mac). The engine folder is shared with your local builds: the first build of a target
  also writes engine intermediates under `~/UnrealEngine/Engine/`.
- **One at a time.** A new push to a PR cancels that PR's older run. Each runner runs one job at a time.

You can run the same build by hand: `ci/build.sh StormglassServer Linux Development`.

## Security: this repo is public

A self-hosted runner runs whatever code the job checks out, as the runner's user, on your own
machine. On a public repo anyone can open a pull request, and a `pull_request` run uses the
**workflow files from that PR**. A fork PR can therefore delete the fork check in `build.yml`, or add
its own workflow that targets `self-hosted`, and run code on your machines. A personal-account repo
has no runner groups to limit which workflows may use a runner.

**The simplest fix is to make the repository private** before registering any runner. Then only
people you add can open PRs, and run logs are private too. GitHub-hosted minutes are then metered
(2,000 free a month on a personal account); `Checks` uses about a minute per run. Check GitHub's
current pricing for self-hosted runners on private repos before relying on them being free.

If the repo stays public, all of these are needed:

1. Before registering any runner, set **Settings → Actions → General → Approval for running fork
   pull request workflows from contributors** to *Require approval for all external contributors*.
   This is the actual control: fork PR runs wait until you approve them.
2. **Never approve a fork PR's run without reading its `.github/` and `ci/` changes.** Approving runs
   the PR's version of the workflows.
3. Run each runner as a separate, low-privilege user where you can. This matters most on the iMac,
   where the runner user can otherwise read the other project's runner credentials.
4. Each `Build` job's `if:` skips PRs from forks. That stops accidents, not attacks; keep it on any
   new self-hosted job, and never use the `pull_request_target` trigger.
5. Logs of a public repo's runs are public. The jobs upload no logs or build products, so engine
   source and binaries stay off GitHub (DESIGN.md §3.0). Compiler errors can quote a line or two of
   engine headers, and logs show local paths and your username.

## Setting up a runner

Do this once per machine. Each runner gets its own folder and its own service, so it doesn't touch
any other runner on the machine.

1. **Registration token.** On GitHub: **Settings → Actions → Runners → New self-hosted runner**, pick
   the OS, and copy the download commands and the `--token` value. The token expires after an hour.
   Or, with the GitHub CLI signed in on the machine:
   `gh api -X POST repos/ajthom90/fps/actions/runners/registration-token --jq .token`
2. **Download** the runner into a new folder, `~/actions-runner-fps` (Windows:
   `C:\actions-runner-fps`), using the commands from that page (they carry the current version and
   checksum).
3. **Configure** it with the `stormglass` label. GitHub adds the OS and architecture labels itself.

   ```
   ./config.sh --url https://github.com/ajthom90/fps --token <TOKEN> \
     --name <machine> --labels stormglass --work _work --unattended
   ```

4. **Point it at the engine** if it isn't at `~/UnrealEngine`: add a line such as
   `UE_ROOT=/Users/ajthom90/UnrealEngine` to the `.env` file in the runner folder. The runner reads
   `.env` only when it starts, so restart the service after changing it. Keep spaces out of the
   engine and runner paths.
5. **Install it as a service** so it starts on boot (commands per machine below).
6. **Turn its job on** (next section).

### Mac Studio (macOS, arm64)

- Needs: the engine at `~/UnrealEngine` (done), Xcode 27.2 with the Metal Toolchain, its licence
  accepted (`sudo xcodebuild -license accept`).
- `--name mac-studio`
- Service: `./svc.sh install && ./svc.sh start`. On macOS this is a LaunchAgent for your user, so
  it only runs while you are logged in. Turn on automatic login, or leave the Mac logged in.
- Disk: about 40 GB for the workspace.

### Ubuntu iMac (Linux, x64)

- Needs: the engine at `~/UnrealEngine`, set up for Linux (see ENGINE.md).
- `--name imac-linux`
- Service: `sudo ./svc.sh install "$USER" && sudo ./svc.sh start`. The service is named after this
  repo and runner (`actions.runner.ajthom90-fps.imac-linux`), so the machine's existing runners for
  other projects, their folders and their services are not touched.
- Disk is the tight resource here. Only the Server target builds on this machine. After the first
  run, check both the workspace and the engine folder, since the engine's Server intermediates land
  there: `du -sh ~/actions-runner-fps/_work ~/UnrealEngine`.
- Run it as its own user if you can (see Security), and in any case don't reuse the other project's
  runner folder or service.
- An engine build uses every core. When it runs at the same time as another project's runner job,
  both are slower. Stop this runner (`sudo ./svc.sh stop`) if that becomes a problem.

### HP ProBook (Windows 11, x64)

- Needs: the engine built from source, Visual Studio 2022 with the C++ game development workload, and
  Git for Windows. The jobs use Git Bash, but a default Git install only puts `Git\cmd` on `PATH`.
  Add `C:\Program Files\Git\bin` to the **system** `PATH`, ahead of `C:\Windows\System32` (which
  holds WSL's `bash.exe`), then restart the runner service.
- Use `config.cmd` with the same options and `--name probook`. To run as a service, add
  `--runasservice --windowslogonaccount <you> --windowslogonpassword <password>`, so the service runs
  as you and can reach the engine and Visual Studio; otherwise run `run.cmd` when you want builds.
- Set `UE_ROOT` in `.env`, for example `UE_ROOT=C:/UnrealEngine` (forward slashes, no spaces).
- Long paths: the checkout sets `core.longpaths`; Windows also needs *Enable Win32 long paths* on.

## Turning a machine on

In **Settings → Secrets and variables → Actions → Variables**, add a repository variable:

| Variable | Value | Job |
|---|---|---|
| `CI_MAC` | `true` | Mac (Editor, Client) |
| `CI_LINUX` | `true` | Linux (Server) |
| `CI_WINDOWS` | `true` | Windows (Editor, Client) |

Delete the variable (or set it to anything else) to turn the job off, for example while a machine is
away. With the variable on and the runner offline, the job waits in the queue for up to a day.

To check a new runner, open **Actions → Build → Run workflow** on any branch.

## Required checks

Once `Repo checks` has passed on a few PRs, make it a required status check for `main`. Leave the
`Build` jobs optional: `Build` doesn't run at all on PRs that change no code, and a check that
never reports blocks a required check forever.
