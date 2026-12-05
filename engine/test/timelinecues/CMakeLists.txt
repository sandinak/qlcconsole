add_executable(timelinecues_test WIN32
    timelinecues_test.cpp timelinecues_test.h
)
target_include_directories(timelinecues_test PRIVATE
    ../../../plugins/interfaces
    ../../src
    ../common
)

target_link_libraries(timelinecues_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
