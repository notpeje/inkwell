# Tests Qt Test : un exécutable par fichier tst_*.cpp, tous liés à inkwell_core.
find_package(Qt6 REQUIRED COMPONENTS Test)

function(iw_add_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE inkwell_core Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
    # Pas d'écran nécessaire : plateforme Qt hors écran.
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endfunction()

iw_add_test(tst_commandline)
iw_add_test(tst_editortab)
iw_add_test(tst_editortabs)
iw_add_test(tst_config)
iw_add_test(tst_lexerfactory)
iw_add_test(tst_commandregistry)
iw_add_test(tst_keymapmanager)
iw_add_test(tst_multicursor)
iw_add_test(tst_lineops)
iw_add_test(tst_appstyle)
iw_add_test(tst_memoryindicator)
iw_add_test(tst_fileiconprovider)
