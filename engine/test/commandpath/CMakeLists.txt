add_executable(commandpath_test WIN32
    commandpath_test.cpp commandpath_test.h
)
target_include_directories(commandpath_test PRIVATE
    ../../../plugins/interfaces
    ../../src
    ../common
)

target_link_libraries(commandpath_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
