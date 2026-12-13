# Tests Qt Test : un exécutable par fichier tst_*.cpp, tous liés à inkwell_core.
find_package(Qt6 REQUIRED COMPONENTS Test)

function(ik_add_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE inkwell_core Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
    # Pas d'écran nécessaire : plateforme Qt hors écran.
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endfunction()

ik_add_test(tst_commandline)
ik_add_test(tst_editortab)
ik_add_test(tst_editortabs)
ik_add_test(tst_config)
ik_add_test(tst_lexerfactory)
ik_add_test(tst_commandregistry)
ik_add_test(tst_keymapmanager)
ik_add_test(tst_multicursor)
ik_add_test(tst_lineops)
ik_add_test(tst_appstyle)
ik_add_test(tst_memoryindicator)
ik_add_test(tst_fileiconprovider)
ik_add_test(tst_textsearch)
ik_add_test(tst_findbar)
ik_add_test(tst_searchpattern)
ik_add_test(tst_filesearch)
ik_add_test(tst_searchresults)
ik_add_test(tst_searchcontroller)
ik_add_test(tst_fuzzymatcher)
ik_add_test(tst_projectindex)
ik_add_test(tst_fuzzyfinder)
ik_add_test(tst_languageselector)
ik_add_test(tst_filewatcher)
ik_add_test(tst_install)
# L'installation testée est celle du dossier de compilation courant.
target_compile_definitions(tst_install PRIVATE
    IK_BUILD_DIR="${CMAKE_BINARY_DIR}"
    IK_CMAKE="${CMAKE_COMMAND}")
