add_executable(savedetails_test WIN32
    savedetails_test.cpp savedetails_test.h
)
target_include_directories(savedetails_test PRIVATE
    ../../../plugins/interfaces
    ../../src
)

target_link_libraries(savedetails_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
