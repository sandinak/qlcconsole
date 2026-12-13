add_executable(floorfollow_test WIN32
    floorfollow_test.cpp floorfollow_test.h
)
target_include_directories(floorfollow_test PRIVATE
    ../../../plugins/interfaces
    ../../src
)

target_link_libraries(floorfollow_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Test
    qlcplusengine
)

# The show's own step bar (DanceHysteria's Step Row 64 Heads), the copy
# spreadeffects_test keeps: never the show itself.
target_compile_definitions(floorfollow_test PRIVATE
    FLOORFOLLOW_DATA="${CMAKE_CURRENT_SOURCE_DIR}/../spreadeffects/data/"
)
