#! /usr/bin/env bash
#
# Extracts translatable strings. KDE's build system defines $XGETTEXT and $podir; standalone runs
# fall back to plain xgettext, so the KDE keyword names are passed explicitly. The .desktop and
# .notifyrc files stay English: their installed copies carry no Key[lang] entries, so extracting
# their Name/Comment keys would only add catalogue entries nothing can display.
# shellcheck disable=SC2154
$XGETTEXT --from-code=UTF-8 --force-po --keyword=i18n --keyword=i18np:1,2 "$(dirname "$0")"/../src/engine/*.cpp "$(dirname "$0")"/../src/runner/*.cpp -o "$podir/krunner_remindme.pot"
