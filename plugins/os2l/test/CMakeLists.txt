add_executable(os2l_test WIN32 MACOSX_BUNDLE
    ../../interfaces/qlcioplugin.cpp ../../interfaces/qlcioplugin.h
    os2l_test.cpp os2l_test.h
)
target_include_directories(os2l_test PRIVATE
    ..
    ../../interfaces
    ../../../engine/test/common
)

target_link_libraries(os2l_test PRIVATE
    Qt6::Core
    Qt6::Network
    Qt6::Widgets
    Qt6::Test
    os2l
)
