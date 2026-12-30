# A project in C only that uses the installed package, as a consumer would.
# Run by tests/installed_c_consumer.cmake; not part of the library build.
cmake_minimum_required(VERSION 3.16...3.30)
project(c_consumer LANGUAGES C)

find_package(mini-gmp-plus-plus CONFIG REQUIRED)

add_executable(c_consumer ../test_c_consumer.c)
target_compile_definitions(c_consumer PRIVATE MINI_GMP_PLUS_INSTALLED_HEADERS)
target_link_libraries(c_consumer mini-gmp-plus-plus::mini-gmp-plus-plus)
# Run straight after linking: no need to know where the generator puts it.
add_custom_command(TARGET c_consumer POST_BUILD COMMAND c_consumer)
