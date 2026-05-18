cmake_minimum_required(VERSION 3.16)

set(LIBS3_VER_MAJOR 4 CACHE STRING "libs3 version major" FORCE)
set(LIBS3_VER_MINOR 1 CACHE STRING "libs3 version minor" FORCE)
set(LIBS3_VER ${LIBS3_VER_MAJOR}.${LIBS3_VER_MINOR} CACHE STRING "libs3 version" FORCE)

project(
  libs3
  VERSION ${LIBS3_VER}
  DESCRIPTION "libs3 - CMake build"
  LANGUAGES C
)

add_library(libs3
  src/bucket.c src/bucket_metadata.c src/error_parser.c src/general.c
  src/object.c src/request.c src/request_context.c
  src/response_headers_handler.c src/service_access_logging.c
  src/service.c src/simplexml.c src/util.c src/multipart.c
)

target_compile_definitions(libs3 PRIVATE
  LIBS3_VER_MAJOR="${LIBS3_VER_MAJOR}"
  LIBS3_VER_MINOR="${LIBS3_VER_MINOR}"
  LIBS3_VER="${LIBS3_VER}"
)

target_include_directories(libs3
  PUBLIC
    inc
    ${CURL_INCLUDE}
    ${LIBXML2_INCLUDE}
    ${ZLIB_INCLUDE}
  PRIVATE
    src
)

if(WIN32)
  # Windows: self-contained crypto (no OpenSSL needed)
  target_sources(libs3 PRIVATE src/mingw_functions.c)
  if(PTHREAD_INCLUDE AND PTHREAD_LIBS)
    # Use external pthread library (e.g. pthreads4w from TDengine)
    target_compile_definitions(libs3 PRIVATE LIBS3_EXTERNAL_PTHREAD)
    target_include_directories(libs3 PRIVATE ${PTHREAD_INCLUDE} inc/mingw)
    target_link_libraries(libs3 PUBLIC ${PTHREAD_LIBS})
  else()
    # Standalone: use built-in mingw pthread shim
    target_include_directories(libs3 PRIVATE inc/mingw)
  endif()
  target_compile_definitions(libs3 PRIVATE
    WIN32_LEAN_AND_MEAN
    FOPEN_EXTRA_FLAGS="b"
  )
  target_link_libraries(libs3 PUBLIC
    ${CURL_LIBS}
    ${LIBXML2_LIBS}
    ${ZLIB_LIBS}
    ws2_32
  )
elseif(APPLE)
  # macOS: use CommonCrypto (no OpenSSL needed)
  find_library(CORE_FOUNDATION CoreFoundation)
  find_library(SYSTEM_CONFIGURATION SystemConfiguration)
  target_link_libraries(libs3 PRIVATE ${CORE_FOUNDATION} ${SYSTEM_CONFIGURATION})
  target_link_libraries(libs3 PRIVATE iconv)
  find_package(Threads REQUIRED)
  target_link_libraries(libs3 PUBLIC
    ${CURL_LIBS}
    ${LIBXML2_LIBS}
    ${ZLIB_LIBS}
    m
    dl
    ${CMAKE_THREAD_LIBS_INIT}
  )
else()
  # Linux: use OpenSSL
  find_package(Threads REQUIRED)
  target_link_libraries(libs3 PUBLIC
    ${CURL_LIBS}
    ${OPENSSL_LIBS}
    ${CRYPTO_LIBS}
    ${LIBXML2_LIBS}
    ${ZLIB_LIBS}
    m
    dl
    ${CMAKE_THREAD_LIBS_INIT}
  )
  target_include_directories(libs3 PUBLIC ${OPENSSL_INCLUDE})
endif()

set_target_properties(libs3 PROPERTIES
  PUBLIC_HEADER "inc/libs3.h"
)

install(TARGETS libs3
  PUBLIC_HEADER
)
