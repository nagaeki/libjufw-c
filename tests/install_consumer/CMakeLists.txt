cmake_minimum_required(VERSION 3.20)

project(jufw_install_consumer LANGUAGES C)

find_package(jufw 1 CONFIG REQUIRED)

add_executable(jufw_install_consumer main.c)
set_target_properties(jufw_install_consumer PROPERTIES C_EXTENSIONS OFF)
target_compile_features(jufw_install_consumer PRIVATE c_std_99)
target_link_libraries(jufw_install_consumer PRIVATE jufw::jufw)
