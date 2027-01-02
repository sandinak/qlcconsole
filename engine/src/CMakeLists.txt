set(module_name "qlcplusengine")

include(../../variables.cmake)

add_library(${module_name} SHARED
    ../../plugins/interfaces/qlcioplugin.cpp ../../plugins/interfaces/qlcioplugin.h
    ../../plugins/interfaces/utils.h
    autosavemanager.cpp autosavemanager.h
    avolitesd4parser.cpp avolitesd4parser.h
    bus.cpp bus.h
    capturemanager.cpp capturemanager.h
    channelmodifier.cpp channelmodifier.h
    channelsgroup.cpp channelsgroup.h
    chaser.cpp chaser.h
    chaseraction.h
    chaserrunner.cpp chaserrunner.h
    chaserstep.cpp chaserstep.h
    collection.cpp collection.h
    cue.cpp cue.h
    cuestack.cpp cuestack.h
    dmxdumpfactoryproperties.cpp dmxdumpfactoryproperties.h
    dmxsource.h
    doc.cpp doc.h
    efx.cpp efx.h
    efxfixture.cpp efxfixture.h
    fadechannel.cpp fadechannel.h
    fadeshape.h
    palettefade.h
    fixture.cpp fixture.h
    fixturepower.cpp fixturepower.h
    powerlimiter.cpp powerlimiter.h
    groupmasters.cpp groupmasters.h
    shutterautoopen.cpp shutterautoopen.h
    stroberange.cpp stroberange.h
    showwebaccess.cpp showwebaccess.h
    blackoutkeyguard.cpp blackoutkeyguard.h
    controlmap.cpp controlmap.h controlmapjobs.cpp
    deskrecord.cpp deskrecord.h
    surfacelayout.cpp surfacelayout.h
    surfacelamps.cpp surfacelamps.h
    surfaceratings.cpp surfaceratings.h
    spotterstatus.cpp spotterstatus.h
    p1mscreen.cpp p1mscreen.h
    cuescreen.cpp cuescreen.h
    opendecklink.cpp opendecklink.h
    surfacesetup.cpp surfacesetup.h
    surfaceboardlog.cpp surfaceboardlog.h
    boardlogfile.cpp boardlogfile.h
    hazardrecord.cpp hazardrecord.h
    hazardsenttoday.cpp hazardsenttoday.h
    surfaceautopatch.cpp surfaceautopatch.h
    pageset.cpp pageset.h
    surfacepages.cpp surfacepages.h
    editlive.cpp editlive.h
    layerrides.cpp layerrides.h
    grandmasterpickup.h
    encoderbank.cpp encoderbank.h
    boardtransport.cpp boardtransport.h boardtransportlamps.cpp boardtransportedit.cpp boardtransportstate.cpp boardtransportlevels.cpp boardtransportspeed.cpp boardtransportvpots.cpp boardtransporthits.cpp boardtransportmoves.cpp boardtransportmeters.cpp boardtransporttyping.cpp
    encoderattributes.cpp encoderattributes.h
    showoperate.cpp showoperate.h
    hitbuttons.cpp hitbuttons.h
    crewcalls.cpp crewcalls.h
    liveinputs.cpp liveinputs.h
    oscvalues.cpp oscvalues.h
    voicelights.cpp voicelights.h
    readycheck.cpp readycheck.h
    stagemachines.cpp stagemachines.h
    teachingsettings.cpp teachingsettings.h
    showreview.cpp showreview.h showreviewcontext.h showreviewfixes.cpp
    showreviewchecks.cpp showreviewcuechecks.cpp showreviewmovechecks.cpp showreviewzonechecks.cpp
    showreviewvcchecks.cpp showreviewvenuechecks.cpp showreviewblockingchecks.cpp
    placementcheck.cpp placementcheck.h
    vcindex.cpp vcindex.h
    showreviewcli.cpp showreviewcli.h
    operationregistry.cpp operationregistry.h
    lightkind.cpp lightkind.h
    configimport.cpp configimport.h
    teachinglog.cpp teachinglog.h
    teachingglossary.cpp teachingglossary.h
    outputrulekeeper.cpp outputrulekeeper.h
    fixturegroup.cpp fixturegroup.h
    gellibrary.cpp gellibrary.h
    function.cpp function.h
    genericdmxsource.cpp genericdmxsource.h
    genericfader.cpp genericfader.h
    gradient.cpp gradient.h
    faderpickup.cpp faderpickup.h
    grandmaster.cpp grandmaster.h
    grouphead.cpp grouphead.h
    inputoutputmap.cpp inputoutputmap.h
    inputslots.cpp
    patchundo.cpp patchundo.h
    hazardfastpath.h
    hazardinputtap.cpp hazardinputtap.h
    showclock.cpp showclock.h
    inputpatch.cpp inputpatch.h
    iodeferral.cpp iodeferral.h
    ioplugincache.cpp ioplugincache.h
    keypadparser.cpp keypadparser.h
    mastertimer.cpp mastertimer.h
    systemprobe.cpp systemprobe.h
    monitorproperties.cpp monitorproperties.h
    networkreport.cpp networkreport.h
    patchlabels.cpp patchlabels.h
    changejournal.cpp changejournal.h
    paletteops.cpp paletteops.h
    palettenaming.cpp palettenaming.h
    patchlist.cpp patchlist.h
    cuesheet.cpp cuesheet.h
    phonesheet.cpp phonesheet.h
    cueresume.cpp cueresume.h
    xlsxwriter.cpp xlsxwriter.h
    csvfield.h
    speedmasters.cpp speedmasters.h
    showcontrol.cpp showcontrol.h
    showtreecommand.cpp showtreecommand.h
    showtreecommandcopy.cpp
    showtreecommandsongs.cpp
    showtreecommandput.cpp
    showtreecommandcues.cpp
    showtreecompletion.cpp
    commandform.cpp commandform.h
    showtreecommandpage.cpp
    showtreecommandlights.cpp
    showtreecommandpath.cpp
    showtreecommandsure.cpp
    showtreecommandeffects.cpp
    showtreecommandtyped.cpp
    showtreecommandtry.cpp
    showtreecommandchange.cpp
    shareddimmer.h
    showtreecontroller.cpp showtreecontroller.h
    showtreereplay.cpp
    showtreetry.cpp
    showtreebridge.cpp
    showtreeconvert.cpp
    showtreelooks.cpp
    showtreepresses.cpp
    showtreehits.cpp
    showtreeblocking.cpp
    showtreemoves.cpp
    showtreeproductions.cpp
    showtreesubcues.cpp
    showtreesubcueconvert.cpp
    showtreesections.cpp
    showtreetrackops.cpp
    showtreescript.cpp
    showtreenotes.cpp showtreenotes.h
    callingscript.cpp callingscript.h
    showtreetimecode.cpp
    showtreenumbering.cpp
    showtreerunner.cpp showtreebusk.cpp
    showtreereusable.cpp
    showtreemodel.cpp showtreemodel.h
    spreadlayer.cpp spreadlayer.h
    mirrorpairs.cpp mirrorpairs.h
    linecurve.cpp linecurve.h
    areacover.cpp areacover.h
    linespread.cpp linespread.h
    networktopology.cpp networktopology.h
    powerdistribution.cpp powerdistribution.h
    venue.cpp venue.h
    aimsolver.cpp aimsolver.h
    panturn.cpp panturn.h
    freerotation.cpp freerotation.h
    colourmatch.cpp colourmatch.h
    colourmix.cpp colourmix.h
    beamlanding.cpp beamlanding.h
    beamocclusion.cpp beamocclusion.h
    betweenframes.cpp betweenframes.h
    lightmap.cpp lightmap.h
    stageplatform.cpp stageplatform.h
    nolightzone.cpp nolightzone.h
    housearea.cpp housearea.h
    pipe.cpp pipe.h
    scenery.cpp scenery.h
    stockqlccheck.cpp stockqlccheck.h
    gobolibrary.cpp gobolibrary.h
    fixtureglass.cpp fixtureglass.h
    headlayout.cpp headlayout.h
    righeads.cpp righeads.h
    fountain.cpp fountain.h
    pixelpath.cpp pixelpath.h
    hanger.cpp hanger.h
    wledfixture.cpp wledfixture.h
    fixturerest.cpp fixturerest.h
    scenetransition.cpp scenetransition.h
    fixturedefcheck.cpp fixturedefcheck.h
    networkgearcatalog.cpp networkgearcatalog.h
    stand.cpp stand.h
    tower.cpp tower.h
    performerfill.cpp performerfill.h
    stagepoints.cpp stagepoints.h
    stagetarget.cpp stagetarget.h
    candleremote.cpp candleremote.h
    presses.cpp presses.h
    heldprops.cpp heldprops.h
    blocking.cpp blocking.h
    truss.cpp truss.h
    networkroute.cpp networkroute.h
    rignetwork.cpp rignetwork.h
    outputpatch.cpp outputpatch.h
    patchplanner.cpp patchplanner.h
    structureduplicate.cpp structureduplicate.h
    deletedrig.cpp deletedrig.h
    qlccapability.cpp qlccapability.h
    qlcchannel.cpp qlcchannel.h
    qlcclipboard.cpp qlcclipboard.h
    legacysettings.cpp legacysettings.h
    qlcfile.cpp qlcfile.h
    hazardmarks.cpp hazardmarks.h
    qlcfixturedef.cpp qlcfixturedef.h
    qlcfixturedefcache.cpp qlcfixturedefcache.h
    qlcfixturehead.cpp qlcfixturehead.h
    qlcfixturemode.cpp qlcfixturemode.h
    qlci18n.cpp qlci18n.h
    qlcinputchannel.cpp qlcinputchannel.h
    qlcinputfeedback.cpp qlcinputfeedback.h
    qlcinputprofile.cpp qlcinputprofile.h
    qlcinputsource.cpp qlcinputsource.h
    qlcmodifierscache.cpp qlcmodifierscache.h
    qlcpalette.cpp qlcpalette.h
    measurementunits.cpp measurementunits.h
    qlcphysical.cpp qlcphysical.h
    qlcpoint.cpp qlcpoint.h
    qxwimporter.cpp qxwimporter.h
    eosasciiparser.cpp eosasciiparser.h
    eosfixturemapper.cpp eosfixturemapper.h
    eosimporter.cpp eosimporter.h
    eosmagicsheetparser.cpp eosmagicsheetparser.h
    rgbalgorithm.cpp rgbalgorithm.h
    rgbaudio.cpp rgbaudio.h
    rgbimage.cpp rgbimage.h
    rgbmatrix.cpp rgbmatrix.h
    rgbplain.cpp rgbplain.h
    rgbscriptproperty.h
    rgbscriptscache.cpp rgbscriptscache.h
    rgbtext.cpp rgbtext.h
    programmerflasher.cpp programmerflasher.h
    highlighteffect.cpp highlighteffect.h
    testchannels.cpp testchannels.h
    focussession.cpp focussession.h
    followspotdrive.cpp followspotdrive.h
    floorfollow.cpp floorfollow.h
    lightcatch.cpp lightcatch.h
    stagebeams.cpp stagebeams.h
    focusobservation.cpp focusobservation.h
    followspotframing.cpp followspotframing.h
    followspotmover.cpp followspotmover.h
    followspotoperator.cpp followspotoperator.h
    focuscalls.cpp focuscalls.h
    fixturegroupusage.cpp fixturegroupusage.h
    focuscallcue.cpp focuscallcue.h
    venuecorrections.cpp venuecorrections.h
    venuerig.cpp venuerig.h
    venueimport.cpp venueimport.h
    rigowner.cpp rigowner.h
    houserole.cpp houserole.h
    focusreport.cpp focusreport.h
    controllerscheme.cpp controllerscheme.h
    refinesession.cpp refinesession.h
    refinescene.cpp
    boardcueedit.cpp boardcueedit.h
    controllerkeepalive.cpp controllerkeepalive.h
    controllerjobs.cpp controllerjobs.h
    gamepadrole.cpp gamepadrole.h
    padnames.cpp padnames.h
    padrun.cpp padrun.h
    touchpadgesture.cpp touchpadgesture.h
    touchswipe.cpp touchswipe.h
    padtriggers.cpp padtriggers.h
    parkeffect.cpp parkeffect.h
    outputlayer.cpp outputlayer.h
    whyon.cpp whyon.h
    markeffect.cpp markeffect.h
    cueoutput.cpp cueoutput.h
    cuelookahead.cpp cuelookahead.h
    markplanner.cpp markplanner.h
    movespeed.cpp movespeed.h
    controlsurface.h
    controlsurfaceengine.cpp controlsurfaceengine.h
    lastlookeffect.cpp lastlookeffect.h
    effectscript.cpp effectscript.h
    scriptwatch.cpp scriptwatch.h
    effectscriptcache.cpp effectscriptcache.h
    lookstackcheck.cpp lookstackcheck.h
    effectfile.cpp effectfile.h
    effectpresetcache.cpp effectpresetcache.h
    qlcbundle.cpp qlcbundle.h
    bundlecache.cpp bundlecache.h
    effectinstance.cpp effectinstance.h
    matriximage.cpp matriximage.h
    effectscriptrunner.cpp effectscriptrunner.h
    blindeffects.cpp blindeffects.h
    showembedding.cpp showembedding.h
    fixturedefupdates.cpp fixturedefupdates.h
    fixtureindex.cpp fixtureindex.h
    programmercontroller.cpp programmercontroller.h
    selectionshape.cpp selectionshape.h
    lightsasgroup.cpp lightsasgroup.h
    scene.cpp scene.h
    scenevalue.cpp scenevalue.h
    scriptwrapper.h
    sequence.cpp sequence.h
    show.cpp show.h
    showsongtempo.cpp showsongtempo.h
    showfunction.cpp showfunction.h
    timecodesource.cpp timecodesource.h
    timecodecues.cpp timecodecues.h
    timelinecues.cpp timelinecues.h
    cuelistclip.cpp cuelistclip.h
    rehearsal.cpp rehearsal.h
    rehearsalrun.cpp rehearsalrun.h
    timecodeanchors.cpp timecodeanchors.h
    midimarkers.cpp midimarkers.h
    ltcdecoder.cpp ltcdecoder.h
    ltcreceiver.cpp ltcreceiver.h
    showrunner.cpp showrunner.h
    track.cpp track.h
    universe.cpp universe.h
    video.cpp video.h
)
# The surface map's layouts (SurfaceLayout), built in.
qt_add_resources(qlcplusengine_layout_files "surfacelayouts.qrc")
target_sources(${module_name} PRIVATE ${qlcplusengine_layout_files})
# The gel swatch books (GelLibrary), built in.
qt_add_resources(qlcplusengine_gel_files "gels.qrc")
target_sources(${module_name} PRIVATE ${qlcplusengine_gel_files})

