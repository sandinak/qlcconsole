include(../../src/include_ui.cmake)

set(module_name "followspotcue_test")

add_executable(${module_name} WIN32 MACOSX_BUNDLE
    ${module_name}.cpp ${module_name}.h
)

target_include_directories(${module_name} PRIVATE
    ../../../engine/src
    ../../../plugins/interfaces
    ../../../plugins/hid
    ../../../plugins/hid/test
    ../../src
    ../../src/monitor
)

include_ui_header(${module_name})

# The real HID plugin, loaded as the app loads it (with a virtual DS4).
add_dependencies(${module_name} hidplugin)
target_compile_definitions(${module_name} PRIVATE
    QLC_HID_PLUGIN_FILE="$<TARGET_FILE:hidplugin>"
    # The show's step bar (the copy spreadeffects_test keeps).
    FOLLOWSPOTCUE_DATA="${CMAKE_CURRENT_SOURCE_DIR}/../../../engine/test/spreadeffects/data/")

target_link_libraries(${module_name} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    Qt6::Widgets
    qlcplusengine
    qlcplusui
)
