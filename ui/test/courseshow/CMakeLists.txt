include(../../src/include_ui.cmake)

# Two programs from one source, each half of the course (COURSESHOW_PART,
# courseshow_test.cpp's main()): courseshow_test, Level 1 and the lessons
# beside it; courseshowlevels_test, Levels 2 and 3. As one program it had
# grown to 210-280 s, and Windows CI gives a program 300 s. test.sh runs both.
foreach(part 1 2)
    if(part EQUAL 1)
        set(module_name "courseshow_test")
    else()
        set(module_name "courseshowlevels_test")
    endif()

    add_executable(${module_name} WIN32 MACOSX_BUNDLE
        courseshow_test.cpp courseshow_test.h
    )

    target_include_directories(${module_name} PRIVATE
        ../../../engine/src
        ../../../plugins/interfaces
        ../../src
        ../../src/monitor
    )

    include_ui_header(${module_name})

    target_link_libraries(${module_name} PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Test
        Qt6::Widgets
        qlcplusengine
        qlcplusui
    )

    # The course lives in the repo: its show files are read (and, with
    # COURSE_RIG set, written) there.
    target_compile_definitions(${module_name} PRIVATE
        COURSE_DIR="${CMAKE_SOURCE_DIR}/docs/course"
        COURSESHOW_PART=${part}
    )
endforeach()
