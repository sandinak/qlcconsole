cmake_minimum_required(VERSION 3.16)
project(qlcconsole VERSION 4.14.4 LANGUAGES C CXX)

option(qmlui "Build for QLC+ 5 QML UI" OFF)
# Packaging builds (platforms/linux/make-pi-deb.sh) skip every test program.
option(QLC_NO_TESTS "Do not build the unit tests" OFF)

# -Wreorder-ctor is in CI's -Werror set, and locally it only surfaced on the
# fourth leg of check-all.sh -- a forty-minute round trip to learn that one
# initialiser was in the wrong place. It has cost that three times. Promoting
# just this one class to an error in every build turns it into a compile
# failure seconds after the edit. NOT -Werror across the board: the tree
# carries roughly 1150 warnings outside CI's set, mostly from third-party
# headers, so a blanket setting would make the build unusable.
# Spelled differently by the two compilers -- clang has -Wreorder-ctor, GCC has
# -Wreorder -- and GCC treats -Werror=<unknown warning> as an error in itself,
# so hard-coding either name breaks the other toolchain outright. Probe instead
# of guessing: the check costs one compile at configure time and cannot break a
# compiler nobody here has tried. C++ only: the tree has C sources too
# (webaccess's http_parser.c), and GCC warns that -Werror=reorder is not
# valid for C.
include(CheckCXXCompilerFlag)
foreach(_reorder_flag -Werror=reorder-ctor -Werror=reorder)
    string(MAKE_C_IDENTIFIER "HAVE${_reorder_flag}" _reorder_var)
    check_cxx_compiler_flag("${_reorder_flag}" ${_reorder_var})
    if(${_reorder_var})
        add_compile_options($<$<COMPILE_LANGUAGE:CXX>:${_reorder_flag}>)
        break()
    endif()
endforeach()

# -Wdangling-else and -Wmisleading-indentation: both are in the gate's -Werror
# set (check-all.sh WERROR_SET), but only the Werror and Linux legs saw them, so
# a mistake that `make quick` and the default leg built clean broke the gate
# twice on 2026-11-08. Always on as plain warnings: they show where the edit is
# made; the Werror leg still turns them into errors. Probed, since clang and
# GCC differ on what they accept (both take these names). C++ only.
foreach(_warn_flag -Wdangling-else -Wmisleading-indentation)
    string(MAKE_C_IDENTIFIER "HAVE${_warn_flag}" _warn_var)
    check_cxx_compiler_flag("${_warn_flag}" ${_warn_var})
    if(${_warn_var})
        add_compile_options($<$<COMPILE_LANGUAGE:CXX>:${_warn_flag}>)
    endif()
endforeach()

# Set Release build type by default
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "Choose the type of build, options are: Debug Release RelWithDebInfo MinSizeRel." FORCE)
endif()

# Prevent CMake make install strips off non-standard build paths
# Refer to https://stackoverflow.com/questions/7970544/cmake-make-install-output-cant-find-shared-qt-libraries-under-redhat
SET(CMAKE_INSTALL_RPATH_USE_LINK_PATH TRUE)

SET(INSTALL_ROOT "/" CACHE STRING "Installation root directory")

if(UNIX)
    if (APPLE)
        set(iokit ON)
    else()
        set(udev ON)
    endif()
endif()

if (ANDROID OR IOS)
    set(qmlui ON)
endif()

if (ANDROID)
    set(ANDROID_PACKAGE_STAGING_DIR "${CMAKE_BINARY_DIR}/android-package")
    # Tell Qt/Gradle to use the build-tree template
    set(QT_ANDROID_PACKAGE_SOURCE_DIR "${ANDROID_PACKAGE_STAGING_DIR}" CACHE PATH "" FORCE)
endif()

set(CMAKE_INCLUDE_CURRENT_DIR ON)

# AUTOMOC and some sensible defaults for runtime execution
set(CMAKE_AUTOMOC ON)
include(GNUInstallDirs)

