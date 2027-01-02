/* 中文：@cfg 谓词与目标描述自洽性单元测试（LI-SPEC-LANG-110，M6）。 */
/* English: Unit tests for @cfg predicates and target-description consistency (LI-SPEC-LANG-110, M6). */
#include "li/cfg.h"

#include <stdio.h>
#include <string.h>

static int tests_run = 0;
static int tests_failed = 0;

#define CHECK(cond)                                                           \
    do {                                                                      \
        tests_run++;                                                          \
        if (!(cond)) {                                                        \
            tests_failed++;                                                   \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);   \
        }                                                                     \
    } while (0)

static int eval(const char *pred, const li_cfg_config *cfg, li_cfg_diag *err)
{
    return li_cfg_eval(pred, strlen(pred), cfg, err);
}

int main(void)
{
    const li_target_desc *linux = li_target_default();
    const li_target_desc *win = li_target_find("x86_64-pc-windows-msvc",
                                               sizeof("x86_64-pc-windows-msvc") - 1);
    const li_target_desc *bare = li_target_find("riscv64gc-unknown-none-elf",
                                                sizeof("riscv64gc-unknown-none-elf") - 1);
    CHECK(linux != NULL && win != NULL && bare != NULL);
    const char *feats[] = { "std", "simd" };
    li_cfg_config cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.target = linux;
    cfg.features = feats;
    cfg.feature_count = 2;
    cfg.profile = "release";
    cfg.panic = "unwind";
    li_cfg_diag err;
    memset(&err, 0, sizeof(err));

    /* 中文：空 all() 为真、空 any() 为假、not 与短路。 */
    /* English: empty all() is true, empty any() is false, not and short-circuit. */
    CHECK(eval("all()", &cfg, &err) == 1);
    CHECK(eval("any()", &cfg, &err) == 0);
    CHECK(eval("not(any())", &cfg, &err) == 1);
    CHECK(eval("all(target_os = \"linux\", not(target_os = \"windows\"))",
               &cfg, &err) == 1);
    CHECK(eval("any(target_os = \"windows\", target_arch = \"x86_64\")",
               &cfg, &err) == 1);
    CHECK(eval("all(target_os = \"linux\", any(target_arch = \"aarch64\", "
               "target_arch = \"x86_64\"))", &cfg, &err) == 1);

    /* 中文：目标描述字段精确匹配；交叉编译时不得读取宿主特性。 */
    /* English: exact target-description matching; cross compilation never reads host features. */
    CHECK(eval("target_os = \"linux\"", &cfg, &err) == 1);
    CHECK(eval("target_os = \"windows\"", &cfg, &err) == 0);
    CHECK(eval("target_arch = \"x86_64\"", &cfg, &err) == 1);
    CHECK(eval("target_family = \"unix\"", &cfg, &err) == 1);
    CHECK(eval("target_env = \"gnu\"", &cfg, &err) == 1);
    CHECK(eval("target_abi = \"gnu\"", &cfg, &err) == 1);
    CHECK(eval("target_vendor = \"unknown\"", &cfg, &err) == 1);
    CHECK(eval("target_endian = \"little\"", &cfg, &err) == 1);
    CHECK(eval("target_pointer_width = \"64\"", &cfg, &err) == 1);
    CHECK(eval("panic = \"unwind\"", &cfg, &err) == 1);
    CHECK(eval("unwind = \"true\"", &cfg, &err) == 1);
    CHECK(eval("profile = \"release\"", &cfg, &err) == 1);
    CHECK(eval("test = \"false\"", &cfg, &err) == 1);
    CHECK(eval("proc_macro = \"false\"", &cfg, &err) == 1);

    /* 中文：目标特性命名空间与 targets.json 简写展开。 */
    /* English: target-feature namespace and expansion of targets.json shorthands. */
    CHECK(eval("target_has(\"threads\")", &cfg, &err) == 1);
    CHECK(eval("target_has(\"atomic.8\")", &cfg, &err) == 1);
    CHECK(eval("target_has(\"atomic.16\")", &cfg, &err) == 1);
    CHECK(eval("target_has(\"atomic.32\")", &cfg, &err) == 1);
    CHECK(eval("target_has(\"atomic.64\")", &cfg, &err) == 1);
    CHECK(eval("target_has(\"atomic.128\")", &cfg, &err) == 0);
    CHECK(eval("target_has(\"float.f64\")", &cfg, &err) == 1);
    CHECK(eval("target_has(\"simd.256\")", &cfg, &err) == 1);
    CHECK(eval("target_has(\"std\")", &cfg, &err) == 1);
    CHECK(eval("target_has(\"os\")", &cfg, &err) == 1);
    CHECK(li_cfg_known_target_feature("bare_metal", 10));
    CHECK(!li_cfg_known_target_feature("made_up.feature", 16));

    /* 中文：包特性与 LI-CFG-0002。 / English: package features and LI-CFG-0002. */
    CHECK(eval("feature = \"std\"", &cfg, &err) == 1);
    CHECK(eval("feature = \"simd\"", &cfg, &err) == 1);
    CHECK(eval("feature = \"nope\"", &cfg, &err) == -1);
    CHECK(strcmp(err.code, "LI-CFG-0002") == 0);

    /* 中文：语法错误、未知谓词、未知特性 → LI-CFG-0001。 */
    /* English: syntax errors, unknown predicates, unknown features -> LI-CFG-0001. */
    CHECK(eval("unknown_pred = \"x\"", &cfg, &err) == -1);
    CHECK(strcmp(err.code, "LI-CFG-0001") == 0);
    CHECK(eval("target_has(\"made_up.feature\")", &cfg, &err) == -1);
    CHECK(strcmp(err.code, "LI-CFG-0001") == 0);
    CHECK(eval("target_endian = \"middle\"", &cfg, &err) == -1);
    CHECK(strcmp(err.code, "LI-CFG-0001") == 0);
    CHECK(eval("target_pointer_width = \"48\"", &cfg, &err) == -1);
    CHECK(strcmp(err.code, "LI-CFG-0001") == 0);
    CHECK(eval("all(target_os = \"linux\",", &cfg, &err) == -1);
    CHECK(strcmp(err.code, "LI-CFG-0001") == 0);
    CHECK(eval("target_os = \"linux\" trailing", &cfg, &err) == -1);
    CHECK(strcmp(err.code, "LI-CFG-0001") == 0);

    /* 中文：目标切换确定性——同一谓词在不同目标有不同结果。 */
    /* English: determinism across targets — the same predicate differs by target. */
    cfg.target = win;
    CHECK(eval("target_os = \"windows\"", &cfg, &err) == 1);
    CHECK(eval("target_family = \"windows\"", &cfg, &err) == 1);
    CHECK(eval("target_vendor = \"pc\"", &cfg, &err) == 1);
    CHECK(eval("target_env = \"msvc\"", &cfg, &err) == 1);
    CHECK(eval("target_os = \"linux\"", &cfg, &err) == 0);
    CHECK(li_cfg_validate_target(&cfg, (char *)&err, sizeof(err)));

    /* 中文：裸机目标强制 panic=abort（LI-TARGET-0003）且无 std/unwind。 */
    /* English: bare-metal targets force panic=abort (LI-TARGET-0003) and have no std/unwind. */
    cfg.target = bare;
    cfg.panic = "abort";
    CHECK(eval("panic = \"abort\"", &cfg, &err) == 1);
    CHECK(eval("panic = \"unwind\"", &cfg, &err) == 0);
    CHECK(eval("unwind = \"false\"", &cfg, &err) == 1);
    CHECK(eval("target_has(\"bare_metal\")", &cfg, &err) == 1);
    CHECK(eval("target_has(\"std\")", &cfg, &err) == 0);
    char verr[160];
    CHECK(li_cfg_validate_target(&cfg, verr, sizeof(verr)));
    cfg.panic = "unwind";
    CHECK(!li_cfg_validate_target(&cfg, verr, sizeof(verr)));
    CHECK(strstr(verr, "LI-TARGET-0003") != NULL);
    CHECK(eval("panic = \"unwind\"", &cfg, &err) == 0);

    printf("test_cfg: %d tests, %d failed\n", tests_run, tests_failed);
    return tests_failed != 0;
}
