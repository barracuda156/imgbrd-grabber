# Finds a system-installed lexbor (https://github.com/lexbor/lexbor), used by
# the HTML/CSS parsing code in lib. Prefers the static library, to match how
# the vendored copy (src/lib/vendor/lexbor) is linked (target lexbor_static).
#
# Variables:
#  LEXBOR_FOUND
#  LEXBOR_INCLUDE_DIRS
#  LEXBOR_LIBRARIES
#
# Hints: LEXBOR_PREFIX (cache or environment)

find_package(PkgConfig QUIET)
if(PKG_CONFIG_FOUND)
	pkg_check_modules(PC_LEXBOR QUIET lexbor)
endif()

find_path(LEXBOR_INCLUDE_DIR
	NAMES lexbor/core/base.h
	HINTS
		${PC_LEXBOR_INCLUDE_DIRS}
		${LEXBOR_PREFIX}/include
		$ENV{LEXBOR_PREFIX}/include
)

find_library(LEXBOR_LIBRARY
	NAMES lexbor_static lexbor
	HINTS
		${PC_LEXBOR_LIBRARY_DIRS}
		${LEXBOR_PREFIX}/lib
		$ENV{LEXBOR_PREFIX}/lib
)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(Lexbor DEFAULT_MSG LEXBOR_LIBRARY LEXBOR_INCLUDE_DIR)

if(LEXBOR_FOUND)
	set(LEXBOR_INCLUDE_DIRS ${LEXBOR_INCLUDE_DIR})
	set(LEXBOR_LIBRARIES ${LEXBOR_LIBRARY})
endif()

mark_as_advanced(LEXBOR_INCLUDE_DIR LEXBOR_LIBRARY)
