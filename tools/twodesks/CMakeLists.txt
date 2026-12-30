# Two computers, one show (twodesks.py says how to run it): opt-in, never in
# the gate. A library of its own, loaded into the app: nothing of it is in the app.
# SHARED, not MODULE: a Mac makes a bundle of that, which can't be loaded this way.
add_library(twodesks_desk SHARED desk.cpp)

target_link_libraries(twodesks_desk PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    ${CMAKE_DL_LIBS}
)
