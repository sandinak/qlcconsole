include(../../src/include_ui.cmake)

set(module_name "boardbenchwalk_test")

# The bench list's board checks walked on a copy of a real show
# ($QLC_WALK_SHOW), from a script of key presses. On a Mac the board is a
# CoreMIDI port and the real MIDI plugin; elsewhere the simulated one.
set(walk_sources ${module_name}.cpp ${module_name}.h)
if(APPLE)
    list(APPEND walk_sources ../virtualbench/virtualmidi.cpp ../virtualbench/virtualmidi.h)
endif()

add_executable(${module_name} WIN32 MACOSX_BUNDLE ${walk_sources})

target_include_directories(${module_name} PRIVATE
    ../../../engine/src
    ../../../plugins/interfaces
    ../../../plugins/midi/src/common
    ../../src
    ../../../webaccess/src
    ../../../engine/test/iopluginstub
)

include_ui_header(${module_name})

target_link_libraries(${module_name} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    Qt6::Widgets
    Qt6::Qml
    qlcplusengine
    iopluginstub
    qlcplusui
    qlcpluswebaccess
)

if(APPLE)
    target_link_libraries(${module_name} PRIVATE "-framework CoreMIDI" "-framework CoreFoundation")
    add_dependencies(${module_name} midiplugin)
    target_compile_definitions(${module_name} PRIVATE
        QLC_MIDI_PLUGIN_FILE="$<TARGET_FILE:midiplugin>")
endif()

# The simulated board (docs/dev/SURFACE_TESTS.md).
qlc_surfacesim(${module_name})
