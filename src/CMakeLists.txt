cmake_minimum_required(VERSION 3.5)

enable_testing()

set(CMAKE_INCLUDE_CURRENT_DIR ON)
# AUTOMOC/AUTOUIC/AUTORCC don't work reliably against the vendored Qt4 CMake
# support (confirmed on a real build) - moc/uic/rcc are invoked explicitly via
# QT4_WRAP_CPP/QT4_WRAP_UI/QT4_ADD_RESOURCES in each target's CMakeLists.txt
# instead, same as any pre-AUTOMOC-era Qt4 CMake project.
set(CMAKE_AUTOMOC OFF)
set(CMAKE_AUTOUIC OFF)
set(CMAKE_AUTORCC OFF)
set(ignoreMe "${QT_QMAKE_EXECUTABLE}") # Ignore "Manually-specified variables were not used by the project" warnings
set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake/")

# Use C++ 14 standard (Catch2 v3 and gui already require 14; Qt4 headers are fine with it)
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Enable more compiler warnings
if(MSVC OR CMAKE_CXX_COMPILER MATCHES "cl\\.exe")
	if(CMAKE_CXX_FLAGS MATCHES "/W[0-4]")
		string(REGEX REPLACE "/W[0-4]" "/W4" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
	else()
		set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /W4")
	endif()
	set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /wd4714 /wd4127 /wd4005 /wd4251") # Suppress some warnings
elseif(CMAKE_COMPILER_IS_GNUCC OR CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER MATCHES "g\\+\\+\\.exe")
	set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -pedantic")
endif()

# Enable tracing compiler flags
if(TRACE)
	message(STATUS "Configuring with tracing flags")
	if(CMAKE_COMPILER_IS_GNUCC OR CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER MATCHES "g\\+\\+\\.exe")
		set(LEXBOR_OPTIMIZATION_LEVEL "-O0")
		set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fno-omit-frame-pointer -O0")
		set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fno-omit-frame-pointer -O0")
	endif()
endif()

if((NOT DEFINED VERSION) OR ((DEFINED NIGHTLY) AND (NIGHTLY MATCHES "1")))
	set(VERSION "7.14.0")
else()
	string(REGEX REPLACE "^v" "" VERSION "${VERSION}")
endif()
project(Grabber VERSION ${VERSION})

if(NOT DEFINED VERSION_PLATFORM)
	if(CMAKE_SYSTEM_PROCESSOR MATCHES "[aA][mM][dD]64|x86_64")
		set(VERSION_PLATFORM "x64")
	elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^ppc|^powerpc")
		set(VERSION_PLATFORM "ppc")
	else()
		set(VERSION_PLATFORM "x86")
	endif()
endif()
set(USE_SSL 1)

# Nightly version settings
if((DEFINED NIGHTLY) AND (NIGHTLY MATCHES "1"))
	add_definitions(-DNIGHTLY=1)
	add_definitions(-DNIGHTLY_COMMIT="${COMMIT}")
	message(STATUS "Configuring nightly with commit '${COMMIT}'")
endif()

# Android settings
set(ANDROID_APP_NAME ${PROJECT_NAME})
set(ANDROID_APP_VERSION_NAME ${VERSION})
set(ANDROID_APP_VERSION_CODE 1)
set(ANDROID_APP_PACKAGE_NAME "org.bionus.grabber")
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE BOTH)

message(STATUS "Configuring for version '${VERSION}'")
message(STATUS "Configuring for platform '${VERSION_PLATFORM}' (${CMAKE_SYSTEM_PROCESSOR})")

add_definitions(-DVERSION="${VERSION}")
add_definitions(-DVERSION_PLATFORM="${VERSION_PLATFORM}")
add_definitions(-DPROJECT_WEBSITE_URL="https://www.bionus.org/imgbrd-grabber")
add_definitions(-DPROJECT_GITHUB_URL="https://github.com/Bionus/imgbrd-grabber")
add_definitions(-DSOURCE_ISSUES_URL="https://raw.githubusercontent.com/wiki/Bionus/imgbrd-grabber/SourceIssues.md")
add_definitions(-DPREFIX="${CMAKE_INSTALL_PREFIX}")

