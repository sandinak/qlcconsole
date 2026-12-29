include(../../src/include_ui.cmake)

set(module_name "settingswindow_test")

add_executable(${module_name} WIN32 MACOSX_BUNDLE
    ${module_name}.cpp ${module_name}.h
)

target_include_directories(${module_name} PRIVATE
    ../../../engine/src
    ../../../plugins/interfaces
    ../../src
    ../../src/showmanager
    ../../../engine/test/iopluginstub
)

include_ui_header(${module_name})

target_link_libraries(${module_name} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    Qt6::Widgets
    qlcplusengine
    iopluginstub   # its typeinfo, for UBSan vptr on static_cast
    qlcplusui
)

target_compile_definitions(${module_name} PRIVATE
    COURSE_SHOW="${CMAKE_SOURCE_DIR}/docs/course/shows/lesson-1-4-finish.qlcc"
    # It reads the messages, the help and the lessons for the places they name.
    REPO_DIR="${CMAKE_SOURCE_DIR}"
)
