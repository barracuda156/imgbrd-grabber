# Finds the PCRE2 library with 16-bit code unit support (libpcre2-16), used by
# the QRegularExpression compat shim.
#
# Variables:
#  PCRE2_FOUND
#  PCRE2_INCLUDE_DIRS
#  PCRE2_LIBRARIES
#
# Hints: PCRE2_PREFIX (cache or environment)

find_package(PkgConfig QUIET)
if(PKG_CONFIG_FOUND)
	pkg_check_modules(PC_PCRE2 QUIET libpcre2-16)
endif()

find_path(PCRE2_INCLUDE_DIR
	NAMES pcre2.h
	HINTS
		${PC_PCRE2_INCLUDE_DIRS}
		${PCRE2_PREFIX}/include
		$ENV{PCRE2_PREFIX}/include
)

find_library(PCRE2_LIBRARY
	NAMES pcre2-16
	HINTS
		${PC_PCRE2_LIBRARY_DIRS}
		${PCRE2_PREFIX}/lib
		$ENV{PCRE2_PREFIX}/lib
)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(PCRE2 DEFAULT_MSG PCRE2_LIBRARY PCRE2_INCLUDE_DIR)

if(PCRE2_FOUND)
	set(PCRE2_INCLUDE_DIRS ${PCRE2_INCLUDE_DIR})
	set(PCRE2_LIBRARIES ${PCRE2_LIBRARY})
endif()

mark_as_advanced(PCRE2_INCLUDE_DIR PCRE2_LIBRARY)
