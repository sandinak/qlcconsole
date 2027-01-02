set(module_name "os2l")

set(TS_FILES
    OS2L_de_DE.ts
    OS2L_es_ES.ts
    # OS2L_fi_FI.ts
    OS2L_fr_FR.ts
    OS2L_it_IT.ts
    OS2L_nl_NL.ts
    # OS2L_cz_CZ.ts
    # OS2L_pt_BR.ts
    OS2L_ca_ES.ts
    OS2L_ja_JP.ts
)

qt_add_translation(QM_FILES ${TS_FILES})

add_library(${module_name} SHARED
    ${QM_FILES}
)

target_sources(${module_name} PRIVATE
    ../interfaces/qlcioplugin.cpp ../interfaces/qlcioplugin.h
    os2lconfiguration.cpp os2lconfiguration.h os2lconfiguration.ui
    os2lplugin.cpp os2lplugin.h
)
target_include_directories(${module_name} PRIVATE
    ../interfaces
)

target_link_libraries(${module_name} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Widgets
)

install(TARGETS ${module_name}
    LIBRARY DESTINATION ${INSTALLROOT}/${PLUGINDIR}
    RUNTIME DESTINATION ${INSTALLROOT}/${PLUGINDIR}
)

if (UNIX AND NOT APPLE)
   install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/org.qlcconsole.QLCConsole.os2l.metainfo.xml"
           DESTINATION ${METAINFODIR})
endif()

if(NOT ANDROID AND NOT IOS)
    if(NOT QLC_NO_TESTS)
        add_subdirectory(test)
    endif()
endif()
