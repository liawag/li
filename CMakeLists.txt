# 中文：li 编译器 CMake 构建（Clang 为主机编译器，目标语言 C11）。
# English: li compiler CMake build (Clang as host compiler, target language C11).
cmake_minimum_required(VERSION 3.20)
project(li VERSION 0.8.0 LANGUAGES C)

find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /WX)
elseif(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    add_compile_options(-Wall -Wextra -Wpedantic -Werror)
endif()

add_library(li_core STATIC
    src/base.c
    src/type.c
    src/lexer.c
    src/parser.c
    src/sema.c
    src/ir.c
    src/cache.c
    src/cfg.c
    src/ffi.c
    src/targets.c
    src/opt.c
    src/inline.c
    src/ast_dump.c
    src/codegen_aarch64.c
    src/codegen_riscv64.c
    src/codegen_armv7.c
    src/codegen_thumbv7em.c
    src/object.c
    src/linker.c
    src/codegen_x86_64.c
    src/runtime_x86_64.c
    src/runtime_c_x86_64.c
    src/runtime_aarch64.c
    src/runtime_riscv64.c
    src/runtime_armv7.c
    src/runtime_thumbv7em.c
    src/progress.c
)

# 中文：从冻结的 targets/targets.json 生成内置目标描述表（单一事实来源，勿手改生成文件）。
# English: generate the built-in target description table from the frozen targets/targets.json (single source of truth; do not edit the generated file).
set(LI_TARGET_GEN_DIR ${CMAKE_BINARY_DIR}/gen)
file(MAKE_DIRECTORY ${LI_TARGET_GEN_DIR})
add_custom_command(
    OUTPUT ${LI_TARGET_GEN_DIR}/target_table.gen.h
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/gen_targets.py
            ${CMAKE_CURRENT_SOURCE_DIR}/targets/targets.json
            ${LI_TARGET_GEN_DIR}/target_table.gen.h
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/targets/targets.json
            ${CMAKE_CURRENT_SOURCE_DIR}/scripts/gen_targets.py
    COMMENT "Generating target table from targets/targets.json"
    VERBATIM
)
add_custom_target(li_gen_targets DEPENDS ${LI_TARGET_GEN_DIR}/target_table.gen.h)
add_dependencies(li_core li_gen_targets)
target_include_directories(li_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include ${LI_TARGET_GEN_DIR})

add_executable(li src/main.c)
target_link_libraries(li PRIVATE li_core)

# 中文：开发期 IR 解释器只用于内部语义冒烟与测试，不链接进交付的 li 二进制，也不安装。
# English: The development-time IR interpreter is used only for internal semantic smoke tests; it is not linked into the delivered li binary and is not installed.
add_library(li_interp_lib STATIC src/ir_interp.c)
target_link_libraries(li_interp_lib PUBLIC li_core)
add_executable(li_interp src/interp_main.c)
target_link_libraries(li_interp PRIVATE li_interp_lib)
# 中文：原生 Linux 构建同样全动态链接，RUNPATH 指向包内 lib/（$ORIGIN/../lib），打包时放入 libc.so.6。
# English: Native Linux builds are also fully dynamic, with RUNPATH pointing at the bundled lib/ ($ORIGIN/../lib), into which packaging puts libc.so.6.
if(UNIX AND NOT APPLE)
    target_link_options(li PRIVATE "-Wl,-rpath,\$ORIGIN/../lib" "-Wl,--enable-new-dtags")
endif()
target_compile_definitions(li PRIVATE LI_VERSION="${PROJECT_VERSION}")

enable_testing()

add_executable(test_base tests/test_base.c)
target_link_libraries(test_base PRIVATE li_core)
add_test(NAME test_base COMMAND test_base)

add_executable(test_lexer tests/test_lexer.c)
target_link_libraries(test_lexer PRIVATE li_core)
add_test(NAME test_lexer COMMAND test_lexer)

add_executable(test_frontend tests/test_frontend.c)
target_link_libraries(test_frontend PRIVATE li_core)
add_test(NAME test_frontend COMMAND test_frontend)

add_executable(test_interp tests/test_interp.c)
target_link_libraries(test_interp PRIVATE li_interp_lib)
add_test(NAME test_interp COMMAND test_interp)

add_executable(test_opt tests/test_opt.c)
target_link_libraries(test_opt PRIVATE li_interp_lib)
add_test(NAME test_opt COMMAND test_opt)

add_executable(test_inline tests/test_inline.c)
target_link_libraries(test_inline PRIVATE li_interp_lib)
add_test(NAME test_inline COMMAND test_inline)

add_executable(test_x86_64 tests/test_x86_64.c)
target_link_libraries(test_x86_64 PRIVATE li_core)
add_test(NAME test_x86_64 COMMAND test_x86_64)

add_executable(test_progress tests/test_progress.c)
target_link_libraries(test_progress PRIVATE li_core)
add_test(NAME test_progress COMMAND test_progress)

add_executable(test_cache tests/test_cache.c)
target_link_libraries(test_cache PRIVATE li_core)
add_test(NAME test_cache COMMAND test_cache)

add_executable(test_targets tests/test_targets.c)
target_link_libraries(test_targets PRIVATE li_core)
add_test(NAME test_targets COMMAND test_targets)

add_executable(test_cfg tests/test_cfg.c)
target_link_libraries(test_cfg PRIVATE li_core)
add_test(NAME test_cfg COMMAND test_cfg)

add_executable(test_image_formats tests/test_image_formats.c)
target_link_libraries(test_image_formats PRIVATE li_core)
add_test(NAME test_image_formats COMMAND test_image_formats)

add_executable(test_ffi tests/test_ffi.c)
target_link_libraries(test_ffi PRIVATE li_core)
add_test(NAME test_ffi COMMAND test_ffi)

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME image_formats
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_image_formats.py $<TARGET_FILE:li>)
    add_test(NAME cross_targets
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_cross_tests.py $<TARGET_FILE:li>)
endif()

if(UNIX)
    add_test(NAME e2e
        COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_tests.sh
    )
    set_tests_properties(e2e PROPERTIES ENVIRONMENT
        "LI_BIN=$<TARGET_FILE:li>;BUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME ffi
        COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_ffi_tests.sh
    )
    set_tests_properties(ffi PROPERTIES ENVIRONMENT
        "LI_BIN=$<TARGET_FILE:li>;BUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME native_smoke
        COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_native_smoke.sh
    )
    set_tests_properties(native_smoke PROPERTIES ENVIRONMENT
        "LI_BIN=$<TARGET_FILE:li>;BUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME smoke
        COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_smoke.sh
    )
    set_tests_properties(smoke PROPERTIES ENVIRONMENT
        "LI_INTERP=$<TARGET_FILE:li_interp>;BUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME diagnostics
        COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_diagnostics.sh
    )
    set_tests_properties(diagnostics PROPERTIES ENVIRONMENT
        "LI_INTERP=$<TARGET_FILE:li_interp>;BUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}")
endif()

install(TARGETS li RUNTIME DESTINATION bin)
