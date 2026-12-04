add_executable(spotterstatus_test WIN32
    spotterstatus_test.cpp spotterstatus_test.h
)
target_include_directories(spotterstatus_test PRIVATE
    ../../src
)
target_link_libraries(spotterstatus_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
