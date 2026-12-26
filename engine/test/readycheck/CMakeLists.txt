add_executable(readycheck_test WIN32
    readycheck_test.cpp readycheck_test.h
)
target_include_directories(readycheck_test PRIVATE
    ../../src
)
target_link_libraries(readycheck_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
