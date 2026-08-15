project(sites)

# The compiled site JS (helper.js + */model.js) is committed on this branch, so
# packaging builds on hosts without nodejs (old macOS, PowerPC) can skip the
# npm/tsc toolchain entirely. Regenerate with 'npm run build' after editing .ts.
option(PREBUILT_SITES "Use the committed pre-compiled site JS instead of running npm/tsc" OFF)
if(PREBUILT_SITES)
	if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/helper.js")
		message(FATAL_ERROR "PREBUILT_SITES is set but sites/helper.js is missing")
	endif()
	add_custom_target(sites)
	return()
endif()

# Get all TS files to transpile
file(GLOB_RECURSE SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/**.ts")

# Exclude type definitions and node_modules from the list
include(ListFilterRegex)
listFilterRegex(SOURCES ".*.d.ts$")
listFilterRegex(SOURCES "node_modules")

# Install NPM dependencies
add_custom_command(
	OUTPUT NPM_modules
	COMMAND npm install
	COMMAND ${CMAKE_COMMAND} -E touch ${CMAKE_CURRENT_BINARY_DIR}/NPM_modules
	WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
	COMMENT "Installing npm packages..."
	DEPENDS package.json
)
add_custom_target(sites_modules DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/NPM_modules SOURCES package.json)

# Transpiling TypeScript files into JavaScript
add_custom_command(
	OUTPUT JavaScript_sites
	COMMAND npm run build
	COMMAND ${CMAKE_COMMAND} -E touch ${CMAKE_CURRENT_BINARY_DIR}/JavaScript_sites
	WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
	COMMENT "Transpiling TypeScript sources into JavaScript..."
	DEPENDS "${SOURCES}"
)

add_custom_target(sites DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/JavaScript_sites SOURCES "${SOURCES}")
add_dependencies(sites sites_modules)

add_test(
	NAME sites
	COMMAND npm run test
	WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)
