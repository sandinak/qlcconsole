add_executable(commandlights_test WIN32
    commandlights_test.cpp commandlights_test.h
)
target_include_directories(commandlights_test PRIVATE
    ../../../plugins/interfaces
    ../../src
    ../common
)

target_link_libraries(commandlights_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
