# Keeper Nexus links two dependency-free Rust components through a C ABI.
find_program(KEEPERFX_RUSTC NAMES rustc REQUIRED)
set(KEEPERFX_RUST_TARGET "" CACHE STRING "Override the Rust target triple")
set(_rust_target "${KEEPERFX_RUST_TARGET}")
if(WIN32 AND NOT _rust_target)
    if(CMAKE_SIZEOF_VOID_P EQUAL 4)
        set(_rust_arch i686)
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|ARM64)$" OR CMAKE_GENERATOR_PLATFORM STREQUAL "ARM64")
        set(_rust_arch aarch64)
    else()
        set(_rust_arch x86_64)
    endif()
    if(MSVC)
        set(_rust_target "${_rust_arch}-pc-windows-msvc")
    else()
        set(_rust_target "${_rust_arch}-pc-windows-gnu")
    endif()
elseif(CMAKE_CROSSCOMPILING AND NOT _rust_target)
    message(FATAL_ERROR "Set KEEPERFX_RUST_TARGET to match the C/C++ cross toolchain.")
endif()

set(_rust_flags --edition=2021 --crate-name kfx_rust --crate-type staticlib -C panic=abort)
if(_rust_target)
    list(APPEND _rust_flags --target "${_rust_target}")
endif()

set(_rust_src "${CMAKE_SOURCE_DIR}/src/kfx/rust")
set(_rust_lib "${CMAKE_BINARY_DIR}/${CMAKE_STATIC_LIBRARY_PREFIX}kfx_rust${CMAKE_STATIC_LIBRARY_SUFFIX}")

# Ask this rustc for the system libraries required by its own standard library.
file(WRITE "${CMAKE_BINARY_DIR}/kfx_rust_link_probe.rs" "")
execute_process(
    COMMAND "${KEEPERFX_RUSTC}" ${_rust_flags} --color never --print native-static-libs
        -o "${CMAKE_BINARY_DIR}/kfx_rust_link_probe.a" "${CMAKE_BINARY_DIR}/kfx_rust_link_probe.rs"
    RESULT_VARIABLE _rust_probe_status
    OUTPUT_VARIABLE _rust_probe_stdout ERROR_VARIABLE _rust_probe_stderr)
file(REMOVE "${CMAKE_BINARY_DIR}/kfx_rust_link_probe.rs" "${CMAKE_BINARY_DIR}/kfx_rust_link_probe.a")
if(NOT _rust_probe_status EQUAL 0)
    message(FATAL_ERROR "Rust compiler or target unavailable (${_rust_target}):\n${_rust_probe_stderr}")
endif()
string(REGEX MATCH "native-static-libs: ([^\r\n]+)" _rust_link_note "${_rust_probe_stdout}\n${_rust_probe_stderr}")
separate_arguments(_rust_system_libs NATIVE_COMMAND "${CMAKE_MATCH_1}")

add_custom_command(OUTPUT "${_rust_lib}"
    COMMAND "${KEEPERFX_RUSTC}" ${_rust_flags} -C opt-level=2 -D warnings
        -o "${_rust_lib}" "${_rust_src}/lib.rs"
    DEPENDS "${_rust_src}/lib.rs" "${_rust_src}/creature_mesh.rs" "${_rust_src}/frame_handoff.rs"
    COMMENT "Building Keeper Nexus Rust components"
    VERBATIM)
add_custom_target(kfx_rust_archive DEPENDS "${_rust_lib}")
add_library(kfx_rust STATIC IMPORTED)
set_target_properties(kfx_rust PROPERTIES IMPORTED_LOCATION "${_rust_lib}")
add_dependencies(kfx_rust kfx_rust_archive)
target_link_libraries(kfx_rust INTERFACE ${_rust_system_libs})