# Qt 6.8 or later (the long-term release; what CI builds with). Qt5 was
# dropped after the tag qt5-last -- check that out to build on Qt5.
find_package(QT NAMES Qt6 REQUIRED COMPONENTS Core)
if(QT_VERSION VERSION_LESS 6.8)
    message(FATAL_ERROR "qlcconsole needs Qt 6.8 or later; found ${QT_VERSION} "
                        "(${QT_DIR}). Point CMAKE_PREFIX_PATH at a newer Qt.")
endif()
find_package(Qt6 REQUIRED COMPONENTS Gui Multimedia MultimediaWidgets Network PrintSupport Qml Quick Svg Test Widgets LinguistTools ShaderTools)
# QRhi (the rig view on the GPU) is in Qt's private GUI module: a package
# of its own from 6.9; with Qt6Gui before that.
if(QT_VERSION VERSION_GREATER_EQUAL 6.9)
    find_package(Qt6 REQUIRED COMPONENTS GuiPrivate)
endif()
if(qmlui)
    find_package(Qt6 REQUIRED COMPONENTS 3DCore 3DInput 3DLogic 3DQuick 3DQuickExtras 3DRender WebSockets)
    if(ANDROID)
        find_package(Qt6 REQUIRED COMPONENTS Concurrent OpenGL)
    endif()

endif()

message("Found Qt ${QT_VERSION}: ${QT_DIR}")

find_package(PkgConfig REQUIRED)

include(./variables.cmake)
include(./coverage.cmake)

if(WIN32)
    # Prefix all shared libraries with ''.
    set(CMAKE_SHARED_LIBRARY_PREFIX "")
endif()

add_subdirectory(hotplugmonitor)
add_subdirectory(engine)
add_subdirectory(resources)
add_subdirectory(plugins)
add_subdirectory(webaccess)
if(qmlui)
    message("Building QLC+ 5 QML UI")
    add_subdirectory(qmlui)
else()
    message("Building QLC+ 4 QtWidget UI")
    # AI Assist (docs/design/AI_ASSIST.md section 2.6): its own module, ai/,
    # that the engine never sees. decided: ON here, since this tree is the
    # release build; -DQLC_AI_ASSIST=OFF builds the app without it (can change).
    option(QLC_AI_ASSIST "Build AI Assist (ai/)" ON)
    if(QLC_AI_ASSIST)
        add_subdirectory(ai)
    endif()
    add_subdirectory(ui)
    add_subdirectory(main)
    add_subdirectory(fixtureeditor)
endif()
if(APPLE AND NOT qmlui)
    add_subdirectory(launcher)
endif()

# Unit testing thru "make check"
if(qmlui)
    if(WIN32)
       add_custom_target(unittests
            COMMAND unittest.bat "qmlui" ${CMAKE_CURRENT_BINARY_DIR}
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        )
    else()
       add_custom_target(unittests
            COMMAND ./unittest.sh "qmlui" ${CMAKE_CURRENT_BINARY_DIR}
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        )
    endif()
else()
    if(WIN32)
       add_custom_target(unittests
            COMMAND unittest.bat "ui" ${CMAKE_CURRENT_BINARY_DIR}
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        )
    else()
       add_custom_target(unittests
            COMMAND ./unittest.sh "ui" ${CMAKE_CURRENT_BINARY_DIR}
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        )
    endif()
endif()

