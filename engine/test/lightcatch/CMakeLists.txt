add_executable(lightcatch_test WIN32
    lightcatch_test.cpp lightcatch_test.h
)
target_include_directories(lightcatch_test PRIVATE
    ../../../plugins/interfaces
    ../../src
)

target_link_libraries(lightcatch_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Test
    qlcplusengine
)
