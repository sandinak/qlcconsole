add_executable(voicelights_test WIN32
    voicelights_test.cpp voicelights_test.h
)
target_include_directories(voicelights_test PRIVATE
    ../../../plugins/interfaces
    ../../src
)

target_link_libraries(voicelights_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Test
    qlcplusengine
)
