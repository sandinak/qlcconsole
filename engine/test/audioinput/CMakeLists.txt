add_executable(audioinput_test WIN32
    audioinput_test.cpp audioinput_test.h
)
target_include_directories(audioinput_test PRIVATE
    ../../../plugins/interfaces
    ../../src
    ../../audio/src
)

target_link_libraries(audioinput_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    Qt6::Qml
    qlcplusengine
)
