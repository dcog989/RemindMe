# Changelog

Version history of notable project changes, using [conventional commits](https://www.conventionalcommits.org/):

- - -
## v0.6.0 - 2026-12-13
#### Features
- (**i18n**) add translation drafts for 12 locales - (53404b3) - dcog989
- (**time**) accept durations up to 999 days and drop hours from ten days - (7dba615) - dcog989
- (**ui**) badge timer rows and mark cancel with the action's X - (dc0a2cd) - dcog989
- (**ui**) show a live countdown in the tray tooltip and timer overview - (7186e0f) - dcog989
#### Bug Fixes
- (**alarm**) drop the shared width floor so a short message opens narrow - (fe613f1) - dcog989
- (**alarm**) track open alarm windows by their base widget type - (d8636a7) - dcog989
- (**alarm**) drop the width floor from a message-less alarm - (ec46a75) - dcog989
- (**alarm**) keep the headless alarm releasable and explain failed saves - (b7d8bad) - dcog989
- (**alarm**) keep the window open when a save fails - (7cbb915) - dcog989
- (**autostart**) report an unwritable entry and refresh a stale name - (7dfd80b) - dcog989
- (**build**) install KF6 WidgetsAddons where the code is built - (70cd339) - dcog989
- (**ci**) install the format tools, pin actionlint and gate releases on the checks - (438544a) - dcog989
- (**i18n**) translate the autostart failure notification - (3ab95ad) - dcog989
- (**kns**) report a failed helper start and replace it atomically - (19dd5fc) - dcog989
- (**lifecycle**) refuse to start without a writable state directory - (042ec57) - dcog989
- (**list**) put the timer due next at the top of the overview - (2ecfb1c) - dcog989
- (**list**) keep the open overview in step with the engine's timers - (64f7b09) - dcog989
- (**overview**) give rows equal divider spacing, flush the scroll bar and raise the height cap - (2294bae) - dcog989
- (**packaging**) check the payload against the installer config - (9935dca) - dcog989
- (**packaging**) keep the install manifest out of the build tree - (f1acee4) - dcog989
- (**packaging**) drop the grep -q pipe race in the store launcher - (a909d0c) - dcog989
- (**runner**) split the cancel command on any whitespace - (ce46653) - dcog989
- (**runner**) show plain-text matches unescaped - (2c7c76a) - dcog989
- (**taplo**) match excludes in nested directories - (3356e33) - dcog989
- (**time**) land the countdown tick on the wording change - (fc77d90) - dcog989
- (**time**) cap the reminder message length - (937683f) - dcog989
- (**tray**) word the tooltip as "Next reminder due <time>" - (dd64635) - dcog989
- resolve clang-tidy findings in reminder list and engine test - (25c70cb) - dcog989
#### Documentation
- (**readme**) keep the archive folder and document the store cleanup - (d8e72f3) - dcog989
- readme refined - (08640eb) - dcog989
- bring AGENTS.md and README.md in line with the tree - (1becd49) - dcog989
#### Tests
- (**alarm**) cover the overdue notice and the shipped alarm event - (c94e626) - dcog989
- (**autostart**) pin the dollar and backtick Exec escapes - (3d9bfc3) - dcog989
- (**engine**) guard the overview's soonest-first order - (956961c) - dcog989
- (**engine**) guard the rollback paths and the expiry save order - (7d216b9) - dcog989
- (**integration**) prove the second starter takes no state lock - (d761bf8) - dcog989
- (**presenter**) cover failed saves and the overview cancel path - (c9c4660) - dcog989
- (**scheduler**) guard the fallback wall-clock sweep - (28f4d99) - dcog989
- (**tray**) assert the tooltip follows the countdown tick - (3b2fdde) - dcog989
#### Build system
- (**ci**) install into a temporary prefix to prove the layout - (61dda97) - dcog989
- (**just**) skip workflow linters that are not installed - (6ff8c5b) - dcog989
- (**presets**) override a cached po skip in the user preset - (78895a7) - dcog989
- (**presets**) install translations in the user preset - (16d0c38) - dcog989
- derive the app id from one CMake variable - (fa5b653) - dcog989
- read the project version through one recipe - (83ee720) - dcog989
#### Continuous Integration
- (**release**) extract notes from the committed CHANGELOG - (2c21023) - dcog989
- disable setup-go module cache - (72a8c44) - dcog989
- align workflows, hooks and justfile with the scaffold convention - (46eb196) - dcog989
#### Refactoring
- (**ui**) put both windows on the shared styling and KDE widgets - (bc3c8d7) - dcog989

- - -

## v0.5.0 - 2026-11-19
#### Features
- (**list**) drop snooze controls from the active-timers window - (7980eb4) - dcog989
- (**runner**) make a bare trigger word open the active timers window - (aace731) - dcog989
- (**tray**) show a tray icon while reminders wait - (9ba89c4) - dcog989
#### Bug Fixes
- (**alarm**) size the expiry window to its content width - (8a7024f) - dcog989
- (**alarm**) stack alarm description above the snooze and dismiss row - (7aa4daa) - dcog989
- (**alarm**) cap long message windows and escape reminder text - (0bbf8a8) - dcog989
- (**alarm**) close cancelled alarms and bound the overview width - (5a14e0e) - dcog989
- (**alarm**) size timer-finished window to content and match overview layout - (74554ae) - dcog989
- (**alarm**) show every waiting timer in one reminder window - (e242d41) - dcog989
- (**alarm**) open the dialog at KWin's minimum window height - (df39709) - dcog989
- (**autostart**) harden the session entry - (70a3a69) - dcog989
- (**build**) check shell formatting and call just from hooks - (f8f3e63) - dcog989
- (**data**) use one product name in the runner metadata and notifications - (3e69a0c) - dcog989
- (**deadlines**) fall back when the timerfd cannot be armed - (4b9e16c) - dcog989
- (**docs**) drop stale sources before reinstalling from the archive - (d84e014) - dcog989
- (**engine**) fail a change that could not be persisted - (b120619) - dcog989
- (**engine**) sync the timer state file before committing it - (502f72c) - dcog989
- (**engine**) keep the instance lock for the whole helper run - (ca98b08) - dcog989
- (**engine**) take an instance lock before loading timer state - (bc75e2f) - dcog989
- (**engine**) expose pending alarms and keep one entry per id on load - (26fc84b) - dcog989
- (**engine**) keep fired alarms cancellable and state recoverable - (5aca5ad) - dcog989
- (**overview**) centre the empty-state text in the active timers window - (f559bda) - dcog989
- (**packaging**) drop the racy reset-failed before restarting plasma-krunner - (43057b8) - dcog989
- (**packaging**) quote the KNS Exec like the autostart entry - (aaeced9) - dcog989
- (**packaging**) ship the license and check the store payload - (64e24b1) - dcog989
- (**packaging**) restart KRunner through one script and drop the dead build script - (fd135db) - dcog989
- (**parser**) read locale-grouped numbers as whole minutes - (86d040f) - dcog989
- (**runner**) list ringing alarms and harden match-id dispatch - (05cd87f) - dcog989
- (**runner**) respect the timer cap and preview the engine clock - (9c73f51) - dcog989
- (**startup**) register the D-Bus object before owning the service name - (49ff653) - dcog989
- (**ui**) free closed headless alarm notifications - (8936e08) - dcog989
- (**ui**) render message tooltips as rich text - (21e68e8) - dcog989
#### Documentation
- (**readme**) describe what the release recipe does - (b6cac68) - dcog989
- readme refined, new screenshots - (1e6bdab) - dcog989
- readme refiend - (63a7259) - dcog989
- correct versions, snooze wording and the packaging map - (a61622f) - dcog989
- correct the install, upgrade and uninstall steps - (5f5b799) - dcog989
- correct the reminder overview row description - (b2d5296) - dcog989
- document store uninstall and the prebuilt binary requirement - (2abf1d3) - dcog989
#### Tests
- (**runner**) cover the idle exit and remove test-order dependency - (6dddbe6) - dcog989
- (**runner**) sandbox autostart and assert expiry presentation - (92cdc98) - dcog989
- (**runner**) guard create-row actions and trigger-word sync - (d340a8c) - dcog989
- (**scheduler**) guard the engine re-arm and timerfd disarm - (2c07409) - dcog989
- (**tray**) cover tray visibility and tooltip - (642e6e3) - dcog989
- close the remaining coverage gaps - (e7f15c6) - dcog989
- share the deterministic deadline scheduler - (1a5123d) - dcog989
#### Build
- list the engine sources once - (1c7643b) - dcog989
#### CI
- run clang-tidy and fail on its warnings - (391f81e) - dcog989
- build and test the asan preset - (d70aa86) - dcog989
- install just and pin one container image - (d643cbc) - dcog989

- - -

## v0.4.0 - 2026-10-18
#### Features
- (**alarm**) let the user pick the snooze length - (4181fb6) - dcog989
#### Bug Fixes
- (**build**) kill the remindme helper from any install prefix in `just reload` - (39c302a) - dcog989
#### Documentation
- agents.md refined - (43c3b66) - dcog989

- - -

## v0.3.1 - 2026-10-16
#### Bug Fixes
- (**build**) avoid copy relocations against Qt's protected data symbols - (83a55bd) - dcog989
- (**build**) build the payload binary as position independent - (170c6a1) - dcog989
- (**build**) link krunner-remindme as position independent - (3e584ba) - dcog989
#### Documentation
- (**readme**) add install steps for the downloaded archive - (0977bb3) - dcog989
#### Build
- (**packaging**) default the store payload to x86_64 - (ab324ee) - dcog989

- - -

## v0.3.0 - 2026-10-16
#### Features
- (**packaging**) ship a prebuilt binary in the store payload - (0fc4521) - dcog989

- - -

## v0.2.11 - 2026-10-16
#### CI
- retry the pacman transaction when archive.archlinux.org stalls - (b83990b) - dcog989

- - -

## v0.2.10 - 2026-10-16
#### Bug Fixes
- (**lint**) resolve shellcheck's source= directive next to the script - (b95cd31) - dcog989

- - -

## v0.2.9 - 2026-10-16
#### Bug Fixes
- (**alarm**) acknowledge an expiry alarm when its window is closed - (2f076fe) - dcog989
- (**engine**) keep every corrupt-state backup instead of one slot - (f434ef8) - dcog989
- (**engine**) drop alarm dialog hash entry when its window is destroyed - (56779b6) - dcog989
- (**engine**) write the timer state file owner-only - (cc4e617) - dcog989
- (**engine**) show the plugin's own icon in the alarm window, task manager and notifications - (cec62f3) - dcog989
- (**engine**) give the alarm window its app icon and task manager entry - (8c4b71b) - dcog989
- (**engine**) show only one alarm window per timer - (6325dd7) - dcog989
- (**engine**) keep timers firing when timerfd creation fails - (5375c4c) - dcog989
- (**logo**) tweak logo colors - (a49eec7) - dcog989
- (**packaging**) correct the uninstall comment and drop the dead sort - (9971f9f) - dcog989
- (**packaging**) run the installed helper, not the build-tree copy - (2491795) - dcog989
- (**packaging**) remove the autostart entry on uninstall - (03baf2e) - dcog989
- (**packaging**) serialise the first-activation build with a lock - (a184eb2) - dcog989
- (**packaging**) restart KRunner through its user service - (7891c46) - dcog989
- (**packaging**) detach the KRunner restart and share option parsing - (222d5b2) - dcog989
- (**packaging**) stop uninstall from word-splitting install paths - (8981e8a) - dcog989
- (**reload**) restart plasma-krunner.service instead of launching a second krunner - (abbc730) - dcog989
- (**runner**) use the plugin's own icon for KRunner matches - (1d22133) - dcog989
- (**runner**) clear the single-use activation token after showing - (22b0789) - dcog989
#### Performance
- (**engine**) write the timer state file compact instead of indented - (562d029) - dcog989
#### Documentation
- add restart-krunner.sh to the packaging list in AGENTS.md - (ba3d1fb) - dcog989
- agents.md tidy - (684f4c9) - dcog989
- add 'just clean' to readme - (a5c84f1) - dcog989
- correct cancel-by-message case sensitivity in README - (5bd2456) - dcog989
- agents.md refined - (474c883) - dcog989
- add screenshots - (811090d) - dcog989
#### Tests
- (**alarm**) cover the presenter's idle-state counting - (bc1735d) - dcog989
- (**engine**) cover the timerfd past-deadline path - (046389a) - dcog989
#### CI
- run the justfile's lint recipe instead of re-listing the linters - (a023c84) - dcog989
#### Refactoring
- (**engine**) drop the always-lost timerCountChanged emit from loadFromDisk - (be78366) - dcog989
- (**engine**) match both timer maps through one helper - (71e2201) - dcog989
- (**engine**) build the alarm dialog message label once - (ddf2102) - dcog989
- (**runner**) build the missing-id cancel match once - (8ee180b) - dcog989
- (**time**) share one deadline formatter between list and alarm window - (9599f9f) - dcog989

- - -

## v0.2.8 - 2026-10-07
#### Bug Fixes
- (**engine**) guard the looping alarm notification with a QPointer - (f3be7f8) - dcog989
- (**engine**) write a spec-compliant Exec and refresh stale autostart paths - (151b993) - dcog989
- (**engine**) claim the D-Bus name before any startup side effects - (9f75cd5) - dcog989
- (**engine**) validate colon and fractional durations - (45ba415) - dcog989
- (**engine**) label the reminder action and show its due time - (267ffc5) - dcog989
- (**engine**) persist fired alarms so they survive a restart - (aa2e6cd) - dcog989
- (**engine**) report persistence failures and preserve corrupt state - (cec39ab) - dcog989
- (**engine**) keep process alive while a headless alarm sound is pending - (594f6ad) - dcog989
- (**engine**) guard autostart early-return with QFile::exists - (ff7051c) - dcog989
- (**engine**) include <utility> for std::as_const - (a18db68) - dcog989
- (**engine**) decide timerfd use before moving the clock argument - (fb71ef8) - dcog989
- (**justfile**) build before restarting KRunner and detach the relaunch - (5b18888) - dcog989
- (**justfile**) stop reload's pkill from matching its own recipe shell - (5ca78eb) - dcog989
- (**release**) build the store payload before pushing the tag - (363f267) - dcog989
- (**runner**) make cancel-by-message match, validate, and honor "#" - (13b094a) - dcog989
- (**runner**) parse cancel ids through the locale - (b50203f) - dcog989
- (**runner**) show usage hints under the trigger alias the user typed - (8348568) - dcog989
- (**runner**) use KRunner activation token to focus the reminder window - (3c85fb1) - dcog989
- (**time**) detect fractional durations with the locale decimal separator - (028c2dc) - dcog989
- clear the activation token and tighten two small leaks - (f4d3843) - dcog989
#### Performance
- (**autostart**) skip rewriting entry when state is unchanged - (52ae893) - dcog989
- (**engine**) run the fallback sweep only while timers exist - (c3bf81a) - dcog989
#### Documentation
- correct README and AGENTS details against the codebase - (1fafa2f) - dcog989
- refined - (6189944) - dcog989
- drop references to the removed plasma-workspace extraction source - (0809d3e) - dcog989
#### Build
- (**i18n**) wire up translation extraction and installation - (26503d1) - dcog989
- (**presets**) add workflow and test presets for every preset - (6f5f5ff) - dcog989
- (**release**) use the cog changelog section as the release notes - (c06f4cb) - dcog989
#### CI
- drop the unused ccache install - (2d157e3) - dcog989
- pin the Arch image and package snapshot - (ab8be93) - dcog989
#### Refactoring
- (**alarm**) replace the expired bool with an AlarmKind enum - (11fd22a) - dcog989
- (**alarm**) add shared makeAlarmNotification factory - (d82b683) - dcog989
- (**alarm-dialog**) derive the snooze label from snoozeDurationMs - (e1b9e48) - dcog989
- (**alarm-dialog**) extract overdueText() and AlarmSound - (bb9c478) - dcog989
- (**build**) define the D-Bus service name once - (e2674b6) - dcog989
- (**engine**) use toInteger() and a side-effect-free number parse - (a73360d) - dcog989
- (**engine**) make list() const - (6e87a26) - dcog989
- (**engine**) return std::optional from create instead of a sentinel id - (8d24880) - dcog989
- (**engine**) merge rearmExpiredTimer into snooze() - (478cff1) - dcog989
- (**engine**) use camelCase for the engine API - (01a5bae) - dcog989
- (**engine**) use a stack RemindmeAutostart and drop the default destructor - (fc8e6f5) - dcog989
- (**engine**) compile the QTimer scheduler only for tests - (0aed602) - dcog989
- (**engine**) drop non-Linux timerfd guards - (5c15561) - dcog989
- (**engine**) add shared parseLocaleInt helper - (9e3e72e) - dcog989
- (**engine**) move TimerInfo and dialog constants out of the engine - (589b5db) - dcog989
- (**engine**) extract AlarmPresenter from main() - (3921944) - dcog989
- (**engine**) extract DeadlineScheduler from RemindmeEngine - (1638c72) - dcog989
- (**engine**) add isEmpty()/contains() to skip List() copies - (c69a458) - dcog989
- (**engine**) key timers by id in a QMap for deterministic expiry - (47d9a9a) - dcog989
- (**engine**) drop unused Q_SLOTS on the domain API - (8d0c537) - dcog989
- (**engine**) reuse tryQuit in the idle-activation fallback - (142d296) - dcog989
- (**runner**) merge identical cancel prefix branches - (6a184f6) - dcog989
- (**runner**) name the "cancel " prefix constant - (711731e) - dcog989
- (**runner**) name match relevance literals - (cd33daf) - dcog989
- (**runner**) replace startsWith/mid pairs with stripPrefix helper - (f9fee5a) - dcog989
- (**runner**) name match-id prefixes and cross-reference trigger words - (79241a1) - dcog989
- (**runner**) centralize match construction in a makeMatch factory - (889c459) - dcog989

- - -

## v0.2.7 - 2026-09-22
#### CI
- (**release**) autostash before the pre-bump pull - (13da70a) - dcog989
- (**release**) sync main before bumping - (8ba42d5) - dcog989

- - -

## v0.2.5 - 2026-09-22
#### CI
- (**editorconfig**) disable indentation check and exclude generated files - (c5f5810) - dcog989

- - -

## v0.2.4 - 2026-09-22

- - -

## v0.2.3 - 2026-09-22
#### CI
- fix shellcheck findings in launcher and Messages.sh - (b7dd96d) - dcog989

- - -

## v0.2.2 - 2026-09-22
#### CI
- install git in build job and skip generated changelog in typos - (5a43de8) - dcog989

- - -

## v0.2.1 - 2026-09-22
#### CI
- mark workspace as a safe git directory in containers - (1306e92) - dcog989
- bump actions/checkout to v5 for Node 24 - (4e7758e) - dcog989

- - -

## v0.2.0 - 2026-09-22
#### Build
- (**release**) publish from cog post_bump_hooks + dependabot - (836056f) - dcog989

- - -

## v0.1.0 - 2026-09-22
#### Features
- (**packaging**) install via KRunner's Get New Plugins - (67c4300) - dcog989
- <span style="background-color: #d73a49; color: white; padding: 2px 6px; border-radius: 3px; font-weight: bold; font-size: 0.85em;">BREAKING</span>run remindme as a single DBus runner process - (592294e) - dcog989
#### Bug Fixes
- (**runner**) disambiguate cancel match-id prefixes - (29d9ba4) - dcog989
#### Documentation
- readme refined - (33f3ce9) - dcog989
- readme + agents refined - (d564b75) - dcog989
#### Build
- (**version**) derive runner metadata version from project() - (e07973d) - dcog989
#### Refactoring
- (**engine**) name idle-quit fallback timeout constant - (a63b1e6) - dcog989
- (**runner**) drop redundant quint64 cast in addCreateMatch - (b86f262) - dcog989

- - -

Changelog generated by [cocogitto](https://github.com/cocogitto/cocogitto).
