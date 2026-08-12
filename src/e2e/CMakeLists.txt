project(e2e)

find_package(Qt4 REQUIRED QtCore)
set(QT_LIBRARIES Qt4::QtCore)

file(GLOB_RECURSE SOURCES "src/*.cpp")
include_directories("src/" "../lib/src/" "..")

add_executable(${PROJECT_NAME} ${SOURCES})
target_compile_options(${PROJECT_NAME} PRIVATE ${QT4COMPAT_FORCE_INCLUDE})
target_link_libraries(${PROJECT_NAME} ${QT_LIBRARIES} ${LIBS} lib)
