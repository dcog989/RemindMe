# Agent Directives

## Project Specifics

- Name: RemindMe
- Description: A third-party (user) KRunner plugin for KDE Plasma 6. Adds a timer function: type a trigger word followed by a duration (and optional message) to start a countdown; when time is up, a dedicated alarm window pops up with Snooze (default +1 min) and Dismiss. Active timers can be listed and cancelled from KRunner, and they survive KRunner restarts.
- Goal: a **standalone, third-party user plugin** distributed through the [KDE Store](https://store.kde.org/) and installable via KRunner's **Get New Plugins** flow; not part of KDE Plasma.
- Status: migration from the in-tree plasma-workspace plugin is complete; the extraction source has been removed. One `krunner-remindme` process is the engine, the KRunner DBus2 runner and the alarm window.
- Tech: C++20, Qt 6.9+, KDE Frameworks 6.9+, CMake 3.29+, Extra CMake Modules (ECM)
- License: **GPL-3.0-or-later**, declared in a single `LICENSE` file at the repo root.

### Environment

- fish is the shell: user-facing commands must be fish-compatible.
- `bun` for JS/TS; `yay` (not paru) for AUR packages.
- `sudo` needs a password: give the exact command for the user to run.

### Tools

- File tools (glob, grep, read, write, edit, shell) are called directly, never as `tools.*` inside `execute`, which exposes only `browser.*`, `opencode.*` and `search()` results.

### File System Access

- Repo root: `/home/bubba/Projects/RemindMe`
- Scratch: `/tmp/*`
- Read-only: `.env*`, `.git/`, `.docs/`

### Target Layout

```text
remindme/
├── CMakeLists.txt                       # top-level project (ECM, KF6, options, subdirs)
├── krunner-plugininstallerrc            # KRunner "Get New Plugins" install descriptor
├── src/
│   ├── engine/                          # timer engine + alarm + entry point → krunner-remindme
│   │   ├── main.cpp                     # D-Bus service, engine and adaptor wiring
│   │   ├── remindmeengine.{h,cpp}       # timer engine (wall-clock deadlines, persistence)
│   │   ├── timerinfo.h                  # TimerInfo model type (persisted, signalled)
│   │   ├── deadlinescheduler.{h,cpp}    # deadline-wake abstraction + production factory
│   │   ├── timerfddeadlinescheduler.{h,cpp} # timerfd (realtime) scheduler
│   │   ├── qtimerdeadlinescheduler.{h,cpp}  # QTimer + wall-clock sweep (timerfd fallback)
│   │   ├── remindmetime.{h,cpp}         # duration parser
│   │   ├── remindmeui.h                 # shared look: dialog sizes, padding, cancel icon, scroll area
│   │   ├── remindmealarmdialog.{h,cpp}  # Snooze/Dismiss window
│   │   ├── remindmealarmnotification.{h,cpp} # shared alarm KNotification factory
│   │   ├── remindmealarmpresenter.{h,cpp} # dialog/sound presentation + lifetime
│   │   ├── remindmereminderlistdialog.{h,cpp} # overview window listing every waiting timer
│   │   ├── remindmetrayicon.{h,cpp}     # tray icon shown while timers wait
│   │   └── remindmeautostart.{h,cpp}    # session autostart toggling
│   └── runner/                          # org.kde.krunner1 D-Bus runner adaptor
│       ├── remindmeadaptor.{h,cpp}      # Match/Run/Actions/Config/Teardown
│       └── remotematch.h                # D-Bus wire types for the runner protocol
├── data/                                # installed data files
│   ├── io.github.dcog989.remindme.svg   # plugin icon (installed to hicolor)
│   ├── plasma-runner-remindme.desktop   # DBus2 runner metadata
│   ├── krunner-remindme.desktop         # application entry KWin matches the alarm window against
│   └── krunner-remindme.notifyrc
├── assets/                              # README screenshots
├── autotests/                           # ctest: remindmetimetest, remindmeenginetest, remindmeadaptertest, remindmeautostarttest, deadlineschedulertest, remindmealarmpresentertest, remindmetrayicontest, remindmeintegrationtest
├── po/                                  # translation extraction (Messages.sh)
├── packaging/                           # install.sh / uninstall.sh / package.sh / restart-krunner.sh / preset-args.sh
│   └── kns/                             # install launcher for the store package (prebuilt payload)
└── README.md
```

### Workflow

- Task runner: `just` (see `justfile`; `just` lists recipes). Never hand-roll configure/build commands when a recipe exists.
- Verify everything: `just check` (lint, format check, tests, build, workflow lint); it is the default recipe.
- Configure/build/test: `just init`, `just build`, `just test` (each takes a preset). `just check-release` runs lint, format check, tests and build on the `user` preset; CI also runs `just test asan`, `just test release` and `just tidy`.
- Presets live in `CMakePresets.json`: `user` (`~/.local`, Debug), `release`, `system`, `asan`. `CMAKE_EXPORT_COMPILE_COMMANDS` is on.
- Install: `just install` (builds, then `cmake --install build/<preset>`).
- Format: `just format` (clang-format + shfmt); verify with `just format-check`. Don't let a build regenerate the committed `.clang-format`.
- Lint: `just lint`; missing tools are skipped. `just doctor` reports gaps.
- Static analysis: `just tidy` (clang-tidy, config in `.clang-tidy`).
- Git hooks: `lefthook.yml`; install once with `lefthook install`. Pre-commit formats/lints, `commit-msg` runs `cog verify`, pre-push runs `just check`.
- Releases: `cog bump --auto` (`cog.toml`) bumps the `project()` version in `CMakeLists.txt` (the single version source of truth), updates `CHANGELOG.md`, then `post_bump_hooks` push the branch and tag. The Release workflow builds the store payload and publishes the GitHub release; the KDE Store upload stays manual.
- CI: `.github/workflows/checks.yml` holds the checks (Arch container: lint, format, test, build, ASan, Release, clang-tidy); `ci.yml` calls it and adds the workflow lint, `release.yml` calls it too and publishes the payload and the GitHub release on a tag.

### Rules

- Keep one executable: the timer engine, the `org.kde.krunner1` D-Bus runner adaptor and the alarm window live in the same process. Do not reintroduce a compiled KRunner plugin, a client/marshalling layer, a second target or a helper process.
- Tooling is committed at the repo root (`CMakePresets.json`, `justfile` + `format.just`, `lefthook.yml`, `cog.toml`, `.clang-format`, `.clang-tidy`, `.yamllint`, `.yamlfmt`, `.taplo.toml`, `.editorconfig`, `_typos.toml`). Keep it working when targets or file types change; don't add a second task runner or hook manager.
- Commit messages follow Conventional Commits (`cog verify`). Do not bypass hooks (`--no-verify`).
- Follow KRunner/KF6 DBus-runner conventions: `#pragma once`, `QDBusAbstractAdaptor`, `QStringLiteral`, `i18n()`. The runner is a D-Bus service (`io.github.dcog989.remindme`), not a compiled plugin.
- Use ECM install-dir variables (`KDE_INSTALL_*`) rather than hardcoded paths, so user- and system-prefix installs both work.
- Emulate existing test procedures: pure-logic unit tests, and D-Bus runner integration tests via a real subprocess (`krunner_configure_test` + `AbstractRunnerTest` DBus branch). Don't invent new patterns where an existing one fits.
- Run targeted tests, not the full `ctest` suite, on trivial changes.
- Require confirmation for: adding/removing dependencies, and any operation outside the project root.

### Verification

- Do not run test, lint, format or type-check commands unless the user asks; when they do, use the stage recipe (`just test`, `just lint`, `just format-check`), never the tool underneath.

---

## General Guidelines

### Code Changes

Apply these to code; answer other questions normally.

- Smallest complete change: reuse an existing helper the way the code does; else the stdlib or platform; else an installed dependency; else one line; else the minimum new code. No dependency for a few lines.
- Know the blast radius before editing: what it breaks for users (data it would destroy or expose, callers that stop working), and every caller, test, fixture, config and export it touches. Then finish it.
- Keep the codebase's structure: its layers, interfaces and conventions; improve incrementally, no rewrites; split files over 400 lines that mix concerns.
- When sizes tie, pick the option correct on edge cases; a one-liner that needs decoding is not short.
- For non-trivial work, propose the approach and confirm first, architectural changes included.
- No speculative options, flags, wrappers or "for later" code. Deletion beats addition: if the feature need not exist, say so in one line.
- Bug fix: root cause once in the shared code; moved or merged code keeps its validation and error handling.
- Never cut: input validation at trust boundaries, error handling that prevents data loss, security, accessibility, calibration the hardware needs, anything the user asked for.
- Named constants, no magic numbers; explicit types where the language has them; explicit error types, no suppressed exceptions.
- Comment only the non-obvious why; a known limit gets `shortcut: <the limit>, <when to upgrade>`.
- Docs: update existing ones when a public interface changes; create none unless asked.
- No git mutations (commit, push, reset, rebase, amend) unless instructed.
- KDE HIG; APCA over WCAG; international spelling.

### Testing

- Test only logic worth guarding. No tests for trivial changes or what the environment cannot verify (UI layout, click mapping).
- Risky logic (branching, loops, parsers, money, security, permissions) gets one small test or an assert-based self-check.

### Commits

- Print a conventional commit message in a fenced block on completion. Body only when the why is not obvious. The body is one line with no newlines.

### Style

- One idea per sentence and line. Answer first; at most two lines of support.
- Instructions: numbered, one action each, no recap.
- Essential facts only. A question ends with a one-sentence `TL;DR:`.
- No preamble, restating, hedging, disclaimers, self-reference, closing offers, alternatives, or footers.
- State a risk only with a concrete failure mode and trigger.
- Ask when requirements are ambiguous.