# The unittests target above just runs a script over whatever binaries happen
# to be in the build dir -- nothing makes it build them first. That let "make
# check" pass on stale objects (APPVERSION is baked in from the git commit
# count, so a test binary one commit old fails against a freshly built lib) or
# on binaries that no longer match the sources at all.
#
# Depend on every buildable target, not just the *_test executables: several
# tests dlopen plugins they don't link against (InputPatch_Test loads
# engine/test/iopluginstub), so a test-only dependency still leaves them
# missing in a clean tree. The gate needs a fully built tree to mean anything.
# UTILITY targets are skipped -- those are the custom targets, including
# unittests itself, and depending on them would be a cycle.
function(qlc_collect_buildable_targets dir out)
    get_property(subdirs DIRECTORY "${dir}" PROPERTY SUBDIRECTORIES)
    get_property(targets DIRECTORY "${dir}" PROPERTY BUILDSYSTEM_TARGETS)
    set(found "")
    foreach(target IN LISTS targets)
        get_target_property(type ${target} TYPE)
        if(type STREQUAL "EXECUTABLE"
           OR type STREQUAL "SHARED_LIBRARY"
           OR type STREQUAL "MODULE_LIBRARY"
           OR type STREQUAL "STATIC_LIBRARY")
            list(APPEND found "${target}")
        endif()
    endforeach()
    foreach(subdir IN LISTS subdirs)
        qlc_collect_buildable_targets("${subdir}" sub)
        list(APPEND found ${sub})
    endforeach()
    set(${out} "${found}" PARENT_SCOPE)
endfunction()

qlc_collect_buildable_targets("${CMAKE_SOURCE_DIR}" QLC_GATE_TARGETS)
if(QLC_GATE_TARGETS)
    list(LENGTH QLC_GATE_TARGETS QLC_GATE_TARGET_COUNT)
    message(STATUS "Test gate: ${QLC_GATE_TARGET_COUNT} targets wired to 'check'")
    add_dependencies(unittests ${QLC_GATE_TARGETS})
endif()

# Windows: the tests are declared WIN32 (GUI subsystem) executables, and a GUI
# executable's QTest log never reaches the console -- every test ran silently,
# failures included. Build them as console programs there.
if(WIN32)
    foreach(target IN LISTS QLC_GATE_TARGETS)
        if(target MATCHES "_test$")
            set_target_properties(${target} PROPERTIES WIN32_EXECUTABLE FALSE)
        endif()
    endforeach()
endif()

add_custom_target(check
    DEPENDS unittests
)

