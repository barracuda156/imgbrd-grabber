project(cli VERSION ${VERSION})

add_definitions(-DCLI=1)

find_package(Qt4 REQUIRED QtCore QtGui QtNetwork)
set(QT_LIBRARIES Qt4::QtCore Qt4::QtGui Qt4::QtNetwork)

file(GLOB_RECURSE SOURCES "src/*.cpp" "vendor/*.cpp")
include_directories("src/" "../lib/src/" ".." "." "vendor/qcommandlineparser/")

# Moc: no AUTOMOC (see the note in the top-level CMakeLists.txt), so run it
# explicitly over every header (a no-op on the ones without Q_OBJECT/Q_GADGET).
file(GLOB_RECURSE MOC_HEADERS "src/*.h")
QT4_WRAP_CPP(MOC_SOURCES ${MOC_HEADERS})
set(SOURCES ${SOURCES} ${MOC_SOURCES})

# CLI library (to be included in the CLI executable)
add_library(${PROJECT_NAME}-lib STATIC ${SOURCES})
target_compile_options(${PROJECT_NAME}-lib PRIVATE ${QT4COMPAT_FORCE_INCLUDE})
target_link_libraries(${PROJECT_NAME}-lib ${QT_LIBRARIES} ${LIBS})

# CLI executable
add_executable(${PROJECT_NAME} ${SOURCES})
target_compile_options(${PROJECT_NAME} PRIVATE ${QT4COMPAT_FORCE_INCLUDE})
target_link_libraries(${PROJECT_NAME} ${QT_LIBRARIES} ${LIBS} lib)
set_target_properties(${PROJECT_NAME} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/cli/$<0:>" OUTPUT_NAME "Grabber-cli")
install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION bin)

# Tests
add_subdirectory(tests)
