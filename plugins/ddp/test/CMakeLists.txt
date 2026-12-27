add_executable(ddp_test WIN32 MACOSX_BUNDLE
    ../../interfaces/qlcioplugin.cpp ../../interfaces/qlcioplugin.h
    ../../interfaces/rdmprotocol.cpp ../../interfaces/rdmprotocol.h
    ../src/ddpplugin.cpp ../src/ddpplugin.h
    ddp_test.cpp ddp_test.h
    ../../../ui/test/common/testsettings.cpp
)
target_include_directories(ddp_test PRIVATE
    ../../interfaces
    ../src
)

target_link_libraries(ddp_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Widgets
    Qt6::Test
)
