add_executable(xtouchone_test WIN32
    xtouchone_test.cpp xtouchone_test.h
)
target_include_directories(xtouchone_test PRIVATE
    ../../src
)
target_link_libraries(xtouchone_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
# The simulated boards (docs/dev/SURFACE_TESTS.md).
qlc_surfacesim(xtouchone_test)
