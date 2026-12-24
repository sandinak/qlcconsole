set(module_name "hazardmarks_test")

add_executable(${module_name} WIN32
    ${module_name}.cpp ${module_name}.h
)
target_include_directories(${module_name} PRIVATE
    ../../../plugins/interfaces
    ../../src
)

target_link_libraries(${module_name} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    qlcplusengine
)

target_compile_definitions(${module_name} PRIVATE
    QLC_TEST_STARRY="${CMAKE_CURRENT_SOURCE_DIR}/../../../ui/test/concertwalk07/data/Starry-Laser-Sky-Light.qxf"
)
