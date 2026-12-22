cmake_minimum_required(VERSION 3.16)
project(jbocc
    VERSION 0.8.0
    DESCRIPTION "Lojban-inspired compiler targeting native assembly, WebAssembly, and bare-metal firmware"
    HOMEPAGE_URL "https://github.com/SamSoupSauce/jbocc"
    LANGUAGES C)

add_library(argparse STATIC vendor/argparse/argparse.c)
target_include_directories(argparse PUBLIC vendor/argparse)

add_executable(jbocc src/main.c src/source.c src/driver.c src/arithmetic.c src/array.c src/arena.c src/mempool.c src/events.c src/threads.c src/segment.c src/intrinsic.c src/types.c src/struct.c src/package.c src/lang.c src/cimport.c src/natural.c src/backend.c src/print.c src/esp8266.c src/esp32.c src/esp32_lx6.c src/esp32s3.c src/arm_mcu.c src/avr.c src/zynq.c src/targets.c src/wasm.c)
option(JBOCC_ENABLE_INTERP "Link optional modular dynamic JBO interpreter (RFC-010)" OFF)
if(JBOCC_ENABLE_INTERP)
    add_library(jbocc_interp STATIC src/interp.c)
    target_include_directories(jbocc_interp PUBLIC include)
    set_target_properties(jbocc_interp PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_compile_definitions(jbocc PRIVATE JBOCC_HAS_INTERP=1)
    target_link_libraries(jbocc PRIVATE jbocc_interp)
endif()
target_link_libraries(jbocc PRIVATE argparse)
file(GLOB LLVM_INCLUDE_CANDIDATES "/usr/lib/llvm-*/include")
file(GLOB LLVM_LIB_CANDIDATES "/usr/lib/llvm-*/lib")
list(SORT LLVM_INCLUDE_CANDIDATES ORDER DESCENDING)
list(SORT LLVM_LIB_CANDIDATES ORDER DESCENDING)
find_path(LIBCLANG_INCLUDE_DIR clang-c/Index.h HINTS ${LLVM_INCLUDE_CANDIDATES})
find_library(LIBCLANG_LIBRARY NAMES clang libclang clang-21 clang-20 clang-19 clang-18 clang-17 clang-16 HINTS ${LLVM_LIB_CANDIDATES})
if(LIBCLANG_INCLUDE_DIR AND LIBCLANG_LIBRARY)
    message(STATUS "Found libclang: ${LIBCLANG_LIBRARY}")
    target_compile_definitions(jbocc PRIVATE JBOCC_HAS_LIBCLANG=1)
    target_include_directories(jbocc PRIVATE "${LIBCLANG_INCLUDE_DIR}")
    target_link_libraries(jbocc PRIVATE "${LIBCLANG_LIBRARY}")
endif()
if(NOT MSVC)
    target_link_libraries(jbocc PRIVATE m)
endif()
find_package(Threads)
if(Threads_FOUND)
    target_link_libraries(jbocc PRIVATE Threads::Threads)
endif()
target_include_directories(jbocc PRIVATE include)
set_target_properties(jbocc PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(jbocc PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(CTest)
if(BUILD_TESTING AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
    add_test(NAME compiler_regression
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tests/test.sh" "$<TARGET_FILE:jbocc>"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()

if(BUILD_TESTING)
    find_program(NODE_EXECUTABLE node)
    if(NODE_EXECUTABLE)
        add_test(NAME portable_wasm COMMAND "${CMAKE_COMMAND}" "-Dnode=${NODE_EXECUTABLE}"
                 "-Dcompiler=$<TARGET_FILE:jbocc>" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/test-wasm.cmake")
    endif()
    find_program(CLANG_EXECUTABLE clang)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CLANG_EXECUTABLE)
        add_test(NAME assemble_targets COMMAND sh tests/targets.sh "$<TARGET_FILE:jbocc>" "${CLANG_EXECUTABLE}"
                 WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
    endif()
endif()

if(BUILD_TESTING)
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME math COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test-math.py" "$<TARGET_FILE:jbocc>")
    endif()
    if(JBOCC_ENABLE_INTERP)
        add_executable(test_interp tests/test-interp.c)
        target_link_libraries(test_interp PRIVATE jbocc_interp)
        set_target_properties(test_interp PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        add_test(NAME modular_interp COMMAND test_interp)
    endif()
    if(Threads_FOUND)
        add_executable(test_threads_stress tests/test-threads-stress.c src/threads.c src/mempool.c)
        target_include_directories(test_threads_stress PRIVATE include)
        target_link_libraries(test_threads_stress PRIVATE Threads::Threads)
        set_target_properties(test_threads_stress PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        add_test(NAME threads_stress COMMAND test_threads_stress)
    endif()
    add_executable(test_any_type tests/test-any-type.c src/intrinsic.c src/types.c)
    target_include_directories(test_any_type PRIVATE include)
    if(NOT MSVC)
        target_link_libraries(test_any_type PRIVATE m)
    endif()
    set_target_properties(test_any_type PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    add_test(NAME intrinsic_any_type COMMAND test_any_type)
endif()

if(BUILD_TESTING AND Python3_Interpreter_FOUND AND CLANG_EXECUTABLE)
    find_program(ESPTOOL_EXECUTABLE esptool)
    find_program(LLD_EXECUTABLE ld.lld)
    if(ESPTOOL_EXECUTABLE AND LLD_EXECUTABLE)
        add_test(NAME esp32c3 COMMAND "${Python3_EXECUTABLE}" tests/test-esp32c3.py
                 "$<TARGET_FILE:jbocc>" "${ESPTOOL_EXECUTABLE}"
                 WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
        set_tests_properties(esp32c3 PROPERTIES ENVIRONMENT "JBOCC_CLANG=${CLANG_EXECUTABLE}")
        add_test(NAME esp32c6 COMMAND "${Python3_EXECUTABLE}" tests/test-esp32c6.py
                 "$<TARGET_FILE:jbocc>" "${ESPTOOL_EXECUTABLE}"
                 WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
        set_tests_properties(esp32c6 PROPERTIES ENVIRONMENT "JBOCC_CLANG=${CLANG_EXECUTABLE}")
    endif()
endif()

if(BUILD_TESTING AND Python3_Interpreter_FOUND)
    find_program(ESPTOOL_EXECUTABLE esptool)
    find_program(XTENSA_S3_GCC xtensa-esp32s3-elf-gcc)
    if(ESPTOOL_EXECUTABLE AND XTENSA_S3_GCC)
        add_test(NAME esp32s3 COMMAND "${Python3_EXECUTABLE}" tests/test-esp32s3.py
                 "$<TARGET_FILE:jbocc>" "${ESPTOOL_EXECUTABLE}"
                 WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
        set_tests_properties(esp32s3 PROPERTIES ENVIRONMENT "JBOCC_XTENSA_CC=${XTENSA_S3_GCC}")
    endif()
endif()

include(GNUInstallDirs)
install(TARGETS jbocc RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/lang/"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/jbocc/lang"
    FILES_MATCHING PATTERN "*.json")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/schema/language.schema.json"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/jbocc/schema")
install(FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
    "${CMAKE_CURRENT_SOURCE_DIR}/README.md"
    DESTINATION "${CMAKE_INSTALL_DOCDIR}")

set(CPACK_PACKAGE_NAME "jbocc")
set(CPACK_PACKAGE_VENDOR "SamSoupSauce")
set(CPACK_PACKAGE_CONTACT "SamSoupSauce <https://github.com/SamSoupSauce/jbocc/issues>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
set(CPACK_PACKAGE_HOMEPAGE_URL "${PROJECT_HOMEPAGE_URL}")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_VERSION_MAJOR "${PROJECT_VERSION_MAJOR}")
set(CPACK_PACKAGE_VERSION_MINOR "${PROJECT_VERSION_MINOR}")
set(CPACK_PACKAGE_VERSION_PATCH "${PROJECT_VERSION_PATCH}")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "${CPACK_PACKAGE_CONTACT}")
set(CPACK_DEBIAN_PACKAGE_SECTION "devel")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_RPM_PACKAGE_LICENSE "MPL-2.0")
set(CPACK_RPM_PACKAGE_GROUP "Development/Compilers")
set(CPACK_RPM_PACKAGE_URL "${PROJECT_HOMEPAGE_URL}")
set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
include(CPack)
