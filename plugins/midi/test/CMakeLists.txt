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
    ../src/common/midienumerator.h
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
