cmake_minimum_required(VERSION 3.24)

# C is enabled because LLVM's package config probes C headers (FindLibEdit).
project(Lilac VERSION 0.1.0 LANGUAGES C CXX)

# ---------------------------------------------------------------------------
# LLVM / Clang
# ---------------------------------------------------------------------------
# LLVM's config-version file matches major.minor, so request 23.1 and then
# enforce the major version below (23.0/23.2 installs are API-incompatible).
find_package(LLVM 23.1 REQUIRED CONFIG)
if(NOT LLVM_VERSION_MAJOR EQUAL 23)
    message(FATAL_ERROR
        "Lilac targets the LLVM 23 C++ API, but LLVM ${LLVM_VERSION_STRING} was found. "
        "Install LLVM/Clang 23 or point CMAKE_PREFIX_PATH at it.")
endif()
find_package(Clang REQUIRED CONFIG)

message(STATUS "Found LLVM ${LLVM_VERSION_STRING}")
message(STATUS "Using LLVMConfig.cmake in: ${LLVM_DIR}")
message(STATUS "Using ClangConfig.cmake in: ${Clang_DIR}")

# ---------------------------------------------------------------------------
# Project-wide settings
# ---------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(LILAC_ENABLE_SANITIZERS "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(LILAC_DEBUG_MODE "Enable verbose compiler tracing" OFF)
option(LILAC_BUILD_TESTS "Build the unit and integration tests" ON)
option(LILAC_WARNINGS_AS_ERRORS "Treat warnings as errors" OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# ---------------------------------------------------------------------------
# Sources
# ---------------------------------------------------------------------------
set(LILAC_LIB_SOURCES
    src/AST/ASTValues/astblock.cpp
    src/AST/ASTValues/astif.cpp
    src/AST/ASTValues/enumaccess.cpp
    src/AST/ASTValues/functioncall.cpp
    src/AST/ASTValues/literal.cpp
    src/AST/ASTValues/tuple.cpp
    src/AST/ASTValues/variable.cpp
    src/AST/astdefinition.cpp
    src/AST/asttree.cpp
    src/AST/enumdeclaration.cpp
    src/AST/functiondeclaration.cpp
    src/compiler/compiler.cpp
    src/core/diagnostic.cpp
    src/lexer/source.cpp
    src/lexer/token.cpp
    src/lexer/tokenizer.cpp
    src/lexer/tokenkind.cpp
    src/parser/parser.cpp
    src/codegen/builtins.cpp
    src/codegen/codegen_context.cpp
)

# ---------------------------------------------------------------------------
# Targets
# ---------------------------------------------------------------------------
function(lilac_set_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wshadow
            -Wnon-virtual-dtor
            -Woverloaded-virtual
            -Wimplicit-fallthrough
            -Wno-unused-parameter
        )
        if(LILAC_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

add_library(lilac_core STATIC ${LILAC_LIB_SOURCES})
add_library(Lilac::Core ALIAS lilac_core)

target_include_directories(lilac_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/libs
)

target_compile_features(lilac_core PUBLIC cxx_std_23)
target_compile_definitions(lilac_core PUBLIC LLVM_DISABLE_EXP_DEBUGINFO_ITERATORS)

if(LILAC_DEBUG_MODE)
    target_compile_definitions(lilac_core PUBLIC LILAC_DEBUG_MODE)
endif()

target_link_libraries(lilac_core PUBLIC LLVM clang-cpp)
lilac_set_warnings(lilac_core)

if(LILAC_ENABLE_SANITIZERS)
    set(LILAC_SANITIZER_FLAGS -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_compile_options(lilac_core PUBLIC ${LILAC_SANITIZER_FLAGS})
    target_link_options(lilac_core PUBLIC ${LILAC_SANITIZER_FLAGS})
endif()

add_executable(lilac src/main.cpp)
target_link_libraries(lilac PRIVATE Lilac::Core)
lilac_set_warnings(lilac)
set_target_properties(lilac PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

install(TARGETS lilac RUNTIME DESTINATION bin)

# ---------------------------------------------------------------------------
# Tests (Testudo + integration script)
# ---------------------------------------------------------------------------
if(LILAC_BUILD_TESTS)
    enable_testing()

    find_program(TESTUDO_EXECUTABLE NAMES testudo
        HINTS "$ENV{HOME}/local/bin" "/usr/local/bin")
    if(NOT TESTUDO_EXECUTABLE)
        message(FATAL_ERROR "testudo not found; install it (~/local/bin) or set TESTUDO_EXECUTABLE")
    endif()
    find_path(TESTUDO_INCLUDE_DIR testudo/testudo_lc
        HINTS "$ENV{HOME}/local/include" "/usr/local/include")
    find_library(TESTUDO_LIBRARY NAMES testudo
        HINTS "$ENV{HOME}/local/lib" "/usr/local/lib")
    if(NOT TESTUDO_INCLUDE_DIR OR NOT TESTUDO_LIBRARY)
        message(FATAL_ERROR "Testudo headers/library not found under ~/local or /usr/local")
    endif()
    get_filename_component(TESTUDO_LIBRARY_DIR "${TESTUDO_LIBRARY}" DIRECTORY)

    # Testudo loads .ttb tests as shared objects that resolve symbols against
    # a shared lilac library.
    add_library(lilac_testlib SHARED ${LILAC_LIB_SOURCES})
    target_include_directories(lilac_testlib
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include ${CMAKE_CURRENT_SOURCE_DIR}/libs)
    target_compile_features(lilac_testlib PUBLIC cxx_std_23)
    target_compile_definitions(lilac_testlib PUBLIC LLVM_DISABLE_EXP_DEBUGINFO_ITERATORS)
    if(LILAC_DEBUG_MODE)
        target_compile_definitions(lilac_testlib PUBLIC LILAC_DEBUG_MODE)
    endif()
    target_link_libraries(lilac_testlib PUBLIC LLVM clang-cpp)
    lilac_set_warnings(lilac_testlib)
    set_target_properties(lilac_testlib PROPERTIES
        OUTPUT_NAME lilac
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
    if(LILAC_ENABLE_SANITIZERS)
        target_compile_options(lilac_testlib PUBLIC ${LILAC_SANITIZER_FLAGS})
        target_link_options(lilac_testlib PUBLIC ${LILAC_SANITIZER_FLAGS})
    endif()

    file(GLOB_RECURSE LILAC_TTD_SOURCES CONFIGURE_DEPENDS tests/testudo/*.ttd)
    set(LILAC_TTDS "")
    # LLVM compile flags (strip std/exception flags that conflict with our build).
    execute_process(COMMAND llvm-config --cxxflags
        OUTPUT_VARIABLE _LLVM_CXXFLAGS_RAW OUTPUT_STRIP_TRAILING_WHITESPACE)
    separate_arguments(_LLVM_CXXFLAGS NATIVE_COMMAND "${_LLVM_CXXFLAGS_RAW}")
    list(FILTER _LLVM_CXXFLAGS EXCLUDE REGEX "^-std=")
    list(FILTER _LLVM_CXXFLAGS EXCLUDE REGEX "^-fno-exceptions$")
    set(_TTD_CXXFLAGS -std=c++23 -fexceptions -fPIC -shared ${_LLVM_CXXFLAGS})

    foreach(TTD ${LILAC_TTD_SOURCES})
        file(RELATIVE_PATH TTD_REL "${CMAKE_CURRENT_SOURCE_DIR}" "${TTD}")
        string(REGEX REPLACE "\\.ttd$" ".ttb" TTB_REL "${TTD_REL}")
        set(TTB "${CMAKE_CURRENT_BINARY_DIR}/${TTB_REL}")
        get_filename_component(TTB_DIR "${TTB}" DIRECTORY)
        add_custom_command(
            OUTPUT "${TTB}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${TTB_DIR}"
            COMMAND ${CMAKE_CXX_COMPILER} ${_TTD_CXXFLAGS}
                -I${CMAKE_CURRENT_SOURCE_DIR}/include
                -I${CMAKE_CURRENT_SOURCE_DIR}/libs
                -I${TESTUDO_INCLUDE_DIR}
                -DLLVM_DISABLE_EXP_DEBUGINFO_ITERATORS
                -DLILAC_SOURCE_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}\"
                -x c++ "${TTD}" -L$<TARGET_FILE_DIR:lilac_testlib> -llilac
                -Wl,-rpath,$<TARGET_FILE_DIR:lilac_testlib>
                -L${TESTUDO_LIBRARY_DIR} -ltestudo
                -o "${TTB}"
            DEPENDS "${TTD}" lilac_testlib
            VERBATIM
            COMMAND_EXPAND_LISTS)
        list(APPEND LILAC_TTDS "${TTB}")
    endforeach()

    add_custom_target(lilac_testudo ALL DEPENDS ${LILAC_TTDS})

    add_test(NAME testudo
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_testudo.sh
            ${TESTUDO_EXECUTABLE} $<TARGET_FILE:lilac_testlib> ${LILAC_TTDS})
    set_tests_properties(testudo PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

    add_test(NAME integration
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/integration.sh $<TARGET_FILE:lilac>)
    set_tests_properties(integration PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

    add_test(NAME header_self_containment
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/header_self_containment.sh)
endif()
