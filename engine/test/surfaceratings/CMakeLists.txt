add_executable(surfaceratings_test WIN32
    surfaceratings_test.cpp surfaceratings_test.h
)
target_include_directories(surfaceratings_test PRIVATE
    ../../src
)
target_link_libraries(surfaceratings_test PRIVATE
    Qt6::Core
    Qt6::Test
    qlcplusengine
)
