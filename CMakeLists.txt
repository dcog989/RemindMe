cmake_minimum_required(VERSION 3.29)

project(remindme VERSION 0.5.0 LANGUAGES CXX)

# Single source of truth for the application id. It is also the D-Bus service KRunner
# auto-activates, the icon the theme lookup finds and the app id KWin matches the alarm window
# against, so the generated service file, both .desktop files, the notification config and the C++
# compile definition all derive from it.
set(REMINDME_APP_ID "io.github.dcog989.remindme")
set(REMINDME_DBUS_SERVICE_NAME "${REMINDME_APP_ID}")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(ECM 6.9 REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(ECMGenerateDBusServiceFile)
include(ECMAddTests)
include(CheckCXXCompilerFlag)
include(CheckPIESupported)
include(FeatureSummary)

find_package(Qt6 6.9 REQUIRED COMPONENTS Core DBus Widgets)
find_package(KF6 6.9 REQUIRED COMPONENTS CoreAddons I18n Notifications Config WidgetsAddons)

# Without this, POSITION_INDEPENDENT_CODE adds -fPIE but not -pie to the link line, and a non-PIE
# binary links copy relocations against Qt's protected data symbols, which the loader rejects
# (GNU_PROPERTY_1_NEEDED_INDIRECT_EXTERN_ACCESS) when it was built against another distribution's
# Qt than the one it runs with.
check_pie_supported()

# Compile every po/<lang>/*.po to .mo and install it under KDE_INSTALL_LOCALEDIR; dropping a
# catalogue into po/ is enough to enable a locale. Only the asan preset skips this
# (KF_SKIP_PO_PROCESSING): it never installs, while `just install` does.
ki18n_install(po)

# The runner metadata is generated from the CMake variables so they cannot drift.
set(REMINDME_DESKTOP_FILE ${CMAKE_CURRENT_BINARY_DIR}/plasma-runner-remindme.desktop)
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/data/plasma-runner-remindme.desktop
    ${REMINDME_DESKTOP_FILE}
    @ONLY
)

# The application entry KWin matches the alarm window against: the window's Qt app id is
# "krunner-remindme" (see setDesktopFileName in src/engine/main.cpp), so the entry is named after
# it. Without it the window and its task manager entry fall back to a generic name and icon.
set(REMINDME_LIBEXEC_DIR ${KDE_INSTALL_FULL_LIBEXECDIR_KF})
set(REMINDME_APP_DESKTOP_FILE ${CMAKE_CURRENT_BINARY_DIR}/krunner-remindme.desktop)
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/data/krunner-remindme.desktop
    ${REMINDME_APP_DESKTOP_FILE}
    @ONLY
)

# The notification config names the same icon; generate it too, so a rename cannot point the alarm
# and autostart events at an icon nothing installs.
set(REMINDME_NOTIFYRC_FILE ${CMAKE_CURRENT_BINARY_DIR}/krunner-remindme.notifyrc)
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/data/krunner-remindme.notifyrc
    ${REMINDME_NOTIFYRC_FILE}
    @ONLY
)

# Source groups shared by the executable and the tests, so a new engine file is listed once.
set(REMINDME_ENGINE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src/engine)
set(REMINDME_RUNNER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src/runner)
# Both deadline schedulers are always built: the factory falls back to the QTimer one when
# timerfd cannot be created.
set(REMINDME_SCHEDULER_SOURCES
    ${REMINDME_ENGINE_DIR}/deadlinescheduler.cpp
    ${REMINDME_ENGINE_DIR}/timerfddeadlinescheduler.cpp
    ${REMINDME_ENGINE_DIR}/qtimerdeadlinescheduler.cpp
)
set(REMINDME_CORE_SOURCES
    ${REMINDME_SCHEDULER_SOURCES}
    ${REMINDME_ENGINE_DIR}/remindmeengine.cpp
    ${REMINDME_ENGINE_DIR}/remindmetime.cpp
)
set(REMINDME_UI_SOURCES
    ${REMINDME_ENGINE_DIR}/remindmealarmdialog.cpp
    ${REMINDME_ENGINE_DIR}/remindmealarmnotification.cpp
    ${REMINDME_ENGINE_DIR}/remindmealarmpresenter.cpp
    ${REMINDME_ENGINE_DIR}/remindmereminderlistdialog.cpp
)
set(REMINDME_ENGINE_SOURCES
    ${REMINDME_CORE_SOURCES}
    ${REMINDME_UI_SOURCES}
    ${REMINDME_ENGINE_DIR}/remindmeautostart.cpp
    ${REMINDME_ENGINE_DIR}/remindmetrayicon.cpp
    ${REMINDME_RUNNER_DIR}/remindmeadaptor.cpp
)

add_subdirectory(src)

if(BUILD_TESTING)
    # Tests only; the installed runner does not link them.
    # Qt6::Test for the unit tests; KF6::Runner for AbstractRunnerTest/RunnerManager.
    find_package(Qt6 6.9 REQUIRED COMPONENTS Test)
    find_package(KF6 6.9 REQUIRED COMPONENTS Runner)
    add_subdirectory(autotests)
endif()

feature_summary(WHAT ALL)
