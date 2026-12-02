add_executable(boardlogfile_test WIN32
    boardlogfile_test.cpp boardlogfile_test.h
)
target_include_directories(boardlogfile_test PRIVATE
    ../../src
)
target_link_libraries(boardlogfile_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
