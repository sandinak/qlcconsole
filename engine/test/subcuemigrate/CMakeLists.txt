add_executable(subcuemigrate_test WIN32
    subcuemigrate_test.cpp subcuemigrate_test.h
)
target_include_directories(subcuemigrate_test PRIVATE
    ../../../plugins/interfaces
    ../../src
    ../common
)
# An older show (before 0.7) with sub-cues: a stand-in, one to fold, one
# that keeps the old rule (test-workspaces/SubCues-0.6.qlcc).
target_compile_definitions(subcuemigrate_test PRIVATE
    SUBCUEMIGRATE_FIXTURE="${CMAKE_SOURCE_DIR}/test-workspaces/SubCues-0.6.qlcc"
)

target_link_libraries(subcuemigrate_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)
