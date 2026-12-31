set(module_name "qlcconsole")

add_executable(${module_name} WIN32
    main.cpp
)

target_include_directories(${module_name} PRIVATE
    ../engine/src
    ../ui/src
    ../ui/src/virtualconsole
    ../webaccess/src
)

target_link_libraries(${module_name} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    qlcplusengine
    qlcplusui
    qlcpluswebaccess
)

# `qlcconsole --mcp` (AI Assist P3): the stdio bridge to the running app's
# MCP server. Only McpBridge is pulled from the static library.
if(QLC_AI_ASSIST)
    target_link_libraries(${module_name} PRIVATE qlcconsoleai)
    target_compile_definitions(${module_name} PRIVATE QLC_AI_ASSIST)
endif()

if(WIN32 OR APPLE)
    target_sources(${module_name} PRIVATE
        ../ui/src/debugbox.cpp ../ui/src/debugbox.h ../ui/src/debugbox.ui
    )
endif()

if(APPLE)
    # Embed Info.plist (carrying NSMicrophoneUsageDescription) into the bare dev
    # binary via a __TEXT,__info_plist section, so macOS TCC can prompt for
    # microphone access when running build/main/qlcconsole directly — not only from
    # the deployed .app bundle. Without this, audio input silently gets no signal
    # on a dev binary. (The bundle uses its own Contents/Info.plist; the embedded
    # copy is harmless there.)
    # The copy is filled in as the bundle's is (platforms/macos/CMakeLists.txt):
    # a crash report reads the version from it, and the raw file made ender's
    # reports say __QLC_VERSION__ and __QLC_BUILD__ (2026-12-30).
    set(_qlc_plist_src "${CMAKE_SOURCE_DIR}/platforms/macos/Info.plist")
    set(_qlc_plist "${CMAKE_CURRENT_BINARY_DIR}/Info.embedded.plist")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_qlc_plist_src}")
    file(READ "${_qlc_plist_src}" _qlc_plist_text)
    string(REPLACE "__QLC_VERSION__" "${QLCCONSOLE_VERSION}" _qlc_plist_text "${_qlc_plist_text}")
    string(REPLACE "__QLC_BUILD__" "${QLCCONSOLE_REV}" _qlc_plist_text "${_qlc_plist_text}")
    # Rewritten only when it changes; a change relinks the program.
    file(GENERATE OUTPUT "${_qlc_plist}" CONTENT "${_qlc_plist_text}")
    target_link_options(${module_name} PRIVATE
        "LINKER:-sectcreate,__TEXT,__info_plist,${_qlc_plist}")
    set_property(TARGET ${module_name} APPEND PROPERTY LINK_DEPENDS "${_qlc_plist}")
endif()

if(WIN32)
    target_sources(${module_name} PRIVATE
        main.rc
    )
endif()

target_link_libraries(${module_name} PRIVATE
    Qt6::Qml
)

# DEV builds on macOS: main.cpp restricts the Qt plugin search path to
# <build>/plugins (bundle-style) so a deployed .app only loads its own plugins.
# But that dir has only QLC+'s output plugins — NOT Qt's own plugins — so the
# un-deployed dev binary is missing pieces Qt loads dynamically:
#   * imageformats/iconengines — without them only PNG decodes (built-in);
#     GIF/JPG/etc silently fail (blank image objects in the 2D monitor).
#   * audio/mediaservice — without the CoreAudio backend, QAudioInput has no
#     device at all: audio-input capture (audio triggers, RGB-audio, the I/O
#     audio preview) silently gets NO signal.
# Mirror all of them into <build>/plugins so the dev run finds them. (A real
# macdeployqt bundle copies these itself, so this is dev-only.)
if(APPLE AND TARGET Qt6::qmake)
    get_target_property(_qlc_qmake Qt6::qmake IMPORTED_LOCATION)
    execute_process(COMMAND "${_qlc_qmake}" -query QT_INSTALL_PLUGINS
                    OUTPUT_VARIABLE _qlc_qt_plugins
                    OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(EXISTS "${_qlc_qt_plugins}/imageformats")
        add_custom_command(TARGET ${module_name} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                    "${_qlc_qt_plugins}/imageformats"
                    "${CMAKE_BINARY_DIR}/plugins/imageformats"
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                    "${_qlc_qt_plugins}/iconengines"
                    "${CMAKE_BINARY_DIR}/plugins/iconengines"
            COMMENT "Mirroring Qt imageformats/iconengines into build/plugins (dev)")
    endif()
    # QtMultimedia backends (audio input needs the CoreAudio plugin).
    if(EXISTS "${_qlc_qt_plugins}/audio")
        add_custom_command(TARGET ${module_name} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                    "${_qlc_qt_plugins}/audio"
                    "${CMAKE_BINARY_DIR}/plugins/audio"
            COMMENT "Mirroring Qt audio backend into build/plugins (dev)")
    endif()
    if(EXISTS "${_qlc_qt_plugins}/mediaservice")
        add_custom_command(TARGET ${module_name} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                    "${_qlc_qt_plugins}/mediaservice"
                    "${CMAKE_BINARY_DIR}/plugins/mediaservice"
            COMMENT "Mirroring Qt mediaservice backend into build/plugins (dev)")
    endif()
endif()

install(TARGETS ${module_name}
    DESTINATION ${INSTALLROOT}/${BINDIR}
)
