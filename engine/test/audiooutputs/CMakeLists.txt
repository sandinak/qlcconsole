add_executable(audiooutputs_test WIN32
    audiooutputs_test.cpp audiooutputs_test.h
)
target_include_directories(audiooutputs_test PRIVATE
    ../../../plugins/interfaces
    ../../src
    ../../audio/src
)

target_link_libraries(audiooutputs_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
