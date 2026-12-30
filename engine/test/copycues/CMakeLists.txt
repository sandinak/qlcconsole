add_executable(copycues_test WIN32
    copycues_test.cpp copycues_test.h
)
target_include_directories(copycues_test PRIVATE
    ../../../plugins/interfaces
    ../../src
    ../common
)

target_link_libraries(copycues_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
