add_executable(cuelink_test WIN32
    cuelink_test.cpp cuelink_test.h
)
target_include_directories(cuelink_test PRIVATE
    ../../../plugins/interfaces
    ../../src
    ../common
)

target_link_libraries(cuelink_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
