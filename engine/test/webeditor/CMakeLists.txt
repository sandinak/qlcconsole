add_executable(webeditor_test WIN32
    ../common/resource_paths.h
    webeditor_test.cpp webeditor_test.h
)
target_include_directories(webeditor_test PRIVATE
    ../../../plugins/interfaces
    ../../src
    ../common
)
# The web editor's sources (webeditor/), run with node from the source tree.
target_compile_definitions(webeditor_test PRIVATE
    QLC_WEBEDITOR_SOURCE_ROOT="${CMAKE_SOURCE_DIR}/"
)

target_link_libraries(webeditor_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Test
    qlcplusengine
)
