add_executable(p1mscreen_test WIN32
    p1mscreen_test.cpp p1mscreen_test.h
)
target_include_directories(p1mscreen_test PRIVATE
    ../../src
)
target_link_libraries(p1mscreen_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
# The simulated boards (docs/dev/SURFACE_TESTS.md): the P1-M and its Port 4.
qlc_surfacesim(p1mscreen_test)
