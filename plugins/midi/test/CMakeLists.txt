add_executable(midi_test WIN32 MACOSX_BUNDLE
    ../../interfaces/qlcioplugin.cpp ../../interfaces/qlcioplugin.h
    ../src/common/midiprotocol.cpp ../src/common/midiprotocol.h
    ../src/common/midimtcdecoder.cpp ../src/common/midimtcdecoder.h
    ../src/common/midisysexassembler.cpp ../src/common/midisysexassembler.h
    # The plugin itself, over boards that are not there.
    ../../../engine/src/qlcfile.cpp ../../../engine/src/qlcfile.h
    ../src/common/midiplugin.cpp ../src/common/midiplugin.h
    ../src/common/configuremidiplugin.cpp ../src/common/configuremidiplugin.h ../src/common/configuremidiplugin.ui
    ../src/common/mididevice.cpp ../src/common/mididevice.h
    ../src/common/midienumerator.h ../src/common/midilocks.h
    ../src/common/midiinputdevice.cpp ../src/common/midiinputdevice.h
    ../src/common/midioutputdevice.cpp ../src/common/midioutputdevice.h
    ../src/common/miditemplate.cpp ../src/common/miditemplate.h
    fakemidienumerator.cpp fakemidienumerator.h
    midi_test.cpp midi_test.h
)
target_include_directories(midi_test PRIVATE
    ../../interfaces
    ../src/common
    ../../../engine/src
)

target_link_libraries(midi_test PRIVATE
    # Remove: L../src
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Test
)

# MidiPlugin itself, over boards that are not there: the test is its
# MidiEnumerator (midienumerator.h), so no system MIDI is touched.
add_executable(midiplugin_test WIN32 MACOSX_BUNDLE
    ../../interfaces/qlcioplugin.cpp ../../interfaces/qlcioplugin.h
    ../../../engine/src/qlcfile.cpp ../../../engine/src/qlcfile.h
    ../src/common/configuremidiplugin.cpp ../src/common/configuremidiplugin.h ../src/common/configuremidiplugin.ui
    ../src/common/mididevice.cpp ../src/common/mididevice.h
    ../src/common/midienumerator.h ../src/common/midilocks.h
    ../src/common/midiinputdevice.cpp ../src/common/midiinputdevice.h
    ../src/common/midioutputdevice.cpp ../src/common/midioutputdevice.h
    ../src/common/midiplugin.cpp ../src/common/midiplugin.h
    ../src/common/midiprotocol.cpp ../src/common/midiprotocol.h
    ../src/common/midimtcdecoder.cpp ../src/common/midimtcdecoder.h
    ../src/common/midisysexassembler.cpp ../src/common/midisysexassembler.h
    ../src/common/miditemplate.cpp ../src/common/miditemplate.h
    midiplugin_test.cpp midiplugin_test.h
)
target_include_directories(midiplugin_test PRIVATE
    ../../interfaces
    ../../../engine/src
    ../src/common
)
target_link_libraries(midiplugin_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Test
)

# The Linux reader, over an ALSA that is the test itself.
if(UNIX AND NOT APPLE)
    pkg_check_modules(ALSA IMPORTED_TARGET alsa)
    if(ALSA_FOUND)
        add_executable(alsamidi_test
            ../src/common/mididevice.cpp ../src/common/mididevice.h
            ../src/common/midiinputdevice.cpp ../src/common/midiinputdevice.h
            ../src/common/midiprotocol.cpp ../src/common/midiprotocol.h
            ../src/common/midimtcdecoder.cpp ../src/common/midimtcdecoder.h
            ../src/common/midisysexassembler.cpp ../src/common/midisysexassembler.h
            ../src/alsa/alsamidiinputdevice.cpp ../src/alsa/alsamidiinputdevice.h
            ../src/alsa/alsamidiinputthread.cpp ../src/alsa/alsamidiinputthread.h
            ../src/alsa/alsamidiutil.cpp ../src/alsa/alsamidiutil.h
            alsamidi_test.cpp alsamidi_test.h
        )
        target_include_directories(alsamidi_test PRIVATE
            ../../interfaces
            ../../../engine/src
            ../src/common
            ../src/alsa
        )
        target_link_libraries(alsamidi_test PRIVATE
            Qt6::Core
            Qt6::Test
            PkgConfig::ALSA
        )
    endif()
endif()
