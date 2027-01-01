# 中文：使用 Clang + CMake 的 Linux 交叉编译工具链；通过 -DLI_CROSS_TRIPLE 指定目标三元组。
# English: Linux cross-compilation toolchain using Clang + CMake; target triple is set with -DLI_CROSS_TRIPLE.
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES LI_CROSS_TRIPLE)
if(NOT DEFINED LI_CROSS_TRIPLE)
    message(FATAL_ERROR "LI_CROSS_TRIPLE is required, for example arm-linux-gnueabihf")
endif()
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR "${LI_CROSS_TRIPLE}")
set(CMAKE_C_COMPILER clang)
set(CMAKE_C_COMPILER_TARGET "${LI_CROSS_TRIPLE}")
# 中文：链接器可选 lld（默认）或 bfd；MIPS 与 sparc64 在 lld 上无法链接，改用 bfd。
# English: Linker is lld by default or bfd; MIPS and sparc64 cannot link with lld, so use bfd.
if(NOT DEFINED LI_LINKER)
    set(LI_LINKER lld)
endif()
# 中文：使用系统安装的交叉 GCC 运行库与头文件目录，但编译前端仍为 Clang。
# English: Use the system cross-GCC runtime and headers, while the compiler remains Clang.
set(CMAKE_C_FLAGS_INIT "--gcc-toolchain=/usr")
# 中文：全动态链接；RUNPATH 指向包内 lib/（$ORIGIN/../lib），打包时把 libc.so.6 一并放入 lib/。
# English: Fully dynamic linking; RUNPATH points at the bundled lib/ ($ORIGIN/../lib), into which packaging copies libc.so.6.
set(CMAKE_EXE_LINKER_FLAGS_INIT "-fuse-ld=${LI_LINKER} -Wl,-rpath,\$ORIGIN/../lib -Wl,--enable-new-dtags")
file(GLOB _li_cross_gcc_dirs "/usr/lib/gcc-cross/${LI_CROSS_TRIPLE}/*")
if(_li_cross_gcc_dirs)
    list(SORT _li_cross_gcc_dirs)
    list(GET _li_cross_gcc_dirs -1 _li_cross_gcc_dir)
    string(APPEND CMAKE_EXE_LINKER_FLAGS_INIT " -B${_li_cross_gcc_dir}")
endif()
set(CMAKE_FIND_ROOT_PATH "/usr/${LI_CROSS_TRIPLE}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
