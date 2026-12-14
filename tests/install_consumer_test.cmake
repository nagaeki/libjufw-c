if(NOT DEFINED JUFW_SOURCE_DIR OR NOT DEFINED JUFW_BINARY_DIR)
    message(FATAL_ERROR "JUFW source and binary directories are required")
endif()
if(NOT DEFINED JUFW_INSTALL_LIBDIR)
    message(FATAL_ERROR "JUFW install library directory is required")
endif()

set(jufw_prefix "${JUFW_BINARY_DIR}/test-install")
set(jufw_consumer_build "${JUFW_BINARY_DIR}/test-install-consumer-build")

file(REMOVE_RECURSE "${jufw_prefix}" "${jufw_consumer_build}")

execute_process(
    COMMAND
        "${CMAKE_COMMAND}" --install "${JUFW_BINARY_DIR}" --prefix "${jufw_prefix}"
    RESULT_VARIABLE install_result
    OUTPUT_VARIABLE install_output
    ERROR_VARIABLE install_error
)
if(NOT install_result EQUAL 0)
    message(FATAL_ERROR "install failed:\n${install_output}\n${install_error}")
endif()

file(
    READ
    "${jufw_prefix}/${JUFW_INSTALL_LIBDIR}/pkgconfig/jufw.pc"
    pkg_config_metadata
)
if(NOT pkg_config_metadata MATCHES "prefix=\\$\\{pcfiledir\\}/\\.\\./\\.\\.")
    message(FATAL_ERROR "installed jufw.pc is not relocatable")
endif()

execute_process(
    COMMAND
        "${CMAKE_COMMAND}"
        -S "${JUFW_SOURCE_DIR}/tests/install_consumer"
        -B "${jufw_consumer_build}"
        "-DCMAKE_PREFIX_PATH=${jufw_prefix}"
        -DCMAKE_BUILD_TYPE=Release
    RESULT_VARIABLE configure_result
    OUTPUT_VARIABLE configure_output
    ERROR_VARIABLE configure_error
)
if(NOT configure_result EQUAL 0)
    message(FATAL_ERROR
        "consumer configure failed:\n${configure_output}\n${configure_error}")
endif()

execute_process(
    COMMAND "${CMAKE_COMMAND}" --build "${jufw_consumer_build}" --parallel
    RESULT_VARIABLE build_result
    OUTPUT_VARIABLE build_output
    ERROR_VARIABLE build_error
)
if(NOT build_result EQUAL 0)
    message(FATAL_ERROR "consumer build failed:\n${build_output}\n${build_error}")
endif()

execute_process(
    COMMAND
        "${jufw_consumer_build}/jufw_install_consumer${JUFW_EXECUTABLE_SUFFIX}"
    RESULT_VARIABLE run_result
    OUTPUT_VARIABLE run_output
    ERROR_VARIABLE run_error
)
if(NOT run_result EQUAL 0)
    message(FATAL_ERROR "consumer run failed:\n${run_output}\n${run_error}")
endif()
