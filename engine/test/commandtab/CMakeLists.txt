add_executable(commandtab_test WIN32
    commandtab_test.cpp commandtab_test.h
)
target_include_directories(commandtab_test PRIVATE
    ../../../plugins/interfaces
    ../../src
    ../common
)

target_link_libraries(commandtab_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
