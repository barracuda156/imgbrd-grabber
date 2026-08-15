set_directory_properties(PROPERTIES CLEAN_NO_CUSTOM 1) # Don't delete TS files

file(GLOB TS_FILES "*.ts")

qt4_add_translation(QM_FILES ${TS_FILES})
add_custom_target(tests_translations ALL DEPENDS ${QM_FILES})
