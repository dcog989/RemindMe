#!/usr/bin/env bash
#
# Build and install remindme, then restart KRunner so it picks up the runner.
#
#   ./packaging/install.sh            # install into ~/.local (no sudo)
#   ./packaging/install.sh --system   # install into /usr (uses sudo)
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$script_dir/.."

# shellcheck source=preset-args.sh
source "$script_dir/preset-args.sh" "$@"

cmake --preset "$preset"
cmake --build --preset "$preset"
# shellcheck disable=SC2086
$sudo cmake --install "build/$preset"
# Keep the file list where `just clean` cannot take it: the build manifest is the only record of
# what to remove later.
install -Dm644 "build/$preset/install_manifest.txt" "$manifest_copy"

echo "==> Installed ($preset). Restarting KRunner"
bash "$script_dir/restart-krunner.sh"
echo "Try: rme 5  |  rme list  |  rme cancel 3"
