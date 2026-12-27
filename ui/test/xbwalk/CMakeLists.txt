include(../../src/include_ui.cmake)

set(module_name "xbwalk_test")

# bench-1218.md's X-Touch steps walked press by press on the virtual bench
# (ui/test/virtualbench's CoreMIDI ports, the real MIDI plugin). macOS only.
add_executable(${module_name} WIN32 MACOSX_BUNDLE
    ${module_name}.cpp ${module_name}.h
    ../virtualbench/virtualmidi.cpp ../virtualbench/virtualmidi.h
)

target_include_directories(${module_name} PRIVATE
    ../../../engine/src
    ../../../plugins/interfaces
    ../../../plugins/midi/src/common
    ../../src
    ../../../webaccess/src
)

include_ui_header(${module_name})

target_link_libraries(${module_name} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    Qt6::Widgets
    qlcplusengine
    qlcplusui
    qlcpluswebaccess
    "-framework CoreMIDI"
    "-framework CoreFoundation"
)

add_dependencies(${module_name} midiplugin)
target_compile_definitions(${module_name} PRIVATE
    QLC_MIDI_PLUGIN_FILE="$<TARGET_FILE:midiplugin>")