# Unit test coverage measurement
if(WIN32)
    add_custom_target(coverage
        COMMAND @echo Get a better OS.
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
else()
    if(qmlui)
       add_custom_target(coverage
            COMMAND ./coverage.sh "qmlui"
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        )
    else()
       add_custom_target(coverage
            COMMAND ./coverage.sh "ui"
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        )
    endif()
endif()

add_custom_target(lcov
    DEPENDS coverage
)

# Translations, with the lrelease of the Qt this tree is configured with --
# not whichever one is first on PATH (val's gate, on an official Qt with
# Homebrew's unlinked, found none at all).
# Not on Windows: there `cmake -E env` cannot start a shell script ("inappropriate
# file type or format", CI's MSYS2 job), and its PATH has the one Qt anyway.
if (WIN32)
  set(QLC_LINGUIST_ENV "")
else ()
  set(QLC_LINGUIST_ENV ${CMAKE_COMMAND} -E env
      "LRELEASE=$<TARGET_FILE:Qt6::lrelease>" "LUPDATE=$<TARGET_FILE:Qt6::lupdate>")
endif ()
if (qmlui)
  add_custom_target(translations ALL
    COMMAND ${QLC_LINGUIST_ENV} ./translate.sh release qmlui
    COMMENT "Translating qmlui translations..."
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
else ()
  add_custom_target(translations ALL
    COMMAND ${QLC_LINGUIST_ENV} ./translate.sh release ui
    COMMENT "Translating ui translations..."
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
endif()

## Install the qm files
if (appimage)
  set(translations_install_path "${TARGET_DIR}/${INSTALLROOT}/${TRANSLATIONDIR}")
else ()
  set(translations_install_path "${INSTALLROOT}/${TRANSLATIONDIR}")
endif()

# Define the pattern for the .qm files
set(translations_qm_pattern "${CMAKE_CURRENT_SOURCE_DIR}/qlcconsole_*.qm")

# Install command using a custom script
install(CODE "
  file(GLOB qm_files \"${translations_qm_pattern}\")
  foreach(file IN LISTS qm_files)
    file(INSTALL DESTINATION \"${translations_install_path}\" TYPE FILE FILES \"\${file}\")
  endforeach()
" COMPONENT translations)

## Clean the generated files
set_directory_properties(PROPERTIES ADDITIONAL_MAKE_CLEAN_FILES "${CMAKE_CURRENT_BINARY_DIR}/*.qm")

# run
if(UNIX)
    if(qmlui)
       add_custom_target(run
            COMMAND ${CMAKE_COMMAND} -E env LD_LIBRARY_PATH=engine/src:$ENV{LD_LIBRARY_PATH} qmlui/qlcconsole-qml
            WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        )
    else()
       add_custom_target(run
            COMMAND ${CMAKE_COMMAND} -E env LD_LIBRARY_PATH=engine/src:ui/src:webaccess/src:$ENV{LD_LIBRARY_PATH} main/qlcconsole
            WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        )
    endif()
endif()

# run-fxe
if(UNIX AND NOT qmlui)
    add_custom_target(run-fxe
        COMMAND ${CMAKE_COMMAND} -E env LD_LIBRARY_PATH=engine/src:ui/src:webaccess/src:$ENV{LD_LIBRARY_PATH} ./fixtureeditor/qlcconsole-fixtureeditor
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    )
endif()

# doxygen
if(UNIX)
    add_custom_target(doxygen
        COMMAND cd resources/doxygen && rm -rf html/ && doxygen qlcconsole.dox
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
endif()

# uninstall target
if(NOT TARGET uninstall)
  configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake_uninstall.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake"
    IMMEDIATE @ONLY)

  add_custom_target(uninstall
    COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake)
endif()

SET(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGE_NAME "qlcconsole")
SET(CPACK_DEBIAN_PACKAGE_MAINTAINER "Massimo Callegari") #required
INCLUDE(CPack)

# Leave this on the last row of this file
add_subdirectory(platforms)

# Bench instruments. Built so they cannot rot alongside the code they measure,
# never installed.
if(NOT QLC_NO_TESTS)
    add_subdirectory(tools/artnetprobe)
endif()

# The UX walker (docs/dev/UX_WALKER.md): every screen, menu and context menu
# of a real show, recorded and checked. Opt-in: slow, never in the gate.
option(QLC_UXWALK "Build the UX walker (tools/uxwalk)" OFF)
if(QLC_UXWALK AND NOT qmlui)
    add_subdirectory(tools/uxwalk)
endif()

# Two computers saving one show in a synced folder (tools/twodesks/twodesks.py),
# with the app itself run twice. Opt-in: minutes, and for one question.
option(QLC_TWODESKS "Build the two-computer save check (tools/twodesks)" OFF)
if(QLC_TWODESKS AND NOT qmlui)
    add_subdirectory(tools/twodesks)
endif()

# Damaged shows, fixture files, scripts and imports, read over and over under
# a memory checker (tools/showfuzz/README.md). Opt-in, and clang only.
option(QLC_SHOWFUZZ "Build the damaged-file fuzzer (tools/showfuzz)" OFF)
if(QLC_SHOWFUZZ)
    add_subdirectory(tools/showfuzz)
endif()

# Qt Test compiles each test's main() with its build dir's ABSOLUTE path
# (QT_TESTCASE_BUILDDIR, for QFINDTESTDATA), so every test program's main
# source was a ccache miss in every new copy of the tree -- the gate builds in
# throwaway git-archive copies: about 190 compiles a leg. The tests run in their
# build dir and their sources' paths are relative to it, which QFINDTESTDATA
# finds without the macros.
function(qlc_skip_testcase_dirs dir)
    get_property(targets DIRECTORY "${dir}" PROPERTY BUILDSYSTEM_TARGETS)
    foreach(t IN LISTS targets)
        set_property(TARGET ${t} PROPERTY QT_SKIP_DEFAULT_TESTCASE_DIRS TRUE)
    endforeach()
    get_property(subdirs DIRECTORY "${dir}" PROPERTY SUBDIRECTORIES)
    foreach(d IN LISTS subdirs)
        qlc_skip_testcase_dirs("${d}")
    endforeach()
endfunction()
qlc_skip_testcase_dirs("${CMAKE_CURRENT_SOURCE_DIR}")

# No test program may open a window on the real screen, or leave a crash
# dialog there, however it is started: engine/test/common/testguard.cpp goes
# into every executable defined under a test/ directory or linking Qt Test.
# platforms/linux/check-test-guard.sh checks the built programs for it.
add_library(qlc_test_guard OBJECT engine/test/common/testguard.cpp)
# And none may read or write the person's real preferences: on macOS a
# QSettings in the native format is the real org.qlcplus.qlcconsole file
# whatever HOME says. ui/test/common/testsettings.cpp points QSettings at a
# temporary INI folder; a program that doesn't already list it (the engine, UI,
# webaccess and wled test dirs do) gets it here, so a test dir nobody
# remembered -- a plugin's -- is isolated too.
# platforms/linux/check-test-settings.sh checks the built programs for it.
# (Added as a source of the program itself, not as an object library: a target
# of this top-level dir gets the source root as an include dir, where the
# VERSION file stands in for Qt's <version> on a case-insensitive filesystem.)
function(qlc_guard_test_programs dir)
    get_property(targets DIRECTORY "${dir}" PROPERTY BUILDSYSTEM_TARGETS)
    foreach(t IN LISTS targets)
        get_target_property(type ${t} TYPE)
        if(NOT type STREQUAL "EXECUTABLE")
            continue()
        endif()
        get_target_property(srcdir ${t} SOURCE_DIR)
        get_target_property(libs ${t} LINK_LIBRARIES)
        if(srcdir MATCHES "/test(/|$)" OR libs MATCHES "Qt[0-9]*::Test")
            target_sources(${t} PRIVATE $<TARGET_OBJECTS:qlc_test_guard>)
            set_property(GLOBAL APPEND PROPERTY QLC_TEST_GUARDED ${t})
            # A plain program on macOS, not an .app, whatever its own
            # add_executable() says. macOS adds every .app it finds or runs to
            # its app database (Launch Services) and saves the whole database
            # again; a gate's 195 test apps in each of three legs, in a folder
            # that is new each time, cost 1.5 GB of memory only a restart gave
            # back, and 0.2 as plain programs (docs/dev/POOL_FAILURES.md).
            # test.sh runs an .app first, so one from an older build goes,
            # from where it was built: plugin tests build into build/plugins/
            # (CMAKE_RUNTIME_OUTPUT_DIRECTORY), not their own directory.
            if(APPLE)
                set_target_properties(${t} PROPERTIES MACOSX_BUNDLE FALSE)
                get_target_property(bindir ${t} RUNTIME_OUTPUT_DIRECTORY)
                if(NOT bindir)
                    get_target_property(bindir ${t} BINARY_DIR)
                endif()
                file(REMOVE_RECURSE "${bindir}/${t}.app")
            endif()
            get_target_property(srcs ${t} SOURCES)
            if(NOT srcs MATCHES "testsettings\\.cpp")
                target_sources(${t} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/ui/test/common/testsettings.cpp)
            endif()
        endif()
    endforeach()
    get_property(subdirs DIRECTORY "${dir}" PROPERTY SUBDIRECTORIES)
    foreach(d IN LISTS subdirs)
        qlc_guard_test_programs("${d}")
    endforeach()
endfunction()
qlc_guard_test_programs("${CMAKE_CURRENT_SOURCE_DIR}")
get_property(_guarded GLOBAL PROPERTY QLC_TEST_GUARDED)
list(LENGTH _guarded _guarded_count)
message(STATUS "Test guard (offscreen, no crash dialogs) in ${_guarded_count} test programs")

# HELPER: PRINT ALL VARIABLES KNOWN BY CMAKE

#message("QTDIR: ${QT_DIR}")
#get_cmake_property(_variableNames VARIABLES)
#list (SORT _variableNames)
#foreach (_variableName ${_variableNames})
#    message(STATUS "${_variableName}=${${_variableName}}")
#endforeach()
