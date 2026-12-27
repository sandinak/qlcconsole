add_executable(showtreecopy_test WIN32
    showtreecopy_test.cpp showtreecopy_test.h
)
target_include_directories(showtreecopy_test PRIVATE
    ../../../plugins/interfaces
    ../../src
    ../common
)

target_link_libraries(showtreecopy_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
