add_executable(commandtry_test WIN32
    commandtry_test.cpp commandtry_test.h
)
target_include_directories(commandtry_test PRIVATE
    ../../../plugins/interfaces
    ../../src
    ../common
)

target_link_libraries(commandtry_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
