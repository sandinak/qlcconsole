include(../../src/include_ui.cmake)

set(module_name "appviews_test")

add_executable(${module_name} WIN32 MACOSX_BUNDLE
    ${module_name}.cpp ${module_name}.h
    # The Fixture Editor's end of the Window menu's list.
    ../../../fixtureeditor/windowlistserver.cpp ../../../fixtureeditor/windowlistserver.h
)

target_include_directories(${module_name} PRIVATE
    ../../../engine/src
    ../../../plugins/interfaces
    ../../src
    ../../src/showmanager
    ../../../fixtureeditor
    ../../../engine/test/iopluginstub
)

# conversionShots(): a real QLC+ show for the pictures.
target_compile_definitions(${module_name} PRIVATE
    APPVIEWS_SAMPLE="${CMAKE_SOURCE_DIR}/resources/samples/Sample.qxw")

include_ui_header(${module_name})

target_link_libraries(${module_name} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Test
    Qt6::Widgets
    qlcplusengine
    iopluginstub   # its typeinfo, for UBSan vptr on static_cast
    qlcplusui
)
