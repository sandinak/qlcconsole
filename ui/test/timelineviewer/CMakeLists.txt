include(../../src/include_ui.cmake)

set(module_name "timelineviewer_test")

add_executable(${module_name} WIN32 MACOSX_BUNDLE
    ${module_name}.cpp ${module_name}.h
)

target_include_directories(${module_name} PRIVATE
    ../../../engine/src
    ../../../plugins/interfaces
    ../../src
    ../../src/showmanager
    ../../src/virtualconsole
    ../../src/monitor
)

# The test clip (make-rgb3s.swift): 3 s, red, then green, then blue.
target_compile_definitions(${module_name} PRIVATE
    TIMELINEVIEWER_CLIP="${CMAKE_CURRENT_SOURCE_DIR}/rgb3s.mp4"
)

include_ui_header(${module_name})

target_link_libraries(${module_name} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    Qt6::Widgets
    Qt6::Multimedia
    Qt6::MultimediaWidgets
    qlcplusengine
    qlcplusui
)

if(APPLE)
    # The test runs AVFoundation's main-queue callbacks itself (see pump()).
    target_link_libraries(${module_name} PRIVATE "-framework CoreFoundation")
endif()
