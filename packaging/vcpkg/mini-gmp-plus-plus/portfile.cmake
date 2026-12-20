vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO Nosenzor/mini-gmp-plus-plus
    REF "v${VERSION}"
    SHA512 ef5a905461b6ba9a45519b64686863bf1632b8dd020cbb755cf7b3ca2d1f236e5d33ff7863c3550a87aaa4b3663dc9e19fc1379694564fb839e1fe07b22512ea
    HEAD_REF main
)

vcpkg_check_features(OUT_FEATURE_OPTIONS FEATURE_OPTIONS
    FEATURES
        simd MINI_GMP_ENABLE_SIMD
)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DMINI_GMP_PLUS_WITH_TESTS=OFF
        ${FEATURE_OPTIONS}
)

vcpkg_cmake_install()

vcpkg_cmake_config_fixup(CONFIG_PATH lib/cmake/mini-gmp-plus-plus)

vcpkg_copy_pdbs()

file(REMOVE_RECURSE
    "${CURRENT_PACKAGES_DIR}/debug/include"
    "${CURRENT_PACKAGES_DIR}/debug/share"
)

# mini-gmp is dual-licensed: LGPL-3.0-or-later or GPL-2.0-or-later, at the
# recipient's option.  LGPL-3.0 is defined as a supplement to GPL-3.0, so that
# text is required as well.
vcpkg_install_copyright(FILE_LIST
    "${SOURCE_PATH}/LICENSE"
    "${SOURCE_PATH}/COPYING.GPL2"
    "${SOURCE_PATH}/COPYING.GPL3"
)
