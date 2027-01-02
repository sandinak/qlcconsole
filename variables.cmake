set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

add_definitions(-DUNICODE)

# Nothing Qt deprecated by 6.8 (the oldest Qt built against) compiles: the
# declarations are hidden, so a use of one fails to build rather than
# lingering until a later Qt removes it.
add_definitions(-DQT_DISABLE_DEPRECATED_UP_TO=0x060800)

set(APPNAME "qlcconsole")

# A bench build (docs/dev/BENCH_APP.md): -DQLC_BENCH_SUFFIX=xtbench builds an
# app that lives beside the real one and shares nothing with it -- its own
# settings ("qlcconsole-xtbench"), its own user folder (".../qlcconsole-
# xtbench"), its own bundle id and name ("qlcconsole X-Touch bench.app" with
# -DQLC_BENCH_NAME="X-Touch bench"), and its name in the title bar. Unset
# (every normal build), nothing changes.
set(QLC_BENCH_SUFFIX "" CACHE STRING "A bench build's suffix (empty: a normal build)")
set(QLC_BENCH_NAME "" CACHE STRING "A bench build's name, shown in its title and app name")
# The names for a build with SUFFIX and NAME (both empty: a normal build),
# set in the caller as <PREFIX>_SETTINGS_NAME (QSettings' application name),
# <PREFIX>_BENCH_NAME, <PREFIX>_BUNDLE_ID, <PREFIX>_BUNDLE_NAME and
# <PREFIX>_USERDATADIR (USERDIR with the suffix). engine/test/benchnames
# runs it with a suffix, as this file does without one.
function(qlc_bench_names PREFIX SUFFIX NAME USERDIR)
    if(SUFFIX)
        if(NOT SUFFIX MATCHES "^[a-z0-9]+$")
            message(FATAL_ERROR "QLC_BENCH_SUFFIX: lower-case letters and digits only (got '${SUFFIX}')")
        endif()
        if(NOT NAME)
            set(NAME "${SUFFIX} bench")
        endif()
        set(${PREFIX}_SETTINGS_NAME "${APPNAME}-${SUFFIX}" PARENT_SCOPE)
        set(${PREFIX}_BENCH_NAME "${NAME}" PARENT_SCOPE)
        set(${PREFIX}_BUNDLE_ID "com.bransonmatheson.qlcconsole.${SUFFIX}" PARENT_SCOPE)
        set(${PREFIX}_BUNDLE_NAME "${APPNAME} ${NAME}" PARENT_SCOPE)
        set(${PREFIX}_USERDATADIR "${USERDIR}-${SUFFIX}" PARENT_SCOPE)
    else()
        set(${PREFIX}_SETTINGS_NAME "${APPNAME}" PARENT_SCOPE)
        set(${PREFIX}_BENCH_NAME "" PARENT_SCOPE)
        set(${PREFIX}_BUNDLE_ID "com.bransonmatheson.qlcconsole" PARENT_SCOPE)
        set(${PREFIX}_BUNDLE_NAME "${APPNAME}" PARENT_SCOPE)
        set(${PREFIX}_USERDATADIR "${USERDIR}" PARENT_SCOPE)
    endif()
endfunction()
set(FXEDNAME "Fixture Definition Editor")

if(ANDROID OR IOS)
    set(qmlui ON)
endif()

if(qmlui)
    add_definitions(-DQMLUI)
    set(QLC_BASE_VERSION "5.1.1")
else()
    set(QLC_BASE_VERSION "4.14.4")
endif()

