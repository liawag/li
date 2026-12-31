/* 中文：原生代码生成接口；直接产出目标文件/可执行映像，不依赖系统工具链。 */
/* English: Native code generation interface; directly emits object/executable images without system toolchains. */
#ifndef LI_CODEGEN_H
#define LI_CODEGEN_H

#include "li/ast.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t *data;
    size_t size;
    bool oom;
} li_image;

/* 中文：为 AArch64 Linux 生成静态 ELF 可执行文件映像（自研 ELF 布局与机器码）。 */
/* English: Emit a static ELF executable image for AArch64 Linux (self-built ELF layout and machine code). */
bool li_codegen_aarch64_linux(const li_program *program, int entry_fn,
                              li_image *out);

void li_image_free(li_image *image);

#endif /* LI_CODEGEN_H */