target_include_directories(${module_name} PUBLIC
    ../../plugins/interfaces
    ../audio/src
)

target_link_libraries(${module_name} PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Multimedia
    Qt6::Network
)

target_link_libraries(${module_name} PRIVATE qlcplusaudio)

if(NOT ANDROID AND NOT IOS)
    target_include_directories(${module_name} PUBLIC ../../hotplugmonitor/src)
    target_link_libraries(${module_name} PUBLIC hotplugmonitor)
    target_link_directories(${module_name} PUBLIC ${CMAKE_CURRENT_BINARY_DIR}/../../hotplugmonitor/src)
endif()

if(UNIX AND NOT ANDROID AND NOT IOS AND NOT APPLE)
    target_link_libraries(${module_name} PUBLIC asound)
endif()

if(UNIX)
    target_sources(${module_name} PRIVATE mastertimer-unix.cpp mastertimer-unix.h)
endif()

if(WIN32)
    target_sources(${module_name} PRIVATE mastertimer-win32.cpp mastertimer-win32.h)
    target_include_directories(${module_name} PUBLIC /)

    target_link_libraries(${module_name} PUBLIC
        Qt6::Widgets
        winmm
        avrt
    )
endif()

if((NOT ANDROID AND NOT IOS) AND (iokit))
    target_link_libraries(${module_name} PUBLIC
        "-framework CoreFoundation"
        "-framework IOKit"
    )
