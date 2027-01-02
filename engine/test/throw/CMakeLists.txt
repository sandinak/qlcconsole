add_executable(throw_test WIN32
    throw_test.cpp throw_test.h
)
target_include_directories(throw_test PRIVATE
    ../../../plugins/interfaces
    ../../src
)

target_link_libraries(throw_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Test
    qlcplusengine
)
