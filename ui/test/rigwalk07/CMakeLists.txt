include(../../src/include_ui.cmake)

set(module_name "rigwalk07_test")

# Mirror Ball and Matrix Veins added to a cue the way a person does it, in
# the whole app offscreen: the Show Tree, the Library, the Workbench, + Effect.
add_executable(${module_name} WIN32 MACOSX_BUNDLE
    ${module_name}.cpp ${module_name}.h
)

target_include_directories(${module_name} PRIVATE
    ../../../engine/src
    ../../../plugins/interfaces
    ../../src
    ../../src/monitor
)

include_ui_header(${module_name})

target_link_libraries(${module_name} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Test
    Qt6::Widgets
    qlcplusengine
    qlcplusui
)

# The rig's own fixture definitions: the step bars and FART fences as the
# effect checks have them, the tower bars from the shipped library.
target_compile_definitions(${module_name} PRIVATE
    RIGWALK_STEP_DEF="${CMAKE_SOURCE_DIR}/engine/test/spreadeffects/data/PHS-Chorus-Step-Row-64.qxf"
    RIGWALK_FART_DEF="${CMAKE_SOURCE_DIR}/engine/test/spreadeffects/data/V-Show-PL4003-1Bar.qxf"
    RIGWALK_BAR_DEF="${CMAKE_SOURCE_DIR}/resources/fixtures/YeeSite/YeeSite-60W-RGB-Pixel-Light-Bar.qxf")
