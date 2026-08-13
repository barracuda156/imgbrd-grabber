project(tests)

# Catch2 itself is resolved in the top-level src/CMakeLists.txt (see the
# USE_SYSTEM_CATCH2 comment there) - lib/tests, gui/tests and cli/tests need
# it too and aren't descendants of this directory.
