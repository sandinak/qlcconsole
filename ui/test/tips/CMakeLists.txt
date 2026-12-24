include(../../src/include_ui.cmake)

set(module_name "tips_test")

add_executable(${module_name} WIN32 MACOSX_BUNDLE
    ${module_name}.cpp ${module_name}.h
)

target_include_directories(${module_name} PRIVATE
    ../../../engine/src
    ../../../plugins/interfaces
    ../../src
)

# The Help's Tips section lists every tip (tips_test::theHelpListsEveryTip)
target_compile_definitions(${module_name} PRIVATE
    QLC_TIPS_HELP="${CMAKE_SOURCE_DIR}/docs/features/getting-started.md"
    QLC_FEATURES_DIR="${CMAKE_SOURCE_DIR}/docs/features"
)

include_ui_header(${module_name})

target_link_libraries(${module_name} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    Qt6::Widgets
    qlcplusengine
    qlcplusui
)
