cmake_minimum_required(VERSION 3.21)

project(Inkwell
    VERSION 0.12.0
    DESCRIPTION "Éditeur de code léger inspiré de Pulsar/Atom"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Type de compilation" FORCE)
endif()

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

option(IK_BUILD_TESTS "Compiler les tests (Qt Test)" ON)
option(IK_LTO "Optimisation à l'édition de liens" OFF)

find_package(Qt6 6.6 REQUIRED COMPONENTS Widgets Network)
find_package(QScintilla REQUIRED)
# Terminal intégré (paquet Debian libqtermwidget-dev).
find_package(qtermwidget6 REQUIRED)
# La cible exportée par Debian réclame libutf8proc.so (paquet -dev non tiré en
# dépendance) ; inutile pour lier une bibliothèque partagée : chemin absent écarté.
get_target_property(_qtw_links qtermwidget6 INTERFACE_LINK_LIBRARIES)
if(_qtw_links)
    set(_qtw_kept)
    foreach(_lib IN LISTS _qtw_links)
        if(TARGET "${_lib}" OR NOT IS_ABSOLUTE "${_lib}" OR EXISTS "${_lib}")
            list(APPEND _qtw_kept "${_lib}")
        endif()
    endforeach()
    set_target_properties(qtermwidget6 PROPERTIES INTERFACE_LINK_LIBRARIES "${_qtw_kept}")
endif()

include(GNUInstallDirs)

# --- Bibliothèque interne : tout sauf main.cpp, partagée avec les tests ------
add_library(inkwell_core STATIC
    src/ai/AiClient.cpp         src/ai/AiClient.h
    src/ai/AiCommenter.cpp      src/ai/AiCommenter.h
    src/ai/AiNoteWriter.cpp     src/ai/AiNoteWriter.h
    src/ai/AiReviewer.cpp       src/ai/AiReviewer.h
    src/app/AiActions.cpp src/app/AiActions.h
    src/app/AppSpace.cpp        src/app/AppSpace.h
    src/app/BackupStore.cpp src/app/BackupStore.h
    src/app/CommandLine.cpp     src/app/CommandLine.h
    src/app/CommandRegistry.cpp src/app/CommandRegistry.h
    src/app/FileActions.cpp    src/app/FileActions.h
    src/app/FileSyncController.cpp src/app/FileSyncController.h
    src/app/GitPages.cpp src/app/GitPages.h
    src/app/HealthCheck.cpp     src/app/HealthCheck.h
    src/app/MarkdownPreview.cpp src/app/MarkdownPreview.h
    src/app/MemoryTrimmer.cpp   src/app/MemoryTrimmer.h
    src/app/KeymapManager.cpp   src/app/KeymapManager.h
    src/app/MainWindow.cpp      src/app/MainWindow.h
    src/app/MessageTime.h
    src/app/RecoveryOffer.cpp   src/app/RecoveryOffer.h
    src/app/SearchController.cpp src/app/SearchController.h
    src/app/SessionStore.cpp src/app/SessionStore.h
    src/app/AgentHost.cpp src/app/AgentHost.h
    src/app/TerminalPage.cpp src/app/TerminalPage.h
    src/ui/SidePages.cpp src/ui/SidePages.h
    src/config/AgentSettings.h
    src/config/AiSettings.h
    src/config/Config.cpp       src/config/Config.h
    src/config/ConfigTemplate.cpp src/config/ConfigTemplate.h
    src/config/JsonText.cpp src/config/JsonText.h
    src/config/Language.cpp src/config/Language.h
    src/config/EditorSettings.h
    src/config/NotebookSettings.h
    src/config/TerminalSettings.h
    src/editor/CodeFont.cpp src/editor/CodeFont.h
    src/editor/Autocomplete.cpp src/editor/Autocomplete.h
    src/editor/EditorAccessibility.cpp  src/editor/EditorAccessibility.h
    src/editor/EditorTab.cpp    src/editor/EditorTab.h
    src/editor/EditorColumns.cpp src/editor/EditorColumns.h
    src/editor/EditorTabs.cpp   src/editor/EditorTabs.h
    src/editor/CodeHighlighter.cpp src/editor/CodeHighlighter.h
    src/editor/LexerFactory.cpp src/editor/LexerFactory.h
    src/editor/LineOps.cpp      src/editor/LineOps.h
    src/editor/MultiCursor.cpp  src/editor/MultiCursor.h
    src/editor/ReindentBlocks.cpp
    src/editor/Reindenter.cpp   src/editor/Reindenter.h
    src/editor/ReindentLevels.cpp
    src/editor/ReindentMarkup.cpp
    src/editor/ReindentRules.h
    src/editor/ReindentScripts.cpp
    src/editor/SearchPattern.cpp src/editor/SearchPattern.h
    src/editor/Snippet.cpp      src/editor/Snippet.h
    src/editor/SnippetLibrary.cpp src/editor/SnippetLibrary.h
    src/editor/SnippetSession.cpp src/editor/SnippetSession.h
    src/editor/SymbolList.cpp   src/editor/SymbolList.h
    src/editor/TextEncoding.cpp src/editor/TextEncoding.h
    src/editor/TextSearch.cpp   src/editor/TextSearch.h
    src/editor/Theme.cpp        src/editor/Theme.h
    src/editor/AppColor.cpp     src/editor/AppColor.h
    src/editor/ThemeCatalog.cpp src/editor/ThemeCatalog.h
    src/git/GitBranches.cpp    src/git/GitBranches.h
    src/git/GitChanges.cpp      src/git/GitChanges.h
    src/git/GitCommand.cpp     src/git/GitCommand.h
    src/git/GitGraphLayout.cpp src/git/GitGraphLayout.h
    src/git/GitGutter.cpp       src/git/GitGutter.h
    src/git/LineDiff.cpp        src/git/LineDiff.h
    src/git/GitLog.cpp         src/git/GitLog.h
    src/git/GitLogModel.cpp    src/git/GitLogModel.h
    src/git/GitShow.cpp        src/git/GitShow.h
    src/git/GitRepository.cpp  src/git/GitRepository.h
    src/git/GitSafety.cpp      src/git/GitSafety.h
    src/lint/LintController.cpp src/lint/LintController.h
    src/lint/LintProblem.h
    src/lint/LintTool.cpp src/lint/LintTool.h
    src/draw/DrawCanvas.cpp src/draw/DrawCanvas.h
    src/draw/DrawElement.cpp src/draw/DrawElement.h
    src/draw/DrawImage.cpp src/draw/DrawImage.h
    src/draw/DrawPage.cpp src/draw/DrawPage.h
    src/draw/DrawRenderer.cpp src/draw/DrawRenderer.h
    src/draw/DrawScene.cpp src/draw/DrawScene.h
    src/draw/HandFont.cpp src/draw/HandFont.h
    src/draw/RoughGenerator.cpp src/draw/RoughGenerator.h
    src/draw/StrokeSmoother.cpp src/draw/StrokeSmoother.h
    src/draw/TextOverlay.cpp src/draw/TextOverlay.h
    src/draw/ToolIcons.cpp src/draw/ToolIcons.h
    src/notebook/BacklinkFinder.cpp src/notebook/BacklinkFinder.h
    src/notebook/DrawingTab.cpp src/notebook/DrawingTab.h
    src/notebook/NoteAiPage.cpp src/notebook/NoteAiPage.h
    src/notebook/NoteRewriter.cpp src/notebook/NoteRewriter.h
    src/notebook/NotebookHost.cpp src/notebook/NotebookHost.h
    src/notebook/PageTab.cpp src/notebook/PageTab.h
    src/notebook/TodoDelegate.cpp src/notebook/TodoDelegate.h
    src/notebook/TodoEditor.cpp src/notebook/TodoEditor.h
    src/notebook/TodoFilterBar.cpp src/notebook/TodoFilterBar.h
    src/notebook/TodoList.cpp src/notebook/TodoList.h
    src/notebook/TodoPage.cpp src/notebook/TodoPage.h
    src/notebook/TodoTab.cpp src/notebook/TodoTab.h
    src/notebook/ArchivePrompts.cpp src/notebook/ArchivePrompts.h
    src/notebook/NotebookArchive.cpp src/notebook/NotebookArchive.h
    src/notebook/NotebookClaim.cpp src/notebook/NotebookClaim.h
    src/notebook/NotebookLocator.cpp src/notebook/NotebookLocator.h
    src/notebook/NotebookNames.cpp src/notebook/NotebookNames.h
    src/notebook/NotebookSpace.cpp src/notebook/NotebookSpace.h
    src/notebook/NotebookTransfer.cpp src/notebook/NotebookTransfer.h
    src/notebook/NewNoteDialog.cpp src/notebook/NewNoteDialog.h
    src/notebook/FrontMatter.cpp src/notebook/FrontMatter.h
    src/notebook/NoteIndex.cpp src/notebook/NoteIndex.h
    src/notebook/NoteLinks.cpp src/notebook/NoteLinks.h
    src/notebook/NoteSaver.cpp src/notebook/NoteSaver.h
    src/notebook/NoteTableFilter.cpp src/notebook/NoteTableFilter.h
    src/notebook/NoteTableModel.cpp src/notebook/NoteTableModel.h
    src/notebook/NoteTableView.cpp src/notebook/NoteTableView.h
    src/notebook/NoteTemplates.cpp src/notebook/NoteTemplates.h
    src/notebook/WikiLinks.cpp src/notebook/WikiLinks.h
    src/opencode/AgentCatalog.cpp src/opencode/AgentCatalog.h
    src/opencode/AgentFile.cpp src/opencode/AgentFile.h
    src/opencode/AgentPage.cpp src/opencode/AgentPage.h
    src/opencode/AgentPanel.cpp src/opencode/AgentPanel.h
    src/opencode/AgentRuns.cpp src/opencode/AgentRuns.h
    src/opencode/AgentSpace.cpp src/opencode/AgentSpace.h
    src/opencode/AgentTerminals.cpp src/opencode/AgentTerminals.h
    src/opencode/AgentTree.cpp src/opencode/AgentTree.h
    src/opencode/NewAgentDialog.cpp src/opencode/NewAgentDialog.h
    src/project/FileIconProvider.cpp src/project/FileIconProvider.h
    src/project/FileSearch.cpp  src/project/FileSearch.h
    src/project/FileTree.cpp    src/project/FileTree.h
    src/project/FileTreeDelegate.cpp src/project/FileTreeDelegate.h
    src/project/GitStatusProxy.cpp src/project/GitStatusProxy.h
    src/project/FileWatcher.cpp src/project/FileWatcher.h
    src/project/ProjectIndex.cpp src/project/ProjectIndex.h
    src/project/SearchHits.h
    src/terminal/ScriptRunner.cpp src/terminal/ScriptRunner.h
    src/terminal/TerminalColorScheme.cpp src/terminal/TerminalColorScheme.h
    src/terminal/TerminalPanel.cpp src/terminal/TerminalPanel.h
    src/ui/AppBar.cpp           src/ui/AppBar.h
    src/ui/AppColorIndicator.cpp src/ui/AppColorIndicator.h
    src/ui/AppColorMenu.cpp     src/ui/AppColorMenu.h
    src/ui/AppButton.cpp        src/ui/AppButton.h
    src/ui/AiIndicator.cpp      src/ui/AiIndicator.h
    src/ui/AiProposalView.cpp   src/ui/AiProposalView.h
    src/ui/AiResultView.cpp     src/ui/AiResultView.h
    src/ui/AppStyle.cpp         src/ui/AppStyle.h
    src/ui/BranchSelector.cpp   src/ui/BranchSelector.h
    src/ui/CommandPalette.cpp   src/ui/CommandPalette.h
    src/ui/DiffView.cpp         src/ui/DiffView.h
    src/ui/DiskChangeBar.cpp    src/ui/DiskChangeBar.h
    src/ui/EditorStatus.cpp     src/ui/EditorStatus.h
    src/ui/FileFinder.cpp       src/ui/FileFinder.h
    src/ui/FuzzyItemDelegate.cpp src/ui/FuzzyItemDelegate.h
    src/ui/FuzzyMatcher.cpp     src/ui/FuzzyMatcher.h
    src/ui/FuzzyPopup.cpp       src/ui/FuzzyPopup.h
    src/ui/FindBar.cpp          src/ui/FindBar.h
    src/ui/GitBranchIndicator.cpp src/ui/GitBranchIndicator.h
    src/ui/GitGraphDelegate.cpp src/ui/GitGraphDelegate.h
    src/ui/GitChangesView.cpp   src/ui/GitChangesView.h
    src/ui/GitGraphView.cpp     src/ui/GitGraphView.h
    src/ui/GoToLine.cpp         src/ui/GoToLine.h
    src/ui/LanguageSelector.cpp src/ui/LanguageSelector.h
    src/ui/DetailHeader.cpp src/ui/DetailHeader.h
    src/ui/PanelButton.cpp src/ui/PanelButton.h
    src/ui/PanelHeader.cpp src/ui/PanelHeader.h
    src/ui/ShortDate.cpp src/ui/ShortDate.h
    src/ui/LintIndicator.cpp src/ui/LintIndicator.h
    src/ui/MarkdownBrowser.cpp  src/ui/MarkdownBrowser.h
    src/ui/MarkdownSource.cpp   src/ui/MarkdownSource.h
    src/ui/MarkdownView.cpp     src/ui/MarkdownView.h
    src/ui/MenuButton.cpp       src/ui/MenuButton.h
    src/ui/NoticeBar.cpp src/ui/NoticeBar.h
    src/ui/PaintedItemDelegate.cpp src/ui/PaintedItemDelegate.h
    src/ui/MemoryIndicator.cpp  src/ui/MemoryIndicator.h
    src/ui/RoundedPanel.cpp     src/ui/RoundedPanel.h
    src/ui/SearchResultDelegate.cpp src/ui/SearchResultDelegate.h
    src/ui/SearchResultsView.cpp src/ui/SearchResultsView.h
    src/ui/SymbolSelector.cpp   src/ui/SymbolSelector.h
    src/ui/StatusItem.cpp       src/ui/StatusItem.h
    src/ui/ThemeIndicator.cpp src/ui/ThemeIndicator.h
    src/ui/ToolTip.cpp          src/ui/ToolTip.h
    resources/draw.qrc
    resources/snippets.qrc
)
target_include_directories(inkwell_core PUBLIC src)
target_link_libraries(inkwell_core PUBLIC Qt6::Widgets Qt6::Network QScintilla::QScintilla qtermwidget6)
target_compile_definitions(inkwell_core PUBLIC
    IK_VERSION="${PROJECT_VERSION}"
    QT_USE_QSTRINGBUILDER)
target_compile_options(inkwell_core PUBLIC -Wall -Wextra -Wpedantic)

# --- Traductions ---------------------------------------------------------------
# Le code est en français ; chaque translations/ik_*.ts est compilé dans le programme (:/i18n).
# Ajouter une langue : son fichier ici, sa ligne dans src/config/Language.cpp.
set(IK_TRANSLATIONS
    translations/ik_en.ts
    translations/ik_es.ts
    translations/ik_de.ts
    translations/ik_it.ts
)
option(IK_REQUIRE_TRANSLATIONS "Échouer si lrelease est absent (paquets publiés)" OFF)
find_program(IK_LRELEASE NAMES lrelease lrelease6 PATHS /usr/lib/qt6/bin NO_DEFAULT_PATH)
find_program(IK_LRELEASE NAMES lrelease6 lrelease-qt6 lrelease)
if(IK_LRELEASE AND IK_TRANSLATIONS)
    set(_ik_qm)
    foreach(_ts IN LISTS IK_TRANSLATIONS)
        get_filename_component(_name "${_ts}" NAME_WE)
        set(_qm "${CMAKE_CURRENT_BINARY_DIR}/${_name}.qm")
        add_custom_command(OUTPUT "${_qm}"
            COMMAND "${IK_LRELEASE}" -silent "${CMAKE_CURRENT_SOURCE_DIR}/${_ts}" -qm "${_qm}"
            DEPENDS "${_ts}" VERBATIM)
        list(APPEND _ik_qm "${_qm}")
    endforeach()
    qt_add_resources(inkwell_core i18n PREFIX "/i18n" BASE "${CMAKE_CURRENT_BINARY_DIR}" FILES ${_ik_qm})
elseif(IK_REQUIRE_TRANSLATIONS)
    message(FATAL_ERROR "lrelease est introuvable : installer qt6-l10n-tools")
elseif(IK_TRANSLATIONS)
    message(WARNING "lrelease est introuvable : Inkwell sera en français seulement (installer qt6-l10n-tools)")
endif()

# --- Exécutable ik ------------------------------------------------------------
add_executable(ik src/main.cpp resources/inkwell.qrc)
target_link_libraries(ik PRIVATE inkwell_core)

if(IK_LTO)
    include(CheckIPOSupported)
    check_ipo_supported(RESULT _ipo_ok)
    if(_ipo_ok)
        set_property(TARGET ik inkwell_core PROPERTY INTERPROCEDURAL_OPTIMIZATION ON)
    endif()
endif()

# --- Tests --------------------------------------------------------------------
if(IK_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# --- Installation -------------------------------------------------------------
install(TARGETS ik RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES resources/inkwell.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
# Police et tracé des dessins : licences à joindre au programme.
install(FILES resources/fonts/Virgil-LICENSE.md resources/licenses/rough-LICENSE.txt
        DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/inkwell/licenses)
install(FILES resources/icons/inkwell.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)

# --- Paquet .deb (cpack) ------------------------------------------------------
# cpack --config build/CPackConfig.cmake -B build/paquet  →  inkwell_X.Y.Z_amd64.deb
# Utilisé par le workflow de publication (.github/workflows/release.yml).
set(CPACK_GENERATOR DEB)
set(CPACK_PACKAGE_NAME inkwell)
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/notpeje/inkwell")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set(CPACK_STRIP_FILES ON)
set(CPACK_INSTALL_DEFAULT_DIRECTORY_PERMISSIONS         # dossiers en 755 quel que soit le umask
    OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "notpeje")
set(CPACK_DEBIAN_PACKAGE_SECTION editors)
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)          # dépendances calculées par dpkg-shlibdeps
# qt6-translations-l10n : boutons des dialogues de Qt dans la langue choisie.
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "qt6-svg-plugins, qt6-translations-l10n, shellcheck")
# ruff : absent de Debian 13, un Recommends ne servirait à rien (voir ik --doctor).
# gnupg : export chiffré du cahier (le cahier lui-même vit sur un disque chiffré, LUKS).
set(CPACK_DEBIAN_PACKAGE_SUGGESTS "ruff, gnupg")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
include(CPack)
