# PR 55 hardware check (WIP, not for merge): the real MIDI plugin's USB ID for
# each input on this Mac, and the UsbId a saved show keeps for a patched board.
# Skips where no board named like $USBPROBE_BOARD (default Launchkey) is plugged in.
add_executable(usbprobe_test WIN32 usbprobe_test.cpp)
target_include_directories(usbprobe_test PRIVATE ../../src)
target_link_libraries(usbprobe_test PRIVATE Qt6::Core Qt6::Gui Qt6::Test qlcplusengine)
if(TARGET midiplugin)
    add_dependencies(usbprobe_test midiplugin)
    target_compile_definitions(usbprobe_test PRIVATE USBPROBE_MIDI="$<TARGET_FILE:midiplugin>")
endif()
