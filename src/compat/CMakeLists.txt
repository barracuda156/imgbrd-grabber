project(qt4compat)

find_package(Qt4 REQUIRED QtCore QtGui QtScript)
find_package(PCRE2 REQUIRED)

file(GLOB SOURCES "src/*.cpp")

# Moc: no AUTOMOC (see the note in the top-level CMakeLists.txt). Most shims
# are plain classes/free functions, but a couple (QSignalSpy, QKeySequenceEdit)
# are Q_OBJECT and need their metaobject code compiled in.
file(GLOB MOC_HEADERS "include/*.h")
QT4_WRAP_CPP(MOC_SOURCES ${MOC_HEADERS})
set(SOURCES ${SOURCES} ${MOC_SOURCES})

add_library(${PROJECT_NAME} STATIC ${SOURCES})
target_include_directories(${PROJECT_NAME} PUBLIC "include" PRIVATE ${PCRE2_INCLUDE_DIRS})
# OPENSSL_* comes from the top-level find_package(OpenSSL) (QRandomGenerator
# uses RAND_bytes)
target_link_libraries(${PROJECT_NAME} Qt4::QtCore Qt4::QtGui Qt4::QtScript ${PCRE2_LIBRARIES} ${OPENSSL_LIBRARIES})