# APPVERSION = <QLC+ base>+qlcconsole.<N>. The base is the upstream QLC+
# release whose fixes the fork carries (4.14.4 since 0.3.1; docs/dev/UPSTREAM.md).
# N is the number of commits on top of the original QLC+_4.14.2 fork point --
# still counted from there when the base moves, so build numbers never go
# backwards (4.14.4 came in as cherry-picks, not as an ancestor) -- plus a fixed
# 100, so that none is below a build handed out before (8949);
# platforms/linux/make-pi-deb.sh counts the same way. SemVer
# build metadata, not a pre-release: qlcconsole isn't "less than" the base
# it tracks, just iterating on top of it. N is git-derived so it moves with
# the tree instead of needing a manual bump; falls back to "0" outside a
# git checkout or if the fork-point tag is missing (e.g. a shallow clone).
set(QLCCONSOLE_REV "0")
find_package(Git QUIET)
if(GIT_EXECUTABLE)
    execute_process(
        COMMAND ${GIT_EXECUTABLE} rev-list --count QLC+_4.14.2..HEAD
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        OUTPUT_VARIABLE _qlcconsole_rev
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
        RESULT_VARIABLE _qlcconsole_rev_result
    )
    if(_qlcconsole_rev_result EQUAL 0 AND NOT _qlcconsole_rev STREQUAL "")
        math(EXPR QLCCONSOLE_REV "${_qlcconsole_rev} + 100")
    endif()
endif()
set(APPVERSION "${QLC_BASE_VERSION}+qlcconsole.${QLCCONSOLE_REV}")

# The qlcconsole RELEASE -- VERSION at the repo root, bumped once a release
# (docs/dev/RELEASE.md) -- and the commit it was built from: what the About box,
# --version and the bundle's Info.plist show. APPVERSION above stays the
# build id: it is what a saved show records as its creator's version.
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/VERSION" QLCCONSOLE_VERSION LIMIT_COUNT 1)
# Bumping VERSION has to reconfigure: without this a build after the bump
# kept the old release in qlcconfig.h, About, --version and Info.plist.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             "${CMAKE_CURRENT_LIST_DIR}/VERSION")
if(NOT QLCCONSOLE_VERSION)
    set(QLCCONSOLE_VERSION "0.0.0")
endif()
set(QLCCONSOLE_GITREV "unknown")
if(GIT_EXECUTABLE)
    execute_process(
        COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        OUTPUT_VARIABLE _qlcconsole_gitrev
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
        RESULT_VARIABLE _qlcconsole_gitrev_result
    )
    if(_qlcconsole_gitrev_result EQUAL 0 AND NOT _qlcconsole_gitrev STREQUAL "")
        set(QLCCONSOLE_GITREV "${_qlcconsole_gitrev}")
    endif()
endif()

if(UNIX)
    set(OLA_GIT "/usr/src/ola") # OLA directories
endif()

if(APPLE)
    set(CMAKE_MACOSX_RPATH ON)
    set(CMAKE_SKIP_BUILD_RPATH FALSE)
    set(CMAKE_BUILD_WITH_INSTALL_RPATH FALSE)
    set(CMAKE_INSTALL_RPATH_USE_LINK_PATH TRUE)
    set(CMAKE_INSTALL_RPATH "@executable_path/../Frameworks")
endif()

if(WIN32)
    set(DESTDIR "./")
endif()

# if(WIN32)
#     set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,--enable-auto-import")
# endif()

# Installation paths
if (WIN32)
    set(INSTALLROOT "$ENV{SystemDrive}/qlcconsole")
elseif (APPLE)
    # The bundle `cmake --install` writes: ~/qlcconsole.app for a release
    # (package-local.sh), ~/Applications/qlcconsole-dev.app for `make test`.
    set(QLC_MACOS_BUNDLE "$ENV{HOME}/qlcconsole.app" CACHE PATH
        "macOS: the .app bundle cmake --install writes")
    set(INSTALLROOT "${QLC_MACOS_BUNDLE}/Contents")
elseif (UNIX)
    set(INSTALLROOT "/usr")
endif ()

if (ANDROID)
    set(INSTALLROOT "/")
elseif (IOS)
    set(INSTALLROOT "/")
endif ()
if (NOT ${INSTALL_ROOT} STREQUAL "/")
    set(INSTALLROOT ${INSTALL_ROOT}/${INSTALLROOT})
    message("Set INSTALL_ROOT ${INSTALL_ROOT}")
endif()

