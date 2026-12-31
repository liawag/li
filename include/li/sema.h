/* 中文：语义分析与类型检查接口。 */
/* English: Semantic analysis and type-checking interface. */
#ifndef LI_SEMA_H
#define LI_SEMA_H

#include "li/ast.h"
#include "li/parser.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    li_diag *diags;
    size_t diag_count;
    size_t diag_cap;
    bool oom;
    int entry_fn;
} li_sema_result;

/* 中文：检查并标注程序（槽位、类型、调用目标、入口）。有诊断时返回 true 但 diag_count > 0。OOM 返回 false。 */
/* English: Check and annotate the program (slots, types, call targets, entry). Returns true with diag_count > 0 when diagnostics exist; false on OOM. */
bool li_sema(li_program *program, li_sema_result *out);

void li_sema_result_free(li_sema_result *result);

#endif /* LI_SEMA_H */
