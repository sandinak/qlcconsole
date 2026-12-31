add_executable(shadowcast_test WIN32
    shadowcast_test.cpp shadowcast_test.h
)
target_include_directories(shadowcast_test PRIVATE
    ../../../plugins/interfaces
    ../../src
)

target_link_libraries(shadowcast_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Test
    qlcplusengine
)
