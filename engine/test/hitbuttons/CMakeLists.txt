add_executable(hitbuttons_test WIN32
    ../common/resource_paths.h
    hitbuttons_test.cpp hitbuttons_test.h
)
target_include_directories(hitbuttons_test PRIVATE
    ../../../plugins/interfaces
    ../../src
    ../common
)

target_link_libraries(hitbuttons_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