# SSL
# On macOS the app must NOT link OpenSSL itself: Qt4's QtNetwork loads its own
# copy for TLS, and a second generation in the same process (e.g. app linking
# openssl3 while qt4-mac uses openssl11) corrupts the heap. The only two
# direct users (oauth2-login.cpp's sha256, the QRandomGenerator shim) use
# CommonCrypto / /dev/urandom there instead.
if(USE_SSL AND (NOT ANDROID) AND (NOT APPLE))
	message(STATUS "Compiling with SSL support")
	find_package(OpenSSL REQUIRED)
	if (OPENSSL_FOUND)
		message(STATUS "OpenSSL version: ${OPENSSL_VERSION}")
		message(STATUS "OpenSSL include dir: ${OPENSSL_INCLUDE_DIR}")
		message(STATUS "OpenSSL libraries: ${OPENSSL_LIBRARIES}")
		include_directories(${OPENSSL_INCLUDE_DIR})
		list(APPEND LIBS ${OPENSSL_LIBRARIES})
	endif()
endif()

# Enable code coverage on GCC
if(DEFINED ENV{COVERAGE})
	if(CMAKE_COMPILER_IS_GNUCXX)
		message(STATUS "Compiling with code coverage")
		include(cmake/CodeCoverage.cmake)
		setup_target_for_coverage(coverage tests coverage)
		setup_target_for_coverage(coverage-gui tests-gui coverage-gui)
		set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g -O0 --coverage")
	else()
		message(WARNING "Coverage not enabled because of compiler")
	endif()
endif()

# Pre-compiled headers
if(NOT DEFINED USE_PCH)
	set(USE_PCH 0)
endif()
if(USE_PCH)
	include(cotire/CMake/cotire OPTIONAL RESULT_VARIABLE COTIRE_FILE_PATH)
	if(NOT COTIRE_FILE_PATH)
		message(WARNING "Cotire file not found, disabling PCH")
		set(USE_PCH 0)
	endif()
endif()

# Windows file properties
set(WIN_FILE_PROPS 0)
if(MSVC OR CMAKE_CXX_COMPILER MATCHES "cl\\.exe")
	set(WIN_FILE_PROPS 1)
	add_definitions(-DWIN_FILE_PROPS=1)
endif()

# Qt 4 (FindQt4 + Qt4Macros are vendored in cmake/ since CMake 4.0 removed them)
find_package(Qt4 4.8.0 REQUIRED QtCore QtGui QtNetwork QtScript QtSql QtXml QtTest)
message(STATUS "Qt4 version: ${QTVERSION}")

# qjson4: Qt5's QJson* backported to Qt4. Visible to every target so
# '#include <QJsonObject>' keeps resolving exactly as it did under Qt6.
#
# System option: unlike Lexbor/Catch2, there's no public MacPorts/Homebrew
# package for this (upstream eteran/qjson4 has no CMake build at all, just
# qmake .pro/.pri, and its README says to drop the source files straight
# into your project). This matches a private MacPorts port ("QJson4") with
# headers under <prefix>/include/QJson4/*.h and libQJson4.dylib - point
# QJSON4_PREFIX elsewhere if yours differs. No probing (find_path/
# find_library): the option means "assume it's there", not "search for it".
option(USE_SYSTEM_QJSON4 "Use a system-installed qjson4 instead of the vendored copy" OFF)
if(USE_SYSTEM_QJSON4)
	set(QJSON4_PREFIX "/opt/local" CACHE PATH "Prefix the system qjson4 (MacPorts QJson4 port) is installed under")
	include_directories("${QJSON4_PREFIX}/include")

	# The system package only ships the .h-suffixed headers (QJsonObject.h,
	# under QJson4/); the extension-less Qt-style ones (#include <QJsonObject>)
	# are this project's own addition on top of the vendored copy (see
	# lib/vendor/qjson4/VENDOR-NOTES.md). Regenerate the same tiny forwarding
	# headers here, pointing at the system location instead.
	set(QJSON4_SHIM_DIR "${CMAKE_BINARY_DIR}/qjson4-shim")
	file(MAKE_DIRECTORY "${QJSON4_SHIM_DIR}")
	foreach(_hdr QJsonArray QJsonDocument QJsonObject QJsonParseError QJsonValue QJsonValueRef)
		file(WRITE "${QJSON4_SHIM_DIR}/${_hdr}" "#include <QJson4/${_hdr}.h>\n")
	endforeach()
	include_directories("${QJSON4_SHIM_DIR}")
