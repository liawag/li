/* 中文：目标配置与条件编译谓词求值（LI-SPEC-LANG-110，M6）。 */
/* English: Target configuration and conditional-compilation predicate evaluation (LI-SPEC-LANG-110, M6). */
#ifndef LI_CFG_H
#define LI_CFG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "li/targets.h"

/* 中文：显式构建配置；禁止读取宿主环境、时间、随机数或网络。 */
/* English: Explicit build configuration; host environment, time, randomness, and network are never read. */
typedef struct {
    const li_target_desc *target;   /* 中文：选定目标描述（不可为 NULL）。 / English: selected target description (non-NULL). */
    const char *const *features;    /* 中文：清单中显式声明的包特性集合。 / English: package features explicitly declared in the manifest. */
    size_t feature_count;
    const char *profile;            /* 中文：debug / release / aggressive。 / English: debug / release / aggressive. */
    const char *panic;              /* 中文：abort / unwind；裸机目标强制 abort。 / English: abort / unwind; bare-metal targets force abort. */
    bool test;                      /* 中文：--test 构建。 / English: --test build. */
    bool proc_macro;                /* 中文：过程宏包构建。 / English: proc-macro crate build. */
} li_cfg_config;

typedef struct {
    char code[16];                  /* 中文：LI-CFG-0001 / 0002 / 0003 / 0004。 / English: LI-CFG-0001 / 0002 / 0003 / 0004. */
    uint32_t line;
    uint32_t col;
    char message[160];
} li_cfg_diag;

/* 中文：求值 @cfg 谓词。返回 1 为真、0 为假、-1 为诊断错误（填充 err）。 */
/* English: Evaluate an @cfg predicate. Returns 1 for true, 0 for false, -1 for a diagnostic error (fills err). */
int li_cfg_eval(const char *pred, size_t len, const li_cfg_config *cfg,
                li_cfg_diag *err);

/* 中文：判断特性名是否属于规范 §1 定义的目标特性命名空间。 */
/* English: Whether a feature name belongs to the normative §1 target-feature namespace. */
bool li_cfg_known_target_feature(const char *name, size_t len);

/* 中文：目标描述自洽性校验（裸机 panic=abort、必需能力字段），失败返回 LI-CFG-0004 描述。 */
/* English: Validate target-description consistency (bare-metal panic=abort, required capability fields); returns LI-CFG-0004 text on failure. */
bool li_cfg_validate_target(const li_cfg_config *cfg, char *err, size_t err_cap);

#endif /* LI_CFG_H */
