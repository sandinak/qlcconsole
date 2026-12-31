add_executable(scriptwatch_test WIN32
    scriptwatch_test.cpp scriptwatch_test.h
)
target_include_directories(scriptwatch_test PRIVATE
    ../../../plugins/interfaces
    ../../src
)

target_link_libraries(scriptwatch_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    Qt6::Qml
    qlcplusengine
)
