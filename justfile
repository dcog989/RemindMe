# --- just conventions ---------------------------------------------------------------
# - One runner per repo: no Makefile; scripts stay in package.json/Cargo.toml; CI calls `just`, never the tool underneath.
# - Same recipe names everywhere; add a recipe instead of typing the raw tool.
# - Stages exist where the project has them; a missing stage is exempt, lint and format never.
# - `install` is the only `sudo` recipe. Optional: dev, run, package, clean, update, release.
# - check mirrors CI, lockfiles included (`cargo test --locked`, `bun install --frozen-lockfile`); jobs may narrow it to `just lint` / `just test`.
# - Forwarding recipes are one body line, never the script body; cross-directory work lives here, not in a `package.json` script that `cd`s away.
# - Recipes hold only unguessable knowledge: flags, ordering, env vars, install prefixes, tool versions; not a `cargo build` alias.
# - POSIX `sh` unless fish is needed; no secrets, no network in `check`, no system mutation outside `install`.
# - No recipe installs or downloads tools: call them from PATH; CI pins and installs them.
# - CI jobs that lack a tool narrow `check`, never add an install step to a recipe.
# - Hooks pass file lists to `*-staged` and argument recipes.
# - Edit this header in `~/Projects/.scaffold/template/justfile.jinja` first, then the repos.
# --- end just conventions -----------------------------------------------------------

import? 'format.just'

#----------------------------------------------------------------------
# Verify the repo: lint, format check, tests, build and workflows.
default: check

#----------------------------------------------------------------------
# Build a configured preset.
build preset="user": (init preset)
    cmake --build --preset {{ preset }}

#----------------------------------------------------------------------
# Print the changelog for a tag (`just changelog v1.2.3`).
changelog at:
    cog changelog --at {{ at }}

#----------------------------------------------------------------------
# Everything CI checks, plus workflow lint.
check: check-release workflows

#----------------------------------------------------------------------
# Install into a throwaway prefix and prove every file a run needs landed there.
check-install preset="release": (build preset)
    #!/usr/bin/env bash
    set -euo pipefail
    prefix=$(mktemp -d)
    trap 'rm -rf "$prefix"' EXIT
    # --prefix moves the destinations only: the generated Exec lines still name the configured
    # prefix, so this checks where files land, not what they point at.
    cmake --install build/{{ preset }} --prefix "$prefix"
    missing() {
        echo "the install tree is missing $1" >&2
        exit 1
    }
    for file in share/krunner/dbusplugins/plasma-runner-remindme.desktop \
                share/applications/krunner-remindme.desktop \
                share/icons/hicolor/scalable/apps/io.github.dcog989.remindme.svg \
                share/knotifications6/krunner-remindme.notifyrc \
                share/dbus-1/services/io.github.dcog989.remindme.service; do
        [ -e "$prefix/$file" ] || missing "$file"
    done
    [ -n "$(find "$prefix" -type f -name krunner-remindme -perm -u+x -print -quit)" ] || missing "an executable krunner-remindme"
    [ -n "$(find "$prefix" -type f -name 'krunner_remindme.mo' -print -quit)" ] || missing "a compiled catalogue"

#----------------------------------------------------------------------
# Lint, format check, tests and build.
check-release: lint format-check test

#----------------------------------------------------------------------
# Remove build trees and packaging output.
clean:
    cmake -E rm -rf build dist

#----------------------------------------------------------------------
# Verify a commit message file, as the commit-msg hook passes it.
commit-check file *args:
    cog verify --file {{ file }} {{ args }}

#----------------------------------------------------------------------
# Verify commit messages in a range (`just commits origin/main..HEAD`).
commits range="origin/main..HEAD":
    cog check {{ range }}

#----------------------------------------------------------------------
# Report which tools the recipes need are missing.
doctor:
    #!/usr/bin/env bash
    set -uo pipefail
    missing=0
    for tool in actionlint clang-format clang-tidy cmake cog gh gitleaks just \
                lefthook ninja podman shellcheck shfmt typos yamllint zizmor taplo yamlfmt; do
        if command -v "$tool" >/dev/null 2>&1; then
            printf 'ok      %s\n' "$tool"
        else
            printf 'MISSING %s\n' "$tool"
            missing=1
        fi
    done
    exit "$missing"

#----------------------------------------------------------------------
# Format C++ sources and shell scripts in place.
format: format-config
    #!/usr/bin/env bash
    set -uo pipefail
    cpp=$(git ls-files '*.c' '*.cc' '*.cpp' '*.cxx' '*.h' '*.hpp' '*.hxx' | while read -r f; do [ -e "$f" ] && printf '%s\n' "$f"; done)
    sh=$(git ls-files '*.sh' '*.bash' | while read -r f; do [ -e "$f" ] && printf '%s\n' "$f"; done)
    if command -v clang-format >/dev/null 2>&1 && [ -n "$cpp" ]; then
        clang-format -i $cpp
    fi
    if command -v shfmt >/dev/null 2>&1 && [ -n "$sh" ]; then
        shfmt -w $sh
    fi