endif()

if(APPLE)
    set_target_properties(${module_name} PROPERTIES
        MACOSX_BUNDLE FALSE
    )
    # ControllerKeepAlive's macOS side: App Nap, sleep/wake, Input Monitoring.
    target_sources(${module_name} PRIVATE controllerkeepalive_mac.mm)
    set_source_files_properties(controllerkeepalive_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    # SystemProbe's macOS side: Low Power Mode, the full-speed activity.
    target_sources(${module_name} PRIVATE systemprobe_mac.mm)
    set_source_files_properties(systemprobe_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(${module_name} PUBLIC
        "-framework AudioToolbox"
        "-framework CoreAudio"
        "-framework CoreFoundation"
    )
    target_link_libraries(${module_name} PRIVATE
        "-framework AppKit"
        "-framework Foundation"
        "-framework IOKit"
    )
endif()

target_sources(${module_name} PRIVATE rgbscriptv4.cpp rgbscriptv4.h)

target_link_libraries(${module_name} PUBLIC Qt6::Qml)

if(qmlui)
    target_sources(${module_name} PRIVATE
        scriptrunner.cpp scriptrunner.h
        scriptv4.cpp scriptv4.h
    )
else()
    target_sources(${module_name} PRIVATE script.cpp script.h)
endif()

if((NOT ANDROID AND NOT IOS) AND (${FFTW3_FOUND}))
    target_compile_definitions(${module_name} PUBLIC HAS_FFTW3)
    target_include_directories(${module_name} PUBLIC ${FFTW3_INCLUDE_DIRS})
    target_link_directories(${module_name} PUBLIC ${FFTW3_LIBRARY_DIRS})
    target_link_libraries(${module_name} PUBLIC ${FFTW3_LIBRARIES})
endif()

set(CONFIGFILE ${CMAKE_SOURCE_DIR}/engine/src/qlcconfig.h)
set(LITERAL_HASH "#")

if(WIN32 OR APPLE OR appimage)
    configure_file(qlcconfig.h.noroot.in ${CONFIGFILE})
elseif(UNIX OR ANDROID OR IOS)
    configure_file(qlcconfig.h.in ${CONFIGFILE})
endif()

set_property(DIRECTORY APPEND PROPERTY ADDITIONAL_MAKE_CLEAN_FILES ${CONFIGFILE})

# MinGW exports every symbol of a DLL by itself only while nothing in it is
# marked dllexport; qlcengine_export.h marks a few classes, so ask for the
# rest explicitly.
if(MINGW)
    target_link_options(${module_name} PRIVATE -Wl,--export-all-symbols)
endif()

install(TARGETS ${module_name}
    LIBRARY DESTINATION ${INSTALLROOT}/${LIBSDIR}
    RUNTIME DESTINATION ${INSTALLROOT}/${LIBSDIR}
)
