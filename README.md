# RemindMe

A timer plugin for KDE Plasma 6: create timers from KRunner with optional message. Tray icon shows active timers. List, snooze, and cancel timers from KRunner.

![screenshot 1](assets/screen-1.webp)
![screenshot 2](assets/screen-2.webp)
![screenshot 3](assets/screen-3.webp)
![screenshot 4](assets/screen-4.webp)
![screenshot 5](assets/screen-5.webp)
![screenshot 6](assets/screen-6.webp)

## Install

From the KDE Store, inside KRunner:

1. Open *System Settings → Search → Plasma Search*.
2. Click *Get New Plugins…*.
3. Search for *RemindMe* and click *Install*.
4. Restart KRunner: `pkill -f '[k]runner-remindme'; systemctl --user restart plasma-krunner.service`.

> [!NOTE]
> Optionally, make RemindMe a favorite and move it above others via *System Settings → Search → Plasma Search*.

### From the release archive

```sh
mkdir -p ~/.local/share/krunner-sources
tar xzf remindme-<version>.tar.gz -C ~/.local/share/krunner-sources
krunner-plugininstaller install ~/.local/share/krunner-sources/remindme-<version>
pkill -f '[k]runner-remindme'; systemctl --user restart plasma-krunner.service
```

Don't delete the folder after installing. KRunner starts RemindMe from it.

### Uninstall

Uninstall the plugin from *Get New Plugins…*, then restart KRunner. Timers are stored separately: they stay in `~/.local/share/krunner-remindme`, delete that directory to start empty.

---

## Usage

Trigger words: `remindme` or `rme`.

| Action                | Query                 |
| --------------------- | --------------------- |
| Create timer          | `rme 5`, `rme 3h msg` |
| List active timers    | `rme`, `rme list`     |
| Cancel by id          | `rme cancel 3`        |
| Cancel by message     | `rme cancel meeting`  |
| List timers to cancel | `rme cancel`          |

A ringing alarm can be listed by `rme list` and `rme cancel`.

Snooze the alarm for 1 minute default or increase with spinner.

Active alarms can be viewed from the tray icon, either click to open *Active timers* window or hover for tooltip.

| Input          | Meaning                             |
| -------------- | ----------------------------------- |
| `rme 5`        | 5 minutes                           |
| `rme 5.5`      | 5 minutes 30 seconds                |
| `rme .5`       | 0.5 minutes = 30 seconds            |
| `rme 0:20`     | 20 seconds                          |
| `rme 20s`      | 20 seconds                          |
| `rme 4h`       | 4 hours                             |
| `rme 5:30`     | 5 minutes 30 seconds                |
| `rme 4:15:30`  | 4 hours 15 minutes 30 seconds       |
| `rme 8 pasta!` | 8 minutes with the message `pasta!` |

---

## Development

Requirements: C++20 compiler, CMake 3.29+, Qt 6.9+, KDE Frameworks 6.9+, Extra CMake Modules 6.9+, `gettext` and `just`. Tests also need Qt `Test`. `just package` needs podman or docker; `just release` needs `cog`.

```sh
just                      # Verify the repo: lint, format check, tests, build and workflow lint.
just check-release        # lint, format check, tests and build; CI adds ASan, Release, clang-tidy.
just test asan            # AddressSanitizer suite.
just format               # Format C++ sources and shell scripts in place.
just install              # build and install the user preset.
just package              # build the KDE Store payload.
just release              # bump, tag and push; CI builds and publishes the release.
just reload               # build, install and restart KRunner with the local runner.
```

Uninstall: `./packaging/uninstall.sh`

---

## License

[GPL-3.0-or-later](LICENSE).
