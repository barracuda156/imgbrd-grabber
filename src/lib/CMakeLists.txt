project(lib VERSION ${VERSION})

# Qt4::QtGui required for some classes such as QPixmap; QtScript backs the QJSEngine shim
find_package(Qt4 REQUIRED QtCore QtGui QtNetwork QtScript QtSql QtXml)
set(QT_LIBRARIES Qt4::QtCore Qt4::QtGui Qt4::QtNetwork Qt4::QtScript Qt4::QtSql Qt4::QtXml)

# Optional WebEngine component
if(TARGET Qt6::WebEngineCore)
	set(QT_LIBRARIES ${QT_LIBRARIES} Qt6::WebEngineCore)
	set(USE_WEBENGINE 1)
	add_definitions(-DUSE_WEBENGINE=1)
	message(STATUS "Compiling library with WebEngine support")
else()
	message(STATUS "Compiling library without WebEngine support")
endif()

# Android specials
if(ANDROID)
    find_package(Qt6 COMPONENTS Core CorePrivate REQUIRED)
	set(QT_LIBRARIES ${QT_LIBRARIES} Qt6::CorePrivate)
endif()

# Lexbor: system copy if requested, else the vendored submodule
option(USE_SYSTEM_LEXBOR "Use a system-installed lexbor instead of the vendored copy" OFF)
if(USE_SYSTEM_LEXBOR)
	find_package(Lexbor REQUIRED)
	set(LIBS ${LIBS} ${LEXBOR_LIBRARIES})
	include_directories(${LEXBOR_INCLUDE_DIRS})
else()
	# Its cmake_minimum_required predates 3.5; keep CMake >= 4.0 from rejecting it
	set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
	add_subdirectory(vendor/lexbor)
	set(LIBS ${LIBS} lexbor_static)
	include_directories("vendor/lexbor/source/")
endif()

# qjson4: link the system lib instead of compiling the vendored sources
# (USE_SYSTEM_QJSON4 + QJSON4_PREFIX come from the top-level CMakeLists.txt)
if(USE_SYSTEM_QJSON4)
	set(LIBS ${LIBS} "-L${QJSON4_PREFIX}/lib" -lQJson4)
endif()

include(ListFilterRegex)
file(GLOB_RECURSE SOURCES "src/*.cpp" "vendor/*.cpp" "vendor/*.c")
listFilterRegex(SOURCES "vendor/lexbor/")
if(USE_SYSTEM_QJSON4)
	listFilterRegex(SOURCES "vendor/qjson4/")
endif()
include_directories("src/" ".")

if(WIN_FILE_PROPS)
	set(LIBS ${LIBS} propsys)
else()
	listFilterRegex(SOURCES "windows-file-property.*")
	listFilterRegex(SOURCES "windows-url-protocol.*")
endif()

# Moc + resources: no AUTOMOC/AUTORCC (see the note in the top-level
# CMakeLists.txt), so run moc over every header (a no-op on the ones without
# Q_OBJECT/Q_GADGET) and rcc over the resource file explicitly. vendor/ has
# real Q_OBJECT headers too (ganalytics.h, qcustomnetworkreply.h), just not
# lexbor's (a plain C library, and hundreds of headers not worth moc'ing).
file(GLOB_RECURSE MOC_HEADERS "src/*.h" "vendor/*.h")
listFilterRegex(MOC_HEADERS "vendor/lexbor/")
if(USE_SYSTEM_QJSON4)
	listFilterRegex(MOC_HEADERS "vendor/qjson4/")
endif()
QT4_WRAP_CPP(MOC_SOURCES ${MOC_HEADERS})
QT4_ADD_RESOURCES(RCC_SOURCES "resources/certs.qrc")
set(SOURCES ${SOURCES} ${MOC_SOURCES} ${RCC_SOURCES})

# functor-slot.cpp defines its Q_OBJECT classes internally (not in a header)
# and self-includes its own moc output (#include "functor-slot.moc") -
# QT4_WRAP_CPP only handles headers, so this one needs QT4_GENERATE_MOC
# (fixed output name matching the #include) plus an explicit compile-time
# dependency, since the .moc is included rather than compiled as its own TU.
QT4_GENERATE_MOC("src/functor-slot.cpp" "functor-slot.moc")
set_source_files_properties("src/functor-slot.cpp" PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/functor-slot.moc")

# vendor/ganalytics.cpp has the same self-included-.moc pattern (its Q_OBJECT
# GAnalytics::Private class is defined in the .cpp, not a header).
QT4_GENERATE_MOC("vendor/ganalytics.cpp" "ganalytics.moc")
set_source_files_properties("vendor/ganalytics.cpp" PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/ganalytics.moc")

add_library(${PROJECT_NAME} STATIC ${SOURCES})
target_compile_options(${PROJECT_NAME} PRIVATE ${QT4COMPAT_FORCE_INCLUDE})
target_link_libraries(${PROJECT_NAME} qt4compat ${QT_LIBRARIES} ${LIBS})

# Pre-compiled header
if(USE_PCH)
	cotire(${PROJECT_NAME})
endif()

# Tests
add_subdirectory(tests)
