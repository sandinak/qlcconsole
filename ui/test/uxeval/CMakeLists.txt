# The end-to-end workflow walk of the 2026-12-05 UX evaluation (branch
# eval/053-workflow-walk only; never merged). Report-only: every flow
# records its steps and screenshots into $QLC_SHOT_DIR/uxeval and passes.
include(../../src/include_ui.cmake)

set(module_name "uxeval_test")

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
    Qt6::Test
    Qt6::Widgets
    qlcplusengine
    qlcplusui
)

target_compile_definitions(${module_name} PRIVATE
    COURSE_DIR="${CMAKE_SOURCE_DIR}/docs/course"
)

# The simulated iCON P1-M of the board flow.
qlc_surfacesim(${module_name})
