project(plugins)

# Build every plugin straight into a flat build/plugins/ (no per-plugin
# subdirectory), matching the layout the installed bundle already uses.
# IOPluginCache::load() does a single-level (non-recursive) scan of its
# plugin dir, so a per-plugin subdirectory here means the dev binary finds
# NO output/input plugins at all — every universe patch shows up as "None".
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/plugins)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/plugins)

# MinGW: some plugin tests (artnet_test) link straight against the plugin
# DLL. ld exports every symbol from a DLL automatically -- unless anything in
# it is explicitly dllexport'ed, and Q_PLUGIN_METADATA's entry points are, so
# the test then finds none of the classes it uses. Export them all again.
if(MINGW)
    string(APPEND CMAKE_SHARED_LINKER_FLAGS " -Wl,--export-all-symbols")
    string(APPEND CMAKE_MODULE_LINKER_FLAGS " -Wl,--export-all-symbols")
endif()

# libusb-1.0
pkg_check_modules(LIBUSB_1 IMPORTED_TARGET libusb-1.0)

add_subdirectory(artnet)
add_subdirectory(wled)
add_subdirectory(ddp)
add_subdirectory(E1.31)
add_subdirectory(loopback)
add_subdirectory(osc)
add_subdirectory(os2l)

if(NOT ANDROID AND NOT IOS)
    # Try pkg-config first, but it may fail due to protobuf/abseil dependency issues
    pkg_check_modules(LIBOLA IMPORTED_TARGET libola)
    pkg_check_modules(LIBOLASERVER IMPORTED_TARGET libolaserver)

    # Fallback: manually detect OLA if pkg-config fails but libraries exist
    # (pkg-config often fails due to protobuf/abseil dependency chain issues)
    if(NOT LIBOLA_FOUND OR NOT LIBOLASERVER_FOUND)
        find_library(OLA_LIBRARY NAMES ola PATHS /opt/homebrew/lib /usr/local/lib /opt/local/lib)
        find_library(OLACOMMON_LIBRARY NAMES olacommon PATHS /opt/homebrew/lib /usr/local/lib /opt/local/lib)
        find_library(OLASERVER_LIBRARY NAMES olaserver PATHS /opt/homebrew/lib /usr/local/lib /opt/local/lib)
        # Check for ola/DmxBuffer.h which is a main header in the ola directory
        find_path(OLA_INCLUDE_DIR NAMES ola/DmxBuffer.h PATHS /opt/homebrew/include /usr/local/include /opt/local/include)

        if(OLA_LIBRARY AND OLACOMMON_LIBRARY AND OLASERVER_LIBRARY AND OLA_INCLUDE_DIR)
            message(STATUS "OLA found via fallback detection:")
            message(STATUS "  OLA library: ${OLA_LIBRARY}")
            message(STATUS "  OLA common: ${OLACOMMON_LIBRARY}")
            message(STATUS "  OLA server: ${OLASERVER_LIBRARY}")
            message(STATUS "  OLA include: ${OLA_INCLUDE_DIR}")
            set(LIBOLA_FOUND TRUE)
            set(LIBOLASERVER_FOUND TRUE)
            set(LIBOLA_INCLUDE_DIRS ${OLA_INCLUDE_DIR})
            set(LIBOLASERVER_INCLUDE_DIRS ${OLA_INCLUDE_DIR})
            get_filename_component(OLA_LIBRARY_DIR ${OLA_LIBRARY} DIRECTORY)
            set(LIBOLA_LIBRARY_DIRS ${OLA_LIBRARY_DIR})
            set(LIBOLASERVER_LIBRARY_DIRS ${OLA_LIBRARY_DIR})
            set(LIBOLA_LIBRARIES ${OLA_LIBRARY} ${OLACOMMON_LIBRARY})
            set(LIBOLASERVER_LIBRARIES ${OLASERVER_LIBRARY})
        else()
            message(STATUS "OLA fallback detection failed:")
            message(STATUS "  OLA_LIBRARY: ${OLA_LIBRARY}")
            message(STATUS "  OLACOMMON_LIBRARY: ${OLACOMMON_LIBRARY}")
            message(STATUS "  OLASERVER_LIBRARY: ${OLASERVER_LIBRARY}")
            message(STATUS "  OLA_INCLUDE_DIR: ${OLA_INCLUDE_DIR}")
        endif()
    endif()

    add_subdirectory(dmxusb)
    add_subdirectory(peperoni)
    add_subdirectory(udmx)
    add_subdirectory(midi)
    add_subdirectory(enttecwing)
    add_subdirectory(hid)
if(UNIX AND NOT APPLE)
    add_subdirectory(dmx4linux)
endif()
if(NOT WIN32)
    add_subdirectory(velleman)
endif()
if(NOT WIN32 AND NOT APPLE)
    add_subdirectory(spi)
endif()
# OLA plugin needs C++14 due to OLA library using deprecated std::auto_ptr
# The CMakeLists.txt in ola/ sets CXX_STANDARD to 14 for this plugin only
if(UNIX AND ${LIBOLA_FOUND} AND ${LIBOLASERVER_FOUND})
    add_subdirectory(ola)
endif()

#    add_subdirectory(uart)
#    add_subdirectory(gpio)
endif()
