# libFuzzer differential fuzz targets: mini-gmp-plus-plus against GMP.
# Built with -DMINI_GMP_PLUS_BUILD_FUZZERS=ON, normally through the `fuzz`
# and `fuzz-nosimd` presets (clang, ASan + UBSan).  See fuzz/README.md.

if(NOT CMAKE_C_COMPILER_ID MATCHES "Clang" OR NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR
        "MINI_GMP_PLUS_BUILD_FUZZERS needs clang (libFuzzer); got "
        "${CMAKE_C_COMPILER_ID}/${CMAKE_CXX_COMPILER_ID}. "
        "Use the `fuzz` preset, or -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++.")
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(gmp REQUIRED IMPORTED_TARGET gmp)

# Coverage feedback needs the library itself instrumented.  The presets
# already pass this in CMAKE_<LANG>_FLAGS; repeating it here keeps a build
# configured without them useful.
target_compile_options(mini-gmp-plus-plus PRIVATE -fsanitize=fuzzer-no-link)

add_library(fuzz-common OBJECT fz_common.c)
target_compile_options(fuzz-common PRIVATE -fsanitize=fuzzer-no-link)

# Each target: a driver plus one source per side.  The mini-gmp side
# includes mini-gmp.h (through the library target's include directory), the
# GMP side includes gmp.h; no translation unit sees both.
function(mini_gmp_plus_add_fuzzer name)
    cmake_parse_arguments(F "" "" "SOURCES" ${ARGN})
    add_executable(${name} ${F_SOURCES} $<TARGET_OBJECTS:fuzz-common>)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_options(${name} PRIVATE -fsanitize=fuzzer-no-link)
    target_link_options(${name} PRIVATE -fsanitize=fuzzer)
    target_link_libraries(${name} PRIVATE mini-gmp-plus-plus PkgConfig::gmp m)
    # Smoke test: a short deterministic run from an empty corpus.
    add_test(NAME ${name}_smoke
             COMMAND ${name} -runs=20000 -seed=1 -timeout=10 -rss_limit_mb=2048)
    set_tests_properties(${name}_smoke PROPERTIES TIMEOUT 300 LABELS fuzz)
endfunction()

mini_gmp_plus_add_fuzzer(fuzz_mpz SOURCES fuzz_mpz.c mpz_vm_mini.c mpz_vm_gmp.c)
mini_gmp_plus_add_fuzzer(fuzz_str SOURCES fuzz_str.c str_side_mini.c str_side_gmp.c)
mini_gmp_plus_add_fuzzer(fuzz_mpq SOURCES fuzz_mpq.c mpq_vm_mini.c mpq_vm_gmp.c)
mini_gmp_plus_add_fuzzer(fuzz_minimpf SOURCES fuzz_minimpf.cpp minimpf_ref_gmp.c)
target_compile_features(fuzz_minimpf PRIVATE cxx_std_17)
