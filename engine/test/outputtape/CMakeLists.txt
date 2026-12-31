add_executable(outputtape_test WIN32
    outputtape_test.cpp outputtape_test.h
)
target_include_directories(outputtape_test PRIVATE
    ../../../plugins/interfaces
    ../../src
)

target_link_libraries(outputtape_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Test
    qlcplusengine
)
