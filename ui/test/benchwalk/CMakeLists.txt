include(../../src/include_ui.cmake)

set(module_name "benchwalk_test")

add_executable(${module_name} WIN32 MACOSX_BUNDLE
    ${module_name}.cpp ${module_name}.h
)

target_include_directories(${module_name} PRIVATE
    ../../../engine/src
    ../../../plugins/interfaces
    ../../src
    ../../src/monitor
    ../../../engine/test/iopluginstub
)

include_ui_header(${module_name})

target_link_libraries(${module_name} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Test
    Qt6::Widgets
    qlcplusengine
    iopluginstub   # its typeinfo, for UBSan vptr on static_cast
    qlcplusui
)

# The simulated board (docs/dev/SURFACE_TESTS.md): a PMJ Black 1 for the Grand Master's pick-up.
qlc_surfacesim(${module_name})

# The app loads only these I/O plugins (QLC_IOPLUGIN_DIR, main()): the real
# Art-Net output, built first, and the stub.
target_compile_definitions(${module_name} PRIVATE BENCHWALK_STUB="$<TARGET_FILE:iopluginstub>")
if(TARGET artnet)
    add_dependencies(${module_name} artnet)
    target_compile_definitions(${module_name} PRIVATE BENCHWALK_ARTNET="$<TARGET_FILE:artnet>")
endif()
