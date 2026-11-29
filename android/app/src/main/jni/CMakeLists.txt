cmake_minimum_required(VERSION 3.22.1)

project(chimera C ASM)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../../../..)

add_library(chimera SHARED
        chimera_jni.c
        ${ROOT}/src/macho.c
        ${ROOT}/src/fixups.c
        ${ROOT}/src/session.c
        ${ROOT}/src/objc.c
        ${ROOT}/src/objc_arm64.S
        ${ROOT}/src/libcshim.c
        ${ROOT}/src/dispatch.c
        ${ROOT}/src/foundation.c
        ${ROOT}/src/frameworks.c
        ${ROOT}/src/format.c
        ${ROOT}/src/uikit.c
        ${ROOT}/src/scene.c
        ${ROOT}/src/scene_manifest.c
        ${ROOT}/third_party/yxml/yxml.c
        ${ROOT}/src/trap.c
        ${ROOT}/src/loader.c
        ${ROOT}/src/swift_bridge.c)

add_library(chimera_crypto STATIC IMPORTED)
set_target_properties(chimera_crypto PROPERTIES IMPORTED_LOCATION ${ROOT}/crypto-android/lib/libcrypto.a)
target_include_directories(chimera PRIVATE ${ROOT}/include ${ROOT}/third_party/yxml ${ROOT}/crypto-android/include)
target_link_options(chimera PRIVATE -Wl,--exclude-libs,libcrypto.a)
target_link_libraries(chimera chimera_crypto)

target_link_libraries(chimera log m dl z)
add_library(android-spawn SHARED spawn/spawn_shim.c)
target_compile_options(android-spawn PRIVATE -Wall -Wextra -Werror)
