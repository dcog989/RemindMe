#!/usr/bin/env bash
# shellcheck disable=SC2034  # $preset, $sudo and $manifest_copy are read by the script that sources this file
#
# Shared settings for packaging/install.sh and packaging/uninstall.sh. Source it with the caller's
# arguments and it sets $preset and $sudo, or exits on -h/--help or an unknown option. It also names
# the copy of the install manifest that outlives the build tree.
#
#     source "$script_dir/preset-args.sh" "$@"
#
preset="user"
sudo=""
# `just clean` deletes build/ and with it the CMake manifest, which is the only record of what an
# install placed, so a copy lives in the data dir next to the state.
manifest_copy="${XDG_DATA_HOME:-$HOME/.local/share}/krunner-remindme/install_manifest.txt"
for arg in "$@"; do
  case "$arg" in
  --system)
    preset="system"
    sudo="sudo"
    ;;
  --user)
    preset="user"
    sudo=""
    ;;
  -h | --help)
    printf 'usage: %s [--user|--system]\n' "$(basename "$0")"
    exit 0
    ;;
  *)
    printf 'unknown option: %s\n' "$arg" >&2
    exit 2
    ;;
  esac
done