IF(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
  SET(CMAKE_INSTALL_PREFIX ${INSTALLROOT} CACHE PATH "install prefix" FORCE)
ENDIF(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)

# Binaries
if (WIN32)
    set(BINDIR "")
elseif (APPLE)
    set(BINDIR "MacOS")
elseif (UNIX)
    set(BINDIR "bin")
endif ()

if (ANDROID)
    set(BINDIR "bin")
elseif (IOS)
    set(BINDIR "")
endif()

# Libraries
if (WIN32)
    set(LIBSDIR "")
elseif (APPLE)
    set(LIBSDIR "Frameworks")
elseif (UNIX)
    set(LIBSDIR "${CMAKE_INSTALL_LIBDIR}")
endif ()

if (ANDROID)
    set(LIBSDIR "/libs/armeabi-v7a")
elseif (IOS)
    set(LIBSDIR "lib")
endif ()

# Data
if (WIN32)
    set(DATADIR "")
elseif (APPLE)
    set(DATADIR "Resources")
elseif (UNIX)
    set(DATADIR "share/qlcconsole")
endif ()

if (ANDROID)
    set(DATADIR "/assets")
elseif (IOS)
    set(DATADIR "")
elseif (appimage)
    set(DATADIR "../share/qlcconsole")
endif ()

# User Data
if (WIN32)
    set(USERDATADIR "qlcconsole")
elseif (APPLE)
    set(USERDATADIR "Library/Application Support/qlcconsole")
elseif (UNIX)
    set(USERDATADIR ".qlcconsole")
endif ()

if (ANDROID)
    set(USERDATADIR ".qlcconsole")
elseif (IOS)
    set(USERDATADIR ".qlcconsole")
endif ()
# A bench build's names, and its own user folder (qlcconsole-xtbench):
# every user folder below is under it.
set(QLC_NORMAL_USERDATADIR "${USERDATADIR}")
qlc_bench_names(QLCB "${QLC_BENCH_SUFFIX}" "${QLC_BENCH_NAME}" "${USERDATADIR}")
set(QLC_SETTINGS_NAME "${QLCB_SETTINGS_NAME}")
set(QLC_BENCH_DISPLAY "${QLCB_BENCH_NAME}")
set(QLC_BUNDLE_ID "${QLCB_BUNDLE_ID}")
set(QLC_BUNDLE_NAME "${QLCB_BUNDLE_NAME}")
set(USERDATADIR "${QLCB_USERDATADIR}")

# Documentation
if (WIN32)
    set(DOCSDIR "Documents")
elseif (APPLE)
    set(DOCSDIR "${DATADIR}/Documents")
elseif (UNIX)
    set(DOCSDIR "${DATADIR}/documents")
endif ()

if (ANDROID)
    set(DOCSDIR "${DATADIR}/documents")
elseif (IOS)
    set(DOCSDIR "Documents")
endif ()

# Input profiles
if (WIN32)
    set(INPUTPROFILEDIR "InputProfiles")
elseif (APPLE)
    set(INPUTPROFILEDIR "${DATADIR}/InputProfiles")
elseif (UNIX)
    set(INPUTPROFILEDIR "${DATADIR}/inputprofiles")
endif ()

if (ANDROID)
    set(INPUTPROFILEDIR "${DATADIR}/inputprofiles")
elseif (IOS)
    set(INPUTPROFILEDIR "InputProfiles")
endif ()

# HID controller profiles (.qxhid): where plugins/hid/hidplugin.cpp looks,
# Resources/HIDProfiles in the bundle. Unset, they landed in the install
# root -- loose in Contents/, never found, and breaking a strict codesign.
if (WIN32)
    set(HIDPROFILEDIR "HIDProfiles")
elseif (APPLE)
    set(HIDPROFILEDIR "${DATADIR}/HIDProfiles")
else ()
    set(HIDPROFILEDIR "${DATADIR}/hidprofiles")
endif ()
# The user's own HID profiles: in qlcconsole's user folder, as everything
# else of the user's is (it was "Library/Application Support/QLC+" under the
# home folder on every platform, which made stock QLC+'s folder).
set(USERHIDPROFILEDIR "${USERDATADIR}/HIDProfiles")

# User input profiles
if (WIN32)
    set(USERINPUTPROFILEDIR "${USERDATADIR}/InputProfiles")
elseif (APPLE)
    set(USERINPUTPROFILEDIR "${USERDATADIR}/InputProfiles")
elseif (UNIX)
    set(USERINPUTPROFILEDIR "${USERDATADIR}/inputprofiles")
endif ()

if (ANDROID)
    set(USERINPUTPROFILEDIR "${USERDATADIR}/inputprofiles")
elseif (IOS)
    set(USERINPUTPROFILEDIR "${USERDATADIR}/InputProfiles")
endif ()

# Midi templates
if (WIN32)
    set(MIDITEMPLATEDIR "MidiTemplates")
elseif (APPLE)
    set(MIDITEMPLATEDIR "${DATADIR}/MidiTemplates")
elseif (UNIX)
    set(MIDITEMPLATEDIR "${DATADIR}/miditemplates")
endif ()

if (ANDROID)
    set(MIDITEMPLATEDIR "${DATADIR}/miditemplates")
elseif (IOS)
    set(MIDITEMPLATEDIR "MidiTemplates")
endif ()

# User midi templates
if (WIN32)
    set(USERMIDITEMPLATEDIR "${USERDATADIR}/MidiTemplates")
elseif (APPLE)
    set(USERMIDITEMPLATEDIR "${USERDATADIR}/MidiTemplates")
elseif (UNIX)
    set(USERMIDITEMPLATEDIR "${USERDATADIR}/miditemplates")
endif ()

if (ANDROID)
    set(USERMIDITEMPLATEDIR "${USERDATADIR}/miditemplates")
elseif (IOS)
    set(USERMIDITEMPLATEDIR "${USERDATADIR}/MidiTemplates")
endif ()

# Channel modifiers templates
if (WIN32)
    set(MODIFIERSTEMPLATEDIR "ModifiersTemplates")
elseif (APPLE)
    set(MODIFIERSTEMPLATEDIR "${DATADIR}/ModifiersTemplates")
else ()
    set(MODIFIERSTEMPLATEDIR "${DATADIR}/modifierstemplates")
endif ()

if (ANDROID)
    set(MODIFIERSTEMPLATEDIR "${DATADIR}/modifierstemplates")
elseif (IOS)
    set(MODIFIERSTEMPLATEDIR "ModifiersTemplates")
endif ()

# User modifiers templates
if (WIN32)
    set(USERMODIFIERSTEMPLATEDIR "${USERDATADIR}/ModifiersTemplates")
elseif (APPLE)
    set(USERMODIFIERSTEMPLATEDIR "${USERDATADIR}/ModifiersTemplates")
elseif (UNIX)
    set(USERMODIFIERSTEMPLATEDIR "${USERDATADIR}/modifierstemplates")
endif ()

if (ANDROID)
    set(USERMODIFIERSTEMPLATEDIR "${USERDATADIR}/modifierstemplates")
elseif (IOS)
    set(USERMODIFIERSTEMPLATEDIR "${USERDATADIR}/ModifiersTemplates")
endif ()

# Device profiles
if (WIN32)
    set(DEVICEPROFILEDIR "DeviceProfiles")
elseif (APPLE)
    set(DEVICEPROFILEDIR "${DATADIR}/DeviceProfiles")
elseif (UNIX)
    set(DEVICEPROFILEDIR "${DATADIR}/deviceprofiles")
endif ()

if (ANDROID)
    set(DEVICEPROFILEDIR "${DATADIR}/deviceprofiles")
elseif (IOS)
    set(DEVICEPROFILEDIR "DeviceProfiles")
endif ()

# User device profiles
if (WIN32)
    set(USERDEVICEPROFILEDIR "${USERDATADIR}/DeviceProfiles")
elseif (APPLE)
    set(USERDEVICEPROFILEDIR "${USERDATADIR}/DeviceProfiles")
elseif (UNIX)
    set(USERDEVICEPROFILEDIR "${USERDATADIR}/deviceprofiles")
endif ()

if (ANDROID)
    set(USERDEVICEPROFILEDIR "${USERDATADIR}/deviceprofiles")
elseif (IOS)
    set(USERDEVICEPROFILEDIR "${USERDATADIR}/DeviceProfiles")
endif ()

# Fixtures
if (WIN32)
    set(FIXTUREDIR "Fixtures")
elseif (APPLE)
    set(FIXTUREDIR "${DATADIR}/Fixtures")
elseif (UNIX)
    set(FIXTUREDIR "${DATADIR}/fixtures")
endif ()

if (ANDROID)
    set(FIXTUREDIR "${DATADIR}/fixtures")
elseif (IOS)
    set(FIXTUREDIR "Fixtures")
endif ()

# Gobos
if (WIN32)
    set(GOBODIR "Gobos")
elseif (APPLE)
    set(GOBODIR "${DATADIR}/Gobos")
elseif (UNIX)
    set(GOBODIR "${DATADIR}/gobos")
endif ()

if (ANDROID)
    set(GOBODIR "${DATADIR}/gobos")
elseif (IOS)
    set(GOBODIR "Gobos")
endif ()

# User fixtures
if (WIN32)
    set(USERFIXTUREDIR "${USERDATADIR}/Fixtures")
elseif (APPLE)
    set(USERFIXTUREDIR "${USERDATADIR}/Fixtures")
elseif (UNIX)
    set(USERFIXTUREDIR "${USERDATADIR}/fixtures")
endif ()

if (ANDROID)
    set(USERFIXTUREDIR "${USERDATADIR}/fixtures")
elseif (IOS)
    set(USERFIXTUREDIR "${USERDATADIR}/Fixtures")
endif ()

# Plugins
if (WIN32)
    set(PLUGINDIR "Plugins")
elseif (APPLE)
    set(PLUGINDIR "PlugIns")
elseif (UNIX)
    if (appimage)
        set(PLUGINDIR "../lib/qt6/plugins/qlcconsole")
    else ()
        set(PLUGINDIR "${LIBSDIR}/qt6/plugins/qlcconsole")
    endif ()
endif ()

if (ANDROID OR IOS)
    set(PLUGINDIR "Plugins")
endif ()

# Audio Plugins
if (WIN32)
    set(AUDIOPLUGINDIR "${PLUGINDIR}/Audio")
elseif (APPLE)
    set(AUDIOPLUGINDIR "${PLUGINDIR}/Audio")
elseif (UNIX)
    set(AUDIOPLUGINDIR "${PLUGINDIR}/audio")
endif ()

if (ANDROID OR IOS)
    set(AUDIOPLUGINDIR "${PLUGINDIR}/Audio")
endif ()

# Translations
if (WIN32)
    set(TRANSLATIONDIR "")
elseif (APPLE)
    set(TRANSLATIONDIR "${DATADIR}/Translations")
elseif (UNIX)
    set(TRANSLATIONDIR "${DATADIR}/translations")
endif ()

if (ANDROID)
    set(TRANSLATIONDIR "${DATADIR}/translations")
elseif (IOS)
    set(TRANSLATIONDIR "")
endif ()

# RGB Scripts
if (WIN32)
    set(RGBSCRIPTDIR "RGBScripts")
elseif (APPLE)
    set(RGBSCRIPTDIR "${DATADIR}/RGBScripts")
else ()
    set(RGBSCRIPTDIR "${DATADIR}/rgbscripts")
endif ()

# Effect Scripts
if (WIN32)
    set(EFFECTSCRIPTDIR "EffectScripts")
elseif (APPLE)
    set(EFFECTSCRIPTDIR "${DATADIR}/EffectScripts")
else ()
    set(EFFECTSCRIPTDIR "${DATADIR}/effectscripts")
endif ()

# Effect Presets (named configs over the scripts)
if (WIN32)
    set(EFFECTPRESETDIR "EffectPresets")
elseif (APPLE)
    set(EFFECTPRESETDIR "${DATADIR}/EffectPresets")
else ()
    set(EFFECTPRESETDIR "${DATADIR}/effectpresets")
endif ()

# Look Bundles (portable palette-stack snapshots)
if (WIN32)
    set(BUNDLEDIR "Bundles")
elseif (APPLE)
    set(BUNDLEDIR "${DATADIR}/Bundles")
else ()
    set(BUNDLEDIR "${DATADIR}/bundles")
endif ()

if (ANDROID)
    set(RGBSCRIPTDIR "${DATADIR}/rgbscripts")
elseif (IOS)
    set(RGBSCRIPTDIR "RGBScripts")
endif ()

# User RGB Scripts
if (WIN32)
    set(USERRGBSCRIPTDIR "${USERDATADIR}/RGBScripts")
elseif (APPLE)
    set(USERRGBSCRIPTDIR "${USERDATADIR}/RGBScripts")
elseif (UNIX)
    set(USERRGBSCRIPTDIR "${USERDATADIR}/rgbscripts")
endif ()

if (ANDROID)
    set(USERRGBSCRIPTDIR "${USERDATADIR}/rgbscripts")
elseif (IOS)
    set(USERRGBSCRIPTDIR "${USERDATADIR}/RGBScripts")
endif ()

# Web Files
if (WIN32)
    set(WEBFILESDIR "Web")
elseif (APPLE)
    set(WEBFILESDIR "${DATADIR}/Web")
else ()
    set(WEBFILESDIR "${DATADIR}/web")
endif ()

if (ANDROID)
    set(WEBFILESDIR "${DATADIR}/web")
elseif (IOS)
    set(WEBFILESDIR "Web")
endif ()

# Samples
if (WIN32)
    set(SAMPLESDIR "${INSTALLROOT}")
else ()
    set(SAMPLESDIR "${INSTALLROOT}/${DATADIR}")
endif ()

# 3D Meshes
if (WIN32)
    set(MESHESDIR "Meshes")
elseif (APPLE)
    set(MESHESDIR "${DATADIR}/Meshes")
else ()
    set(MESHESDIR "${DATADIR}/meshes")
endif ()

if (ANDROID)
    set(MESHESDIR "${DATADIR}/meshes")
elseif (IOS)
    set(MESHESDIR "Meshes")
endif ()

# Color filters
if (WIN32)
    set(COLORFILTERSDIR "ColorFilters")
elseif (APPLE)
    set(COLORFILTERSDIR "${DATADIR}/ColorFilters")
else ()
    set(COLORFILTERSDIR "${DATADIR}/colorfilters")
endif ()

if (ANDROID)
    set(COLORFILTERSDIR "${DATADIR}/colorfilters")
elseif (IOS)
    set(COLORFILTERSDIR "ColorFilters")
endif ()

# User Color filters
if (WIN32)
    set(USERCOLORFILTERSDIR "${USERDATADIR}/ColorFilters")
elseif (APPLE)
    set(USERCOLORFILTERSDIR "${USERDATADIR}/ColorFilters")
elseif (UNIX)
    set(USERCOLORFILTERSDIR "${USERDATADIR}/colorfilters")
endif ()

if (ANDROID)
    set(USERCOLORFILTERSDIR "${USERDATADIR}/colorfilters")
elseif (IOS)
    set(USERCOLORFILTERSDIR "${USERDATADIR}/ColorFilters")
endif ()

# udev rules
if(UNIX AND NOT APPLE)
    if (NOT UDEVRULESDIR)
        set(UDEVRULESDIR "/etc/udev/rules.d")
    endif()
    if (NOT ${INSTALL_ROOT} STREQUAL "/")
        set(UDEVRULESDIR "${INSTALL_ROOT}${UDEVRULESDIR}")
    endif()
endif()

# AppStream metadata
if(UNIX AND NOT APPLE)
    set(METAINFODIR "${INSTALLROOT}/share/metainfo")
endif()

# man
if(UNIX AND NOT APPLE)
    set(MANDIR "share/man/man1/")
endif()

# Get QT_QMAKE_EXECUTABLE path
# Get the length of the CMAKE_PREFIX_PATH variable
string(LENGTH "${CMAKE_PREFIX_PATH}" CMAKE_PREFIX_PATH_LENGTH)

# Check if the CMAKE_PREFIX_PATH ends with a slash
if (CMAKE_PREFIX_PATH_LENGTH GREATER 0)
    # Subtract one from the length to get the last index
    math (EXPR CMAKE_PREFIX_PATH_LAST_INDEX "${CMAKE_PREFIX_PATH_LENGTH}-1")
    string(SUBSTRING "${CMAKE_PREFIX_PATH}" ${CMAKE_PREFIX_PATH_LAST_INDEX} 1 CMAKE_PREFIX_PATH_LAST_CHAR)
    if ((${CMAKE_PREFIX_PATH_LAST_CHAR} STREQUAL "/") OR (${CMAKE_PREFIX_PATH_LAST_CHAR} STREQUAL "\\"))
        set(QT_QMAKE_EXECUTABLE "${CMAKE_PREFIX_PATH}../../bin/qmake")
    else()
        set(QT_QMAKE_EXECUTABLE "${CMAKE_PREFIX_PATH}/../../bin/qmake")
    endif()
endif()

# Get QT_INSTALL_PREFIX, QT_INSTALL_LIBS, QT_INSTALL_PLUGINS variables
execute_process(
    COMMAND ${QT_QMAKE_EXECUTABLE} -query QT_INSTALL_PREFIX
    OUTPUT_VARIABLE QT_INSTALL_PREFIX
)

execute_process(
    COMMAND ${QT_QMAKE_EXECUTABLE} -query QT_INSTALL_LIBS
    OUTPUT_VARIABLE QT_INSTALL_LIBS
)

execute_process(
    COMMAND ${QT_QMAKE_EXECUTABLE} -query QT_INSTALL_PLUGINS
    OUTPUT_VARIABLE QT_INSTALL_PLUGINS
)

if (UNIX AND NOT APPLE)
    set(QTPREFIX "${QT_INSTALL_PREFIX}")
    string(FIND "${QTPREFIX}" "/usr" inUsr)

    if (${inUsr} EQUAL 0)
        set(QTLIBSDIR "${QT_INSTALL_LIBS}")
        set(QTPLUGINSDIR "${QT_INSTALL_PLUGINS}")
        string(REPLACE "/usr/" "" LIBSDIR "${QTLIBSDIR}")
        string(REPLACE "/usr/" "" PLUGINDIR "${QTPLUGINSDIR}/qlcconsole")
        set(AUDIOPLUGINDIR "${PLUGINDIR}/audio")
    endif()

    # message("QT_INSTALL_PREFIX: ${QT_INSTALL_PREFIX}")
    # message("QT_INSTALL_LIBS: ${QT_INSTALL_LIBS}")
    # message("Linux LIBSDIR:  ${INSTALLROOT}/${LIBSDIR}")
    # message("Linux PLUGINDIR: ${INSTALLROOT}/${PLUGINDIR}")
endif()

if(MSVC)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /wd4701")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /wd4101")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /wd4456")   # Suppress warning C4456: declaration of '_container_' hides previous local declaration in foreach
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /WX")
elseif(NOT APPLE AND NOT IOS)
    # Not on MinGW: MSYS2 ships a rolling GCC (16.x at the time of writing),
    # and every new release brings new default warnings -- in Qt's own
    # headers and moc output as much as ours. -Werror there would turn the
    # Windows build red on whatever GCC MSYS2 shipped that week. The
    # warnings still print; the Linux jobs and check-all.sh are the gate.
    if(NOT MINGW)
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Werror")
    endif()
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wextra")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall")
endif()

