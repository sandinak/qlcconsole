add_executable(colourmatch_test WIN32
    colourmatch_test.cpp colourmatch_test.h
)
target_include_directories(colourmatch_test PRIVATE
    ../../../plugins/interfaces
    ../../src
)

target_link_libraries(colourmatch_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
