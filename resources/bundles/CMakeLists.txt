project(bundles)

set(BUNDLE_FILES
    "Candlelight.json"
    "Ice Blue Chase.json"
    "Sunset Gradient.json"
    "UV Black Light.json"
)

install(FILES ${BUNDLE_FILES} DESTINATION ${INSTALLROOT}/${BUNDLEDIR})

# A macOS dev build links each file and folder of this binary dir to its source
# (resources/CMakeLists.txt); the file system ignores case, so build/Resources/<Kind> IS
# this dir. A copy rule here as well made those links its OUTPUTs, and `clean` then
# deleted the sources through them (effectscripts/lib/*.js, 2026-11-30). iOS only.
if (APPLE AND IOS)
    set(BUILD_BUNDLEDIR "${CMAKE_BINARY_DIR}/Resources/Bundles")
    file(MAKE_DIRECTORY ${BUILD_BUNDLEDIR})
    set(COPIED_BUNDLES)
    foreach(BUNDLE_FILE IN LISTS BUNDLE_FILES)
        add_custom_command(
            OUTPUT "${BUILD_BUNDLEDIR}/${BUNDLE_FILE}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${CMAKE_CURRENT_SOURCE_DIR}/${BUNDLE_FILE}"
                    "${BUILD_BUNDLEDIR}/${BUNDLE_FILE}"
            DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${BUNDLE_FILE}"
            COMMENT "Copying bundle ${BUNDLE_FILE} to build tree")
        list(APPEND COPIED_BUNDLES "${BUILD_BUNDLEDIR}/${BUNDLE_FILE}")
    endforeach()
    add_custom_target(bundles_build ALL DEPENDS ${COPIED_BUNDLES})
endif()
