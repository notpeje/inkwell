# FindQScintilla.cmake — recherche de QScintilla compilé pour Qt 6.
#
# QScintilla ne fournit pas toujours de configuration CMake : on cherche
# l'en-tête et la bibliothèque à la main, en partant des dossiers de Qt 6.
#
# Résultats :
#   QScintilla_FOUND
#   QScintilla_INCLUDE_DIR, QScintilla_LIBRARY
#   cible importée QScintilla::QScintilla
#
# Variables d'entrée facultatives : QScintilla_ROOT (préfixe d'installation).

# Dossiers d'en-têtes de Qt 6 (ex. /usr/include/x86_64-linux-gnu/qt6), servent d'indices.
set(_qsci_hints "")
if(TARGET Qt6::Core)
    get_target_property(_qt_core_inc Qt6::Core INTERFACE_INCLUDE_DIRECTORIES)
    foreach(_dir IN LISTS _qt_core_inc)
        if(NOT _dir MATCHES "\\$<")          # on ignore les expressions génératrices
            list(APPEND _qsci_hints "${_dir}" "${_dir}/..")
        endif()
    endforeach()
endif()
if(QT6_INSTALL_PREFIX)
    list(APPEND _qsci_hints "${QT6_INSTALL_PREFIX}/include")
endif()

find_path(QScintilla_INCLUDE_DIR
    NAMES Qsci/qsciscintilla.h
    HINTS ${QScintilla_ROOT} ${_qsci_hints}
    PATH_SUFFIXES include include/qt6 qt6
)

# Noms connus selon les distributions (Debian/Ubuntu, Fedora, Arch, compilation maison).
find_library(QScintilla_LIBRARY
    NAMES qscintilla2_qt6 qscintilla2-qt6 qt6scintilla2 qscintilla2
    HINTS ${QScintilla_ROOT}
    PATH_SUFFIXES lib lib64
)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(QScintilla
    REQUIRED_VARS QScintilla_LIBRARY QScintilla_INCLUDE_DIR
)

if(QScintilla_FOUND AND NOT TARGET QScintilla::QScintilla)
    add_library(QScintilla::QScintilla UNKNOWN IMPORTED)
    set_target_properties(QScintilla::QScintilla PROPERTIES
        IMPORTED_LOCATION "${QScintilla_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${QScintilla_INCLUDE_DIR}"
        # QScintilla est une bibliothèque Qt : ses en-têtes ont besoin de Qt Widgets.
        INTERFACE_LINK_LIBRARIES "Qt6::Widgets"
    )
endif()

mark_as_advanced(QScintilla_INCLUDE_DIR QScintilla_LIBRARY)
unset(_qsci_hints)