else()
	include_directories("${CMAKE_CURRENT_SOURCE_DIR}/lib/vendor/qjson4")
endif()

# Qt4 compat layer: class-shaped shims (QRegularExpression over PCRE2,
# QUrlQuery, QSaveFile, ...) in compat/include + a static library for the
# out-of-line parts. qt4compat.h is force-included into first-party targets
# via QT4COMPAT_FORCE_INCLUDE (per-target, so vendored code like Catch2 stays
# untouched).
include_directories("${CMAKE_CURRENT_SOURCE_DIR}/compat/include")
set(QT4COMPAT_FORCE_INCLUDE "-include" "${CMAKE_CURRENT_SOURCE_DIR}/compat/include/qt4compat.h")
add_subdirectory(compat)

# Catch2: system copy if requested, else the vendored submodule. Resolved
# here rather than in tests/ - lib/tests, gui/tests and cli/tests are
# siblings' subdirectories (children of lib/, gui/, cli/), not descendants
# of tests/, and a find_package()-created IMPORTED target (the system path)
# is only visible to the directory that called find_package() and its own
# descendants, unlike a regular target/ALIAS from add_subdirectory (the
# vendored path), which is visible project-wide regardless of nesting.
option(USE_SYSTEM_CATCH2 "Use a system-installed Catch2 instead of the vendored copy" OFF)
if(USE_SYSTEM_CATCH2)
	find_package(Catch2 3 REQUIRED)
else()
	add_subdirectory(tests/vendor/catch)
endif()

add_subdirectory(lib)
add_subdirectory(gui)
add_subdirectory(cli)
add_subdirectory(tests)
add_subdirectory(e2e EXCLUDE_FROM_ALL)

add_subdirectory(languages)
add_custom_target(translations DEPENDS General_translations)
install(DIRECTORY "dist/common/" DESTINATION "share/Grabber")
install(DIRECTORY "sites" DESTINATION "share/Grabber"
	PATTERN "node_modules" EXCLUDE
	PATTERN "CMakeLists.txt" EXCLUDE
	PATTERN "package*.json" EXCLUDE
	PATTERN "*.config.js" EXCLUDE
	PATTERN "tsconfig.json" EXCLUDE
	PATTERN "tslint.json" EXCLUDE
	PATTERN "*.ts" EXCLUDE
	PATTERN "resources" EXCLUDE
	PATTERN "Sankaku" EXCLUDE
	PATTERN "Tumblr" EXCLUDE)
if(NOT APPLE)
	install(FILES "dist/linux/org.bionus.Grabber.desktop" DESTINATION "share/applications")
	install(FILES "dist/linux/hicolor/48x48/grabber.png" DESTINATION "share/icons/hicolor/48x48/apps")
	install(FILES "dist/linux/hicolor/96x96/grabber.png" DESTINATION "share/icons/hicolor/96x96/apps")
	install(FILES "dist/linux/hicolor/128x128/grabber.png" DESTINATION "share/icons/hicolor/128x128/apps")
	install(FILES "dist/linux/org.bionus.Grabber.metainfo.xml" DESTINATION "share/metainfo")
endif()

add_subdirectory(sites)
add_dependencies(gui sites)
add_dependencies(cli sites)
