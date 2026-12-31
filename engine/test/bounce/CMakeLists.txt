add_executable(bounce_test WIN32
    bounce_test.cpp bounce_test.h
)
target_include_directories(bounce_test PRIVATE
    ../../../plugins/interfaces
    ../../src
)

target_link_libraries(bounce_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Test
    qlcplusengine
)