#----------------------------------------------------------------------
# Fail if C++ or shell sources are not formatted.
format-check: format-config-check
    #!/usr/bin/env bash
    set -uo pipefail
    status=0
    cpp=$(git ls-files '*.c' '*.cc' '*.cpp' '*.cxx' '*.h' '*.hpp' '*.hxx' | while read -r f; do [ -e "$f" ] && printf '%s\n' "$f"; done)
    sh=$(git ls-files '*.sh' '*.bash' | while read -r f; do [ -e "$f" ] && printf '%s\n' "$f"; done)
    if [ -n "$cpp" ]; then
        if command -v clang-format >/dev/null 2>&1; then
            clang-format --dry-run --Werror $cpp || status=1
        else
            echo "clang-format not installed; skipping" >&2
        fi
    fi
    if [ -n "$sh" ]; then
        if command -v shfmt >/dev/null 2>&1; then
            shfmt -d $sh || status=1
        else
            echo "shfmt not installed; skipping" >&2
        fi
    fi
    exit "$status"

#----------------------------------------------------------------------
# clang-format over a file list, as the pre-commit hook passes it.
format-clang-staged *files:
    clang-format -i {{ files }}

#----------------------------------------------------------------------
# shfmt over a file list, as the pre-commit hook passes it.
format-shfmt-staged *files:
    shfmt -w {{ files }}

#----------------------------------------------------------------------
# Configure the CMake build tree (presets: user, release, system, asan).
init preset="user":
    cmake --preset {{ preset }}

#----------------------------------------------------------------------
# Build and install a preset.
install preset="user": (build preset)
    cmake --install build/{{ preset }}
    # The build manifest is the only record of what to remove, and `just clean` deletes build/.
    install -Dm644 build/{{ preset }}/install_manifest.txt \
        "${XDG_DATA_HOME:-$HOME/.local/share}/krunner-remindme/install_manifest.txt"

#----------------------------------------------------------------------
# Run every available linter; missing tools and not-yet-added configs are skipped.
lint:
    #!/usr/bin/env bash
    set -uo pipefail
    status=0
    have() { command -v "$1" >/dev/null 2>&1; }
    step() { printf '==> %s\n' "$*"; "$@" || status=1; }
    skip() { printf -- '--- skip: %s\n' "$*"; }

    if have typos; then step typos .; else skip "typos"; fi

    sh=$(git ls-files '*.sh' '*.bash' | while read -r f; do [ -e "$f" ] && printf '%s\n' "$f"; done)
    # -x follows sourced files; -P SCRIPTDIR resolves their `# shellcheck source=` directive
    # relative to the script, not the CWD (otherwise install/uninstall trip SC1091).
    if have shellcheck && [ -n "$sh" ]; then step shellcheck -x -P SCRIPTDIR $sh; else skip "shellcheck"; fi

    if have yamllint; then step yamllint .; else skip "yamllint"; fi

    exit "$status"

#----------------------------------------------------------------------
# gitleaks over the staged index, as the pre-commit hook passes it.
lint-gitleaks-staged:
    gitleaks protect --staged --no-banner

#----------------------------------------------------------------------
# shellcheck over a file list, as the pre-commit hook passes it.
lint-shellcheck-staged *files:
    shellcheck -x -P SCRIPTDIR {{ files }}

#----------------------------------------------------------------------
# typos over a file list, as the pre-commit hook passes it (--force-exclude keeps the _typos.toml exclusions).
lint-typos-staged *files:
    typos --force-exclude {{ files }}

#----------------------------------------------------------------------
# yamllint over a file list, as the pre-commit hook passes it.
lint-yamllint-staged *files:
    yamllint {{ files }}

#----------------------------------------------------------------------
# Build the KDE Store payload (prebuilt binary per architecture, in a container).
package:
    bash packaging/package.sh

#----------------------------------------------------------------------
# Extract translatable strings into po/krunner_remindme.pot.
pot:
    #!/usr/bin/env bash
    set -euo pipefail
    XGETTEXT="${XGETTEXT:-xgettext}" podir=po bash po/Messages.sh

#----------------------------------------------------------------------
# Bump, commit, tag and push the version from conventional commits.
release:
    cog bump --auto

#----------------------------------------------------------------------
# Build, install and restart KRunner with the local runner.
reload preset="user": (install preset)
    bash packaging/restart-krunner.sh

#----------------------------------------------------------------------
# Test a built preset.
test preset="user": (build preset)
    ctest --preset {{ preset }}

#----------------------------------------------------------------------
# Run clang-tidy over project sources.
tidy preset="user" *args:
    #!/usr/bin/env bash
    set -euo pipefail
    just build {{ preset }}
    # Qt passes -mno-direct-extern-access to GCC; clang-tidy's clang rejects it, so strip it.
    # Skip the *_autogen TUs: their generated moc code trips checks that do not apply to our source.
    # Warnings are errors so the CI step is not a no-op when a diagnostic lands.
    run-clang-tidy -p build/{{ preset }} \
        -removed-arg=-mno-direct-extern-access \
        -warnings-as-errors='*' \
        '^(?!.*(_autogen|mocs_compilation)).*\.(cpp|cc|cxx)$' \
        {{ args }}

#----------------------------------------------------------------------
# Print the project version from its single source, project() in CMakeLists.txt.
version:
    sed -n 's/^project(remindme VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt

#----------------------------------------------------------------------
# Lint workflows with actionlint and zizmor (auditor persona); missing tools are skipped, as in
# `lint`, so the default check does not fail on a machine without them.
workflows:
    #!/usr/bin/env bash
    set -uo pipefail
    status=0
    have() { command -v "$1" >/dev/null 2>&1; }
    step() { printf '==> %s\n' "$*"; "$@" || status=1; }
    skip() { printf -- '--- skip: %s\n' "$*"; }

    if have actionlint; then step actionlint; else skip "actionlint"; fi
    if have zizmor; then step zizmor --offline --persona=auditor .github/workflows; else skip "zizmor"; fi

    exit "$status"
