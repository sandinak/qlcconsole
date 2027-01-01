add_library(audiodecoderstub SHARED)
target_sources(audiodecoderstub PRIVATE
    ../../audio/src/audiodecoder.cpp ../../audio/src/audiodecoder.h
    ../../audio/src/audioparameters.cpp ../../audio/src/audioparameters.h
    audiodecoderstub.h
)
target_include_directories(audiodecoderstub PRIVATE
    ../../audio/src
)

target_link_libraries(audiodecoderstub PRIVATE
    Qt6::Core
    Qt6::Gui
)
