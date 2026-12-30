# Two computers, one show (twodesks.py says how to run it): opt-in, never in
# the gate. A module of its own, loaded into the app: nothing of it is in the app.
add_library(twodesks_desk MODULE desk.cpp)

target_link_libraries(twodesks_desk PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    ${CMAKE_DL_LIBS}
)
