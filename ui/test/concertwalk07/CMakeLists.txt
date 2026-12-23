include(../../src/include_ui.cmake)

set(module_name "concertwalk07_test")

# The four concert effects added to a cue the way a person does it, in the
# whole app offscreen: the Show Tree, the Library, the Workbench, + Effect.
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

# The show's fixture definitions: the step rows as the effect checks have
# them, the trusses' bars and the stand-in pattern laser from the shipped
# library, the two-arm beams as the aim checks have them, and the show's
# own two lasers (from its fixtures folder, in data/).
target_compile_definitions(${module_name} PRIVATE
    CONCERT_STEP_DEF="${CMAKE_SOURCE_DIR}/engine/test/spreadeffects/data/PHS-Chorus-Step-Row-64.qxf"
    CONCERT_BAR_DEF="${CMAKE_SOURCE_DIR}/resources/fixtures/YeeSite/YeeSite-60W-RGB-Pixel-Light-Bar.qxf"
    CONCERT_BEAM_DEF="${CMAKE_SOURCE_DIR}/engine/test/aimsolver/Junman-Two-Arm-LED-Beam.qxf"
    CONCERT_SKY_DEF="${CMAKE_CURRENT_SOURCE_DIR}/data/Starry-Laser-Sky-Light.qxf"
    CONCERT_PLZ_DEF="${CMAKE_CURRENT_SOURCE_DIR}/data/Branson-Laser-Moving-Head.qxf"
    CONCERT_SCORPION_DEF="${CMAKE_SOURCE_DIR}/resources/fixtures/Chauvet/Chauvet-Scorpion-Dual.qxf")
