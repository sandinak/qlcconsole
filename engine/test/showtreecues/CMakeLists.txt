add_executable(showtreecues_test WIN32
    showtreecues_test.cpp showtreecues_test.h
)
target_include_directories(showtreecues_test PRIVATE
    ../../../plugins/interfaces
    ../../src
    ../common
)

target_link_libraries(showtreecues_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
