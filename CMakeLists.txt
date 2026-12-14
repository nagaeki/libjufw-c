cmake_minimum_required(VERSION 3.20)

project(
    jufw
    VERSION 1.0.0
    DESCRIPTION "Junos-style firewall planning library"
    LANGUAGES C
)

include(CTest)
include(CMakePackageConfigHelpers)
include(GNUInstallDirs)

option(JUFW_BUILD_STATIC "Build the static libjufw library" ON)
option(JUFW_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ON)

find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(JSON_C QUIET IMPORTED_TARGET json-c)
endif()

if(TARGET PkgConfig::JSON_C)
    set(JUFW_JSON_C_TARGET PkgConfig::JSON_C)
else()
    find_package(json-c CONFIG REQUIRED)
    set(JUFW_JSON_C_TARGET json-c::json-c)
endif()

function(jufw_set_target_options target)
    target_compile_features("${target}" PUBLIC c_std_99)
    target_include_directories(
        "${target}"
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    set_target_properties(
        "${target}"
        PROPERTIES
            C_EXTENSIONS OFF
            C_VISIBILITY_PRESET hidden
            VISIBILITY_INLINES_HIDDEN YES
    )

    if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options("${target}" PRIVATE -Wall -Wextra -Wpedantic)
        if(JUFW_WARNINGS_AS_ERRORS)
            target_compile_options("${target}" PRIVATE -Werror)
        endif()
    endif()
endfunction()

add_library(jufw_objects OBJECT src/jufw_impl.c)
target_compile_features(jufw_objects PRIVATE c_std_99)
target_include_directories(
    jufw_objects
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_link_libraries(jufw_objects PRIVATE "${JUFW_JSON_C_TARGET}")
target_compile_definitions(jufw_objects PRIVATE JUFW_BUILDING_LIBRARY)
set_target_properties(
    jufw_objects
    PROPERTIES
        C_EXTENSIONS OFF
        C_VISIBILITY_PRESET hidden
        POSITION_INDEPENDENT_CODE ON
)
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(jufw_objects PRIVATE -Wall -Wextra -Wpedantic)
    if(JUFW_WARNINGS_AS_ERRORS)
        target_compile_options(jufw_objects PRIVATE -Werror)
    endif()
endif()

add_library(jufw SHARED $<TARGET_OBJECTS:jufw_objects>)
add_library(jufw::jufw ALIAS jufw)
jufw_set_target_options(jufw)
target_link_libraries(jufw PRIVATE "${JUFW_JSON_C_TARGET}")
set_target_properties(
    jufw
    PROPERTIES
        EXPORT_NAME jufw
        LINKER_LANGUAGE C
        VERSION "${PROJECT_VERSION}"
        SOVERSION 1
)

if(JUFW_BUILD_STATIC)
    add_library(jufw_static STATIC $<TARGET_OBJECTS:jufw_objects>)
    add_library(jufw::jufw_static ALIAS jufw_static)
    jufw_set_target_options(jufw_static)
    target_link_libraries(jufw_static PRIVATE "${JUFW_JSON_C_TARGET}")
    set_target_properties(
        jufw_static
        PROPERTIES
            LINKER_LANGUAGE C
            OUTPUT_NAME jufw
    )
endif()

install(
    TARGETS jufw
    EXPORT jufwTargets
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
)
if(JUFW_BUILD_STATIC)
    install(
        TARGETS jufw_static
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    )
endif()
install(
    DIRECTORY include/
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
)

configure_package_config_file(
    cmake/jufwConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/jufwConfig.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/jufw"
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/jufwConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}"
    COMPATIBILITY SameMajorVersion
)
configure_file(
    cmake/jufw.pc.in
    "${CMAKE_CURRENT_BINARY_DIR}/jufw.pc"
    @ONLY
)

install(
    EXPORT jufwTargets
    FILE jufwTargets.cmake
    NAMESPACE jufw::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/jufw"
)
install(
    FILES
        "${CMAKE_CURRENT_BINARY_DIR}/jufwConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/jufwConfigVersion.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/jufw"
)
install(
    FILES "${CMAKE_CURRENT_BINARY_DIR}/jufw.pc"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig"
)

if(BUILD_TESTING)
    add_executable(jufw_public_api_test tests/public_api_test.c)
    set_target_properties(jufw_public_api_test PROPERTIES C_EXTENSIONS OFF)
    target_link_libraries(
        jufw_public_api_test
        PRIVATE
            jufw
            "${JUFW_JSON_C_TARGET}"
    )
    target_compile_features(jufw_public_api_test PRIVATE c_std_99)
    add_test(NAME public_api COMMAND jufw_public_api_test)

    add_executable(jufw_error_json_test tests/error_json_test.c)
    set_target_properties(jufw_error_json_test PROPERTIES C_EXTENSIONS OFF)
    target_link_libraries(
        jufw_error_json_test
        PRIVATE
            jufw
            "${JUFW_JSON_C_TARGET}"
    )
    target_compile_features(jufw_error_json_test PRIVATE c_std_99)
    add_test(NAME error_json COMMAND jufw_error_json_test)

    add_executable(jufw_header_only_test tests/header_only_test.c)
    target_link_libraries(jufw_header_only_test PRIVATE "${JUFW_JSON_C_TARGET}")
    target_include_directories(
        jufw_header_only_test
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_compile_features(jufw_header_only_test PRIVATE c_std_99)
    set_target_properties(jufw_header_only_test PROPERTIES C_EXTENSIONS OFF)
    add_test(NAME header_only COMMAND jufw_header_only_test)

    add_executable(
        jufw_result_header_only_test
        tests/result_header_only_test.c
    )
    target_link_libraries(
        jufw_result_header_only_test
        PRIVATE "${JUFW_JSON_C_TARGET}"
    )
    target_include_directories(
        jufw_result_header_only_test
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_compile_features(jufw_result_header_only_test PRIVATE c_std_99)
    set_target_properties(
        jufw_result_header_only_test
        PROPERTIES C_EXTENSIONS OFF
    )
    add_test(NAME result_header_only COMMAND jufw_result_header_only_test)

    add_library(jufw_public_header_compile OBJECT tests/public_header_compile.c)
    set_target_properties(jufw_public_header_compile PROPERTIES C_EXTENSIONS OFF)
    target_link_libraries(jufw_public_header_compile PRIVATE jufw)
    target_compile_features(jufw_public_header_compile PRIVATE c_std_99)

    add_library(
        jufw_result_declaration_compile
        OBJECT
        tests/result_declaration_compile.c
    )
    target_include_directories(
        jufw_result_declaration_compile
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_compile_features(
        jufw_result_declaration_compile
        PRIVATE c_std_99
    )
    set_target_properties(
        jufw_result_declaration_compile
        PROPERTIES C_EXTENSIONS OFF
    )

    add_library(
        jufw_plan_declaration_compile
        OBJECT
        tests/plan_declaration_compile.c
    )
    target_include_directories(
        jufw_plan_declaration_compile
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_compile_features(
        jufw_plan_declaration_compile
        PRIVATE c_std_99
    )
    set_target_properties(
        jufw_plan_declaration_compile
        PROPERTIES C_EXTENSIONS OFF
    )

    add_test(
        NAME install_consumer
        COMMAND
            "${CMAKE_COMMAND}"
            "-DJUFW_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
            "-DJUFW_BINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}"
            "-DJUFW_EXECUTABLE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}"
            "-DJUFW_INSTALL_LIBDIR=${CMAKE_INSTALL_LIBDIR}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/install_consumer_test.cmake"
    )
endif()
