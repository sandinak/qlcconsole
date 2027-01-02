add_executable(effectfile_test WIN32
    effectfile_test.cpp effectfile_test.h
)
target_include_directories(effectfile_test PRIVATE
    ../../../plugins/interfaces
    ../../src
)
target_compile_definitions(effectfile_test PRIVATE
    PROMISE_FILE="${CMAKE_CURRENT_SOURCE_DIR}/promise.txt"
    API_FILE="${CMAKE_CURRENT_SOURCE_DIR}/api.txt"
)
target_link_libraries(effectfile_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Test
    qlcplusengine
)
