add_executable(liveinputs_test WIN32
    liveinputs_test.cpp liveinputs_test.h
)
target_include_directories(liveinputs_test PRIVATE
    ../../../plugins/interfaces
    ../../src
)

target_link_libraries(liveinputs_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Test
    qlcplusengine
)
