add_executable(deskjobs_test WIN32
    ../common/resource_paths.h
    deskjobs_test.cpp deskjobs_test.h
)
target_include_directories(deskjobs_test PRIVATE
    ../../../plugins/interfaces
    ../../src
    ../common
    ../iopluginstub
)

target_link_libraries(deskjobs_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
    iopluginstub   # its typeinfo, for UBSan vptr on static_cast
)
