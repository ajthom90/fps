#!/usr/bin/env bash
# Compile one STORMGLASS target against the source-built engine on this machine.
#
#   ci/build.sh <Target> <Platform> [Configuration]
#   ci/build.sh StormglassServer Linux Development
#
# The engine is found at $UE_ROOT (default: ~/UnrealEngine). Self-hosted runners
# can set UE_ROOT in the runner's .env file. See docs/CI.md.
#
# Runs from any directory; builds the repo this script lives in. Fails if the
# engine's version doesn't match the pin in docs/ENGINE.md.
set -euo pipefail

if [ $# -lt 2 ]; then
  echo "usage: $0 <Target> <Platform> [Configuration]" >&2
  exit 2
fi
target=$1
platform=$2
config=${3:-Development}

repo=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
ue=${UE_ROOT:-$HOME/UnrealEngine}

err() {
  if [ -n "${GITHUB_ACTIONS:-}" ]; then echo "::error::$*"; else echo "error: $*" >&2; fi
}
warn() {
  if [ -n "${GITHUB_ACTIONS:-}" ]; then echo "::warning::$*"; else echo "warning: $*" >&2; fi
}

if [ ! -f "$ue/Engine/Build/Build.version" ]; then
  err "no engine at $ue (set UE_ROOT; see docs/CI.md)"
  exit 1
fi

# --- Engine pin -------------------------------------------------------------
# docs/ENGINE.md table rows: | Engine | Unreal Engine **5.8.4** |  and  | Commit | `<sha>` (...) |
# shellcheck disable=SC2016  # backticks in sed patterns are literal
pin_version=$(sed -n 's/^| Engine | Unreal Engine \*\*\([0-9][0-9.]*\)\*\*.*/\1/p' "$repo/docs/ENGINE.md" | head -n1)
# shellcheck disable=SC2016
pin_commit=$(sed -n 's/^| Commit | `\([0-9a-f]\{40\}\)`.*/\1/p' "$repo/docs/ENGINE.md" | head -n1)
if [ -z "$pin_version" ]; then
  err "can't read the engine version from docs/ENGINE.md"
  exit 1
fi

ver_field() {
  sed -n "s/.*\"$1\"[[:space:]]*:[[:space:]]*\([0-9][0-9]*\).*/\1/p" "$ue/Engine/Build/Build.version" | head -n1
}
engine_version="$(ver_field MajorVersion).$(ver_field MinorVersion).$(ver_field PatchVersion)"
if [ "$engine_version" != "$pin_version" ]; then
  err "engine at $ue is $engine_version, but docs/ENGINE.md pins $pin_version"
  exit 1
fi

if [ -e "$ue/.git" ] && engine_commit=$(git -C "$ue" rev-parse HEAD 2>/dev/null); then
  if [ -n "$pin_commit" ] && [ "$engine_commit" != "$pin_commit" ]; then
    warn "engine at $ue is commit $engine_commit, docs/ENGINE.md pins $pin_commit"
  fi
fi
echo "Engine $engine_version at $ue"

# --- Build ------------------------------------------------------------------
project="$repo/Stormglass.uproject"
case "$platform" in
  Mac)   ubt=("$ue/Engine/Build/BatchFiles/Mac/Build.sh") ;;
  Linux) ubt=("$ue/Engine/Build/BatchFiles/Linux/Build.sh") ;;
  Win64)
    # Git Bash on Windows: hand Windows paths to the batch file.
    project=$(cygpath -w "$project")
    ubt=(cmd.exe //c "$(cygpath -w "$ue/Engine/Build/BatchFiles/Build.bat")")
    ;;
  *) err "unsupported platform '$platform' (Mac, Linux or Win64)"; exit 2 ;;
esac

echo "Building $target $platform $config"
# -WaitMutex: queue behind any other UBT run on this machine (e.g. the editor or
# a local build) instead of failing.
"${ubt[@]}" "$target" "$platform" "$config" "-Project=$project" -WaitMutex
