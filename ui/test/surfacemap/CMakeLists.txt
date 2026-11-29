include(../../src/include_ui.cmake)

set(module_name "surfacemap_test")

add_executable(${module_name} WIN32 MACOSX_BUNDLE
    ${module_name}.cpp ${module_name}.h
)

target_include_directories(${module_name} PRIVATE
    ../../../engine/src
    ../../../plugins/interfaces
    ../../src
    ../../src/virtualconsole
    ../../../engine/test/iopluginstub
)

include_ui_header(${module_name})

target_link_libraries(${module_name} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    Qt6::Widgets
    qlcplusengine
    iopluginstub   # the simulated boards enter through it
    qlcplusui
)

target_link_libraries(${module_name} PRIVATE
    Qt6::Qml
)


# The simulated APC40 mk2, PMJ Black 1 and MaizeDMX (docs/dev/SURFACE_TESTS.md).
qlc_surfacesim(${module_name})
