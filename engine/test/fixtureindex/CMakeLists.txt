add_executable(fixtureindex_test WIN32
    ../common/resource_paths.h
    fixtureindex_test.cpp fixtureindex_test.h
)
target_include_directories(fixtureindex_test PRIVATE
    ../../../plugins/interfaces
    ../../src
)

target_link_libraries(fixtureindex_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Test
    qlcplusengine
)
