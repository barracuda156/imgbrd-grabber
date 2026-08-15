set_directory_properties(PROPERTIES CLEAN_NO_CUSTOM 1) # Don't delete TS files

# Qt4: only compile the shipped .ts into .qm (lrelease). The Qt6 build also re-ran
# lupdate over the sources here ('YourLanguage' regeneration); that is a translator
# workflow step, not a build requirement, and it rewrote source-tree files during
# the build - dropped for the Qt4/package build.
file(GLOB TS_FILES_FOR_QM "*.ts")
include(ListFilterRegex)
listFilterRegex(TS_FILES_FOR_QM "YourLanguage.ts$")

qt4_add_translation(QM_FILES ${TS_FILES_FOR_QM})

add_custom_target(General_translations ALL DEPENDS ${QM_FILES})

# The app resolves translations through savePath() -> <prefix>/share/Grabber/languages
# on every platform; the .app bundle layout is assembled at packaging time (WP5).
install(FILES ${QM_FILES} DESTINATION share/Grabber/languages)
