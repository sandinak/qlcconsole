# A bench build's names (docs/dev/BENCH_APP.md), with and without
# QLC_BENCH_SUFFIX: variables.cmake's qlc_bench_names() run here both ways,
# into this test's own header, beside the names this build was made with.
if(APPLE)
    set(BN_USERDIR "Library/Application Support/qlcconsole")
elseif(WIN32)
    set(BN_USERDIR "qlcconsole")
else()
    set(BN_USERDIR ".qlcconsole")
endif()
qlc_bench_names(BN_ON "xtbench" "X-Touch bench" "${BN_USERDIR}")
qlc_bench_names(BN_DEF "xtbench" "" "${BN_USERDIR}")
qlc_bench_names(BN_OFF "" "" "${BN_USERDIR}")
configure_file(benchnames.h.in ${CMAKE_CURRENT_BINARY_DIR}/benchnames.h)

add_executable(benchnames_test WIN32
    benchnames_test.cpp
)
target_include_directories(benchnames_test PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}
    ../../../plugins/interfaces
    ../../src
)
target_link_libraries(benchnames_test PRIVATE
    Qt6::Core
    Qt6::Test
    qlcplusengine
)
