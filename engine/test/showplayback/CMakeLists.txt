add_executable(showplayback_test WIN32
    showplayback_test.cpp showplayback_test.h
)
target_include_directories(showplayback_test PRIVATE
    ../../../plugins/interfaces
    ../../src
    ../common
)

target_link_libraries(showplayback_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)

# A show to play (QLC_PLAYBACK_SHOW), else the built one.
target_compile_definitions(showplayback_test PRIVATE
    SHOWPLAYBACK_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)
