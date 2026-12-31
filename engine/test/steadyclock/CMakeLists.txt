add_executable(steadyclock_test WIN32
    steadyclock_test.cpp steadyclock_test.h
)
target_include_directories(steadyclock_test PRIVATE
    ../../../plugins/interfaces
)

# It reads the sources: every use of the computer's own clock, as written.
target_compile_definitions(steadyclock_test PRIVATE
    SOURCE_ROOT_DIR="${CMAKE_SOURCE_DIR}")

target_link_libraries(steadyclock_test PRIVATE
    Qt6::Core
    Qt6::Test
)
