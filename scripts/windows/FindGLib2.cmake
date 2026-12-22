# Private MSVC shared GLib installation produced by soundfont.py.
set(GLib2_VERSION 2.84.4)
foreach(component glib gthread)
    find_library(${component}_import NAMES ${component}-2.0
        PATHS "${CMAKE_INSTALL_PREFIX}/lib" NO_DEFAULT_PATH REQUIRED)
    add_library(GLib2::${component}-2 UNKNOWN IMPORTED)
    set_target_properties(GLib2::${component}-2 PROPERTIES
        IMPORTED_LOCATION "${${component}_import}"
        INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_INSTALL_PREFIX}/include/glib-2.0;${CMAKE_INSTALL_PREFIX}/lib/glib-2.0/include")
endforeach()
set(GLib2_FOUND TRUE)
