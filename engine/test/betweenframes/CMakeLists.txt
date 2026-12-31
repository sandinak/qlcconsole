add_executable(betweenframes_test WIN32
    betweenframes_test.cpp betweenframes_test.h
)
target_include_directories(betweenframes_test PRIVATE
    ../../../plugins/interfaces
    ../../src
)

target_link_libraries(betweenframes_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Test
    qlcplusengine
)
