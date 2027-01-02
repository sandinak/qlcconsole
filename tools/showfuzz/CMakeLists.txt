# Damaged files of every kind, read over and over (README.md): opt-in, never in
# the gate. It needs clang, for libFuzzer.
add_executable(showfuzz showfuzz.cpp mutate.h)
target_include_directories(showfuzz PRIVATE
    ../../engine/src
    ../../engine/audio/src
    ../../plugins/interfaces
)
target_link_options(showfuzz PRIVATE -fsanitize=fuzzer)
target_link_libraries(showfuzz PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    qlcplusengine
)
# What reads sound is a plugin, loaded as the app does.
if(TARGET sndfileplugin)
    add_dependencies(showfuzz sndfileplugin)
endif()
