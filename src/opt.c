/* 中文：M5 初始优化器实现：固定点常量折叠/传播、分支化简、不可达块与安全死代码消除。 */
/* English: Initial M5 optimizer implementation: fixed-point constant folding/propagation, branch simplification, unreachable-block and safe dead-code elimination. */
#include "li/opt.h"

#include "li/lexer.h"

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    OPT_VAL_UNKNOWN = 0,
    OPT_VAL_CONST,
    OPT_VAL_COPY
} opt_val_kind;

typedef struct {
    uint8_t *kind;         /* 中文：每个临时值的抽象状态。 / English: abstract state of each temporary. */
    uint32_t *value;       /* 中文：已知常量位模式。 / English: known constant bit pattern. */
    int *copy_src;         /* 中文：复制来源临时编号。 / English: source temp id for a copy. */
    uint64_t *copy_ver;    /* 中文：复制时来源的版本号。 / English: source version at copy time. */
    uint64_t *version;     /* 中文：每个临时值的定义版本。 / English: definition version of each temporary. */
    uint8_t *slot_known;   /* 中文：局部槽位是否已知为常量。 / English: whether a local slot is known constant. */
    uint32_t *slot_value;  /* 中文：已知槽位常量位模式。 / English: known slot constant bit pattern. */
    size_t temp_count;
    size_t slot_count;
} opt_state;

typedef struct {
    li_ir_insn *insns;
    size_t count;
    int temp_count;
    int label_count;
} opt_work_fn;

static void *opt_calloc_array(size_t count, size_t size)
{
    if (size != 0 && count > SIZE_MAX / size) {
        return NULL;
    }
    if (count == 0) {
        return NULL;
    }
    return calloc(count, size);
}

static void *opt_malloc_array(size_t count, size_t size)
{
    if (size != 0 && count > SIZE_MAX / size) {
        return NULL;
    }
    if (count == 0) {
        return NULL;
    }
    return malloc(count * size);
}

static bool opt_name_eq(const char *a, size_t alen, const char *b, size_t blen)
{
    if (a == NULL || b == NULL || alen != blen) {
        return false;
    }
    return alen == 0 || memcmp(a, b, alen) == 0;
}

static int opt_find_function(const li_ir_module *module, const char *name,
                             size_t len)
{
    for (size_t i = 0; i < module->fn_count; i++) {
        if (opt_name_eq(module->fns[i].name, module->fns[i].name_len, name,
                        len)) {
            return (int)i;
        }
    }
    return -1;
}

static bool opt_basic_type(const li_type *t)
{
    return t != NULL &&
           (t->kind == LI_TK_UNIT || t->kind == LI_TK_I32 ||
            t->kind == LI_TK_BOOL);
}

static bool opt_temp_ok(int temp, int temp_count)
{
    return temp >= 0 && temp < temp_count;
}

static bool opt_label_ok(int label, int label_count)
{
    return label >= 0 && label < label_count;
}

static bool opt_binary_op_valid(uint32_t op)
{
    switch (op) {
    case LI_TT_PLUS:
    case LI_TT_MINUS:
    case LI_TT_STAR:
    case LI_TT_SLASH:
    case LI_TT_PERCENT:
    case LI_TT_EQEQ:
    case LI_TT_NE:
    case LI_TT_LT:
    case LI_TT_LE:
    case LI_TT_GT:
    case LI_TT_GE:
        return true;
    default:
        return false;
    }
}

static bool opt_validate_function(const li_ir_module *module,
                                  const li_ir_function *fn)
{
    if (fn->name == NULL || !opt_basic_type(fn->return_type) ||
        fn->temp_count < 0 || fn->label_count < 0) {
        return false;
    }
    if (fn->insn_count != 0 && fn->insns == NULL) {
        return false;
    }
    size_t label_count = (size_t)fn->label_count;
    uint8_t *defined = NULL;
    uint8_t *referenced = NULL;
    if (label_count != 0) {
        defined = (uint8_t *)opt_calloc_array(label_count, sizeof(uint8_t));
        referenced = (uint8_t *)opt_calloc_array(label_count, sizeof(uint8_t));
        if (defined == NULL || referenced == NULL) {
            free(defined);
            free(referenced);
            return false;
        }
    }
    bool ok = true;
    for (size_t i = 0; ok && i < fn->insn_count; i++) {
        const li_ir_insn *in = &fn->insns[i];
        switch (in->op) {
        case LI_IR_CONST:
            ok = opt_temp_ok(in->dst, fn->temp_count);
            break;
        case LI_IR_LOAD:
            ok = opt_temp_ok(in->dst, fn->temp_count) && in->src1 >= 0;
            break;
        case LI_IR_STORE:
            ok = in->src1 >= 0 && opt_temp_ok(in->src2, fn->temp_count);
            break;
        case LI_IR_MOVE:
            ok = opt_temp_ok(in->dst, fn->temp_count) &&
                 opt_temp_ok(in->src1, fn->temp_count);
            break;
        case LI_IR_UNARY:
            ok = opt_temp_ok(in->dst, fn->temp_count) &&
                 opt_temp_ok(in->src1, fn->temp_count) &&
                 (in->imm == (uint32_t)LI_TT_MINUS ||
                  in->imm == (uint32_t)LI_TT_BANG);
            break;
        case LI_IR_BINARY:
            ok = opt_temp_ok(in->dst, fn->temp_count) &&
                 opt_temp_ok(in->src1, fn->temp_count) &&
                 opt_temp_ok(in->src2, fn->temp_count) &&
                 opt_binary_op_valid(in->imm);
            break;
        case LI_IR_CALL:
            ok = opt_temp_ok(in->dst, fn->temp_count) &&
                 in->arg_count >= 0 && in->arg_count <= 8 &&
                 (in->arg_count == 0 || in->args != NULL) &&
                 in->callee != NULL &&
                 opt_find_function(module, in->callee, in->callee_len) >= 0;
            for (int a = 0; ok && a < in->arg_count; a++) {
                ok = opt_temp_ok(in->args[a], fn->temp_count);
            }
            break;
        case LI_IR_LABEL:
            ok = opt_label_ok(in->dst, fn->label_count) &&
                 !defined[(size_t)in->dst];
            if (ok) {
                defined[(size_t)in->dst] = 1;
            }
            break;
        case LI_IR_JUMP:
            ok = opt_label_ok(in->dst, fn->label_count);
            if (ok) {
                referenced[(size_t)in->dst] = 1;
            }
            break;
        case LI_IR_JUMP_IF_FALSE:
        case LI_IR_JUMP_IF_TRUE:
            ok = opt_temp_ok(in->src1, fn->temp_count) &&
                 opt_label_ok(in->dst, fn->label_count);
            if (ok) {
                referenced[(size_t)in->dst] = 1;
            }
            break;
        case LI_IR_RETURN:
            ok = in->src1 == -1 ||
                 opt_temp_ok(in->src1, fn->temp_count);
            break;
        default:
            ok = false;
            break;
        }
    }
    if (ok) {
        for (size_t l = 0; l < label_count; l++) {
            if (referenced[l] && !defined[l]) {
                ok = false;
                break;
            }
        }
    }
    free(defined);
    free(referenced);
    return ok;
}

static bool opt_validate_module(const li_ir_module *module)
{
    if (module->oom || module->unsupported) {
        return false;
    }
    if (module->fn_count == 0 || module->fns == NULL ||
        module->entry_fn < 0 ||
        (size_t)module->entry_fn >= module->fn_count) {
        return false;
    }
    for (size_t i = 0; i < module->fn_count; i++) {
        if (!opt_validate_function(module, &module->fns[i])) {
            return false;
        }
    }
    return true;
}

static void opt_clear_args(li_ir_insn *in)
{
    free(in->args);
    in->args = NULL;
    in->arg_count = 0;
}

static void opt_rewrite_to_const(li_ir_insn *in, uint32_t value)
{
    if (in->args != NULL) {
        free(in->args);
        in->args = NULL;
    }
    in->op = LI_IR_CONST;
    in->src1 = -1;
    in->src2 = -1;
    in->arg_count = 0;
    in->imm = value;
    in->callee = NULL;
    in->callee_len = 0;
}

static void opt_rewrite_to_jump(li_ir_insn *in)
{
    if (in->args != NULL) {
        free(in->args);
        in->args = NULL;
    }
    in->op = LI_IR_JUMP;
    in->src1 = -1;
    in->src2 = -1;
    in->arg_count = 0;
    in->imm = 0;
    in->callee = NULL;
    in->callee_len = 0;
}

static bool opt_i32_fits(int64_t value)
{
    return value >= (int64_t)INT32_MIN && value <= (int64_t)INT32_MAX;
}

static bool opt_fold_unary(uint32_t op, uint32_t raw, uint32_t *out)
{
    int32_t v = (int32_t)raw;
    if (op == (uint32_t)LI_TT_MINUS) {
        if (v == INT32_MIN) {
            return false;
        }
        *out = (uint32_t)(int32_t)(-(int64_t)v);
        return true;
    }
    if (op == (uint32_t)LI_TT_BANG) {
        *out = (v == 0) ? 1u : 0u;
        return true;
    }
    return false;
}

static bool opt_fold_binary(uint32_t op, uint32_t raw_a, uint32_t raw_b,
                            uint32_t *out)
{
    int64_t a = (int64_t)(int32_t)raw_a;
    int64_t b = (int64_t)(int32_t)raw_b;
    int64_t result = 0;
    switch (op) {
    case LI_TT_PLUS:
        result = a + b;
        if (!opt_i32_fits(result)) {
            return false;
        }
        *out = (uint32_t)(int32_t)result;
        return true;
    case LI_TT_MINUS:
        result = a - b;
        if (!opt_i32_fits(result)) {
            return false;
        }
        *out = (uint32_t)(int32_t)result;
        return true;
    case LI_TT_STAR:
        result = a * b;
        if (!opt_i32_fits(result)) {
            return false;
        }
        *out = (uint32_t)(int32_t)result;
        return true;
    case LI_TT_SLASH:
        if (b == 0 || (a == (int64_t)INT32_MIN && b == -1)) {
            return false;
        }
        result = a / b;
        *out = (uint32_t)(int32_t)result;
        return true;
    case LI_TT_PERCENT:
        if (b == 0 || (a == (int64_t)INT32_MIN && b == -1)) {
            return false;
        }
        result = a % b;
        *out = (uint32_t)(int32_t)result;
        return true;
    case LI_TT_EQEQ:
        *out = (a == b) ? 1u : 0u;
        return true;
    case LI_TT_NE:
        *out = (a != b) ? 1u : 0u;
        return true;
    case LI_TT_LT:
        *out = (a < b) ? 1u : 0u;
        return true;
    case LI_TT_LE:
        *out = (a <= b) ? 1u : 0u;
        return true;
    case LI_TT_GT:
        *out = (a > b) ? 1u : 0u;
        return true;
    case LI_TT_GE:
        *out = (a >= b) ? 1u : 0u;
        return true;
    default:
        return false;
    }
}

static bool opt_state_init(opt_state *st, const opt_work_fn *w)
{
    memset(st, 0, sizeof(*st));
    st->temp_count = w->temp_count > 0 ? (size_t)w->temp_count : 0;
    int max_slot = -1;
    for (size_t i = 0; i < w->count; i++) {
        const li_ir_insn *in = &w->insns[i];
        if (in->op == LI_IR_LOAD || in->op == LI_IR_STORE) {
            if (in->src1 > max_slot) {
                max_slot = in->src1;
            }
        }
    }
    st->slot_count = max_slot >= 0 ? (size_t)max_slot + 1u : 0;
    if (st->temp_count != 0) {
        st->kind = (uint8_t *)opt_calloc_array(st->temp_count,
                                                sizeof(uint8_t));
        st->value = (uint32_t *)opt_calloc_array(st->temp_count,
                                                  sizeof(uint32_t));
        st->copy_src = (int *)opt_calloc_array(st->temp_count, sizeof(int));
        st->copy_ver = (uint64_t *)opt_calloc_array(st->temp_count,
                                                     sizeof(uint64_t));
        st->version = (uint64_t *)opt_calloc_array(st->temp_count,
                                                    sizeof(uint64_t));
        if (st->kind == NULL || st->value == NULL || st->copy_src == NULL ||
            st->copy_ver == NULL || st->version == NULL) {
            free(st->kind);
            free(st->value);
            free(st->copy_src);
            free(st->copy_ver);
            free(st->version);
            memset(st, 0, sizeof(*st));
            return false;
        }
    }
    if (st->slot_count != 0) {
        st->slot_known = (uint8_t *)opt_calloc_array(st->slot_count,
                                                      sizeof(uint8_t));
        st->slot_value = (uint32_t *)opt_calloc_array(st->slot_count,
                                                       sizeof(uint32_t));
        if (st->slot_known == NULL || st->slot_value == NULL) {
            free(st->kind);
            free(st->value);
            free(st->copy_src);
            free(st->copy_ver);
            free(st->version);
            free(st->slot_known);
            free(st->slot_value);
            memset(st, 0, sizeof(*st));
            return false;
        }
    }
    return true;
}

static void opt_state_free(opt_state *st)
{
    free(st->kind);
    free(st->value);
    free(st->copy_src);
    free(st->copy_ver);
    free(st->version);
    free(st->slot_known);
    free(st->slot_value);
    memset(st, 0, sizeof(*st));
}

static void opt_state_reset(opt_state *st)
{
    if (st->temp_count != 0) {
        memset(st->kind, 0, st->temp_count * sizeof(uint8_t));
    }
    if (st->slot_count != 0) {
        memset(st->slot_known, 0, st->slot_count * sizeof(uint8_t));
    }
}

static void opt_note_define(opt_state *st, int dst)
{
    st->version[dst]++;
    st->kind[dst] = OPT_VAL_UNKNOWN;
}

static int opt_resolve_copy(const opt_state *st, int temp)
{
    int cur = temp;
    for (size_t steps = 0; steps < st->temp_count; steps++) {
        if (cur < 0 || (size_t)cur >= st->temp_count) {
            return temp;
        }
        if (st->kind[cur] != OPT_VAL_COPY) {
            break;
        }
        int src = st->copy_src[cur];
        if (src < 0 || (size_t)src >= st->temp_count) {
            break;
        }
        if (st->copy_ver[cur] != st->version[src]) {
            break;
        }
        cur = src;
    }
    return cur;
}

static bool opt_local_pass(opt_work_fn *w, opt_state *st,
                           li_opt_stats *stats)
{
    bool changed = false;
    opt_state_reset(st);
    size_t write = 0;
    for (size_t read = 0; read < w->count; read++) {
        li_ir_insn cur = w->insns[read];
        bool removed = false;
        switch (cur.op) {
        case LI_IR_CONST:
            opt_note_define(st, cur.dst);
            st->kind[cur.dst] = OPT_VAL_CONST;
            st->value[cur.dst] = cur.imm;
            break;
        case LI_IR_LOAD: {
            bool known = (size_t)cur.src1 < st->slot_count &&
                         st->slot_known[(size_t)cur.src1] != 0;
            if (known) {
                uint32_t v = st->slot_value[(size_t)cur.src1];
                opt_rewrite_to_const(&cur, v);
                stats->propagated++;
                changed = true;
                opt_note_define(st, cur.dst);
                st->kind[cur.dst] = OPT_VAL_CONST;
                st->value[cur.dst] = v;
            } else {
                opt_note_define(st, cur.dst);
            }
            break;
        }
        case LI_IR_STORE: {
            int r = opt_resolve_copy(st, cur.src2);
            if (r != cur.src2) {
                cur.src2 = r;
                stats->propagated++;
                changed = true;
            }
            if ((size_t)cur.src1 < st->slot_count) {
                if (st->kind[r] == OPT_VAL_CONST) {
                    st->slot_known[(size_t)cur.src1] = 1;
                    st->slot_value[(size_t)cur.src1] = st->value[r];
                } else {
                    st->slot_known[(size_t)cur.src1] = 0;
                }
            }
            break;
        }
        case LI_IR_MOVE: {
            if (cur.dst == cur.src1) {
                break;
            }
            int r = opt_resolve_copy(st, cur.src1);
            if (r != cur.src1) {
                cur.src1 = r;
                stats->propagated++;
                changed = true;
            }
            if (st->kind[r] == OPT_VAL_CONST) {
                uint32_t v = st->value[r];
                opt_rewrite_to_const(&cur, v);
                stats->propagated++;
                changed = true;
                opt_note_define(st, cur.dst);
                st->kind[cur.dst] = OPT_VAL_CONST;
                st->value[cur.dst] = v;
            } else {
                opt_note_define(st, cur.dst);
                st->kind[cur.dst] = OPT_VAL_COPY;
                st->copy_src[cur.dst] = r;
                st->copy_ver[cur.dst] = st->version[r];
            }
            break;
        }
        case LI_IR_UNARY: {
            int r = opt_resolve_copy(st, cur.src1);
            if (r != cur.src1) {
                cur.src1 = r;
                stats->propagated++;
                changed = true;
            }
            uint32_t folded = 0;
            if (st->kind[r] == OPT_VAL_CONST &&
                opt_fold_unary(cur.imm, st->value[r], &folded)) {
                opt_rewrite_to_const(&cur, folded);
                stats->folded++;
                changed = true;
                opt_note_define(st, cur.dst);
                st->kind[cur.dst] = OPT_VAL_CONST;
                st->value[cur.dst] = folded;
            } else {
                opt_note_define(st, cur.dst);
            }
            break;
        }
        case LI_IR_BINARY: {
            int r1 = opt_resolve_copy(st, cur.src1);
            if (r1 != cur.src1) {
                cur.src1 = r1;
                stats->propagated++;
                changed = true;
            }
            int r2 = opt_resolve_copy(st, cur.src2);
            if (r2 != cur.src2) {
                cur.src2 = r2;
                stats->propagated++;
                changed = true;
            }
            uint32_t folded = 0;
            if (st->kind[r1] == OPT_VAL_CONST &&
                st->kind[r2] == OPT_VAL_CONST &&
                opt_fold_binary(cur.imm, st->value[r1], st->value[r2],
                                &folded)) {
                opt_rewrite_to_const(&cur, folded);
                stats->folded++;
                changed = true;
                opt_note_define(st, cur.dst);
                st->kind[cur.dst] = OPT_VAL_CONST;
                st->value[cur.dst] = folded;
            } else {
                opt_note_define(st, cur.dst);
            }
            break;
        }
        case LI_IR_CALL: {
            for (int a = 0; a < cur.arg_count; a++) {
                int r = opt_resolve_copy(st, cur.args[a]);
                if (r != cur.args[a]) {
                    cur.args[a] = r;
                    stats->propagated++;
                    changed = true;
                }
            }
            /* 中文：保守地把调用视为可能改变任意局部槽位。 */
            /* English: Conservatively treat calls as potentially changing any local slot. */
            if (st->slot_count != 0) {
                memset(st->slot_known, 0, st->slot_count * sizeof(uint8_t));
            }
            opt_note_define(st, cur.dst);
            break;
        }
        case LI_IR_LABEL:
            opt_state_reset(st);
            break;
        case LI_IR_JUMP:
            opt_state_reset(st);
            break;
        case LI_IR_JUMP_IF_FALSE:
        case LI_IR_JUMP_IF_TRUE: {
            int r = opt_resolve_copy(st, cur.src1);
            if (r != cur.src1) {
                cur.src1 = r;
                stats->propagated++;
                changed = true;
            }
            if (st->kind[r] == OPT_VAL_CONST) {
                bool nonzero = st->value[r] != 0;
                bool take = (cur.op == LI_IR_JUMP_IF_TRUE) ? nonzero
                                                           : !nonzero;
                stats->branches_simplified++;
                changed = true;
                if (take) {
                    opt_rewrite_to_jump(&cur);
                    opt_state_reset(st);
                } else {
                    opt_clear_args(&cur);
                    removed = true;
                }
            }
            break;
        }
        case LI_IR_RETURN: {
            if (cur.src1 >= 0) {
                int r = opt_resolve_copy(st, cur.src1);
                if (r != cur.src1) {
                    cur.src1 = r;
                    stats->propagated++;
                    changed = true;
                }
            }
            opt_state_reset(st);
            break;
        }
        }
        if (removed) {
            stats->dead_removed++;
            continue;
        }
        /* 中文：无条件写回改写后的指令，确保常量折叠与传播生效，并避免旧 args 指针残留。
         * English: Write back the rewritten instruction unconditionally so folding/propagation persist and no stale args pointer remains. */
        w->insns[write] = cur;
        write++;
    }
    if (write != w->count) {
        w->count = write;
        changed = true;
    }
    return changed;
}

static bool opt_remove_unreachable(opt_work_fn *w, li_opt_stats *stats,
                                   bool *changed)
{
    *changed = false;
    if (w->count == 0) {
        return true;
    }
    size_t label_count =
        w->label_count > 0 ? (size_t)w->label_count : 0;
    size_t *label_pos = NULL;
    if (label_count != 0) {
        label_pos = (size_t *)opt_malloc_array(label_count, sizeof(size_t));
        if (label_pos == NULL) {
            return false;
        }
        for (size_t i = 0; i < label_count; i++) {
            label_pos[i] = SIZE_MAX;
        }
    }
    for (size_t i = 0; i < w->count; i++) {
        const li_ir_insn *in = &w->insns[i];
        if (in->op == LI_IR_LABEL) {
            label_pos[(size_t)in->dst] = i;
        }
    }
    uint8_t *reachable =
        (uint8_t *)opt_calloc_array(w->count, sizeof(uint8_t));
    size_t *stack = (size_t *)opt_malloc_array(w->count, sizeof(size_t));
    if (reachable == NULL || stack == NULL) {
        free(label_pos);
        free(reachable);
        free(stack);
        return false;
    }
    size_t stack_len = 0;
    reachable[0] = 1;
    stack[stack_len++] = 0;
    while (stack_len != 0) {
        size_t index = stack[--stack_len];
        const li_ir_insn *in = &w->insns[index];
        size_t next = index + 1u;
        bool has_next = next < w->count;
        bool has_target = false;
        size_t target = 0;
        if (in->op == LI_IR_JUMP || in->op == LI_IR_JUMP_IF_FALSE ||
            in->op == LI_IR_JUMP_IF_TRUE) {
            if (label_pos != NULL && label_pos[(size_t)in->dst] != SIZE_MAX) {
                has_target = true;
                target = label_pos[(size_t)in->dst];
            }
        }
        bool fallthrough = in->op != LI_IR_JUMP &&
                           in->op != LI_IR_RETURN;
        bool follow_target = in->op == LI_IR_JUMP ||
                             in->op == LI_IR_JUMP_IF_FALSE ||
                             in->op == LI_IR_JUMP_IF_TRUE;
        if (fallthrough && has_next && !reachable[next]) {
            reachable[next] = 1;
            stack[stack_len++] = next;
        }
        if (follow_target && has_target && !reachable[target]) {
            reachable[target] = 1;
            stack[stack_len++] = target;
        }
    }
    free(label_pos);
    free(stack);
    size_t write = 0;
    bool removed_any = false;
    for (size_t i = 0; i < w->count; i++) {
        if (reachable[i]) {
            if (write != i) {
                w->insns[write] = w->insns[i];
            }
            write++;
        } else {
            opt_clear_args(&w->insns[i]);
            stats->unreachable_removed++;
            removed_any = true;
        }
    }
    free(reachable);
    w->count = write;
    if (removed_any) {
        *changed = true;
    }
    return true;
}

static bool opt_remove_unused_labels(opt_work_fn *w, li_opt_stats *stats,
                                     bool *changed)
{
    *changed = false;
    if (w->count == 0 || w->label_count <= 0) {
        return true;
    }
    size_t label_count = (size_t)w->label_count;
    uint8_t *used = (uint8_t *)opt_calloc_array(label_count,
                                                 sizeof(uint8_t));
    if (used == NULL) {
        return false;
    }
    for (size_t i = 0; i < w->count; i++) {
        const li_ir_insn *in = &w->insns[i];
        if (in->op == LI_IR_JUMP || in->op == LI_IR_JUMP_IF_FALSE ||
            in->op == LI_IR_JUMP_IF_TRUE) {
            used[(size_t)in->dst] = 1;
        }
    }
    size_t write = 0;
    bool removed_any = false;
    for (size_t i = 0; i < w->count; i++) {
        bool drop = w->insns[i].op == LI_IR_LABEL &&
                    used[(size_t)w->insns[i].dst] == 0;
        if (drop) {
            opt_clear_args(&w->insns[i]);
            stats->labels_removed++;
            removed_any = true;
            continue;
        }
        if (write != i) {
            w->insns[write] = w->insns[i];
        }
        write++;
    }
    free(used);
    w->count = write;
    if (removed_any) {
        *changed = true;
    }
    return true;
}

static void opt_update_uses(const li_ir_insn *in, size_t *counts, bool add)
{
    int list[2];
    size_t count = 0;
    switch (in->op) {
    case LI_IR_STORE:
        list[count++] = in->src2;
        break;
    case LI_IR_MOVE:
    case LI_IR_UNARY:
    case LI_IR_JUMP_IF_FALSE:
    case LI_IR_JUMP_IF_TRUE:
        list[count++] = in->src1;
        break;
    case LI_IR_BINARY:
        list[count++] = in->src1;
        list[count++] = in->src2;
        break;
    case LI_IR_CALL:
        for (int a = 0; a < in->arg_count; a++) {
            if (add) {
                counts[(size_t)in->args[a]]++;
            } else {
                counts[(size_t)in->args[a]]--;
            }
        }
        return;
    case LI_IR_RETURN:
        if (in->src1 >= 0) {
            list[count++] = in->src1;
        }
        break;
    default:
        break;
    }
    for (size_t i = 0; i < count; i++) {
        if (add) {
            counts[(size_t)list[i]]++;
        } else {
            counts[(size_t)list[i]]--;
        }
    }
}

static bool opt_is_pure_removable(const li_ir_insn *in)
{
    switch (in->op) {
    case LI_IR_CONST:
    case LI_IR_LOAD:
    case LI_IR_MOVE:
        return true;
    case LI_IR_UNARY:
        return in->imm == (uint32_t)LI_TT_BANG;
    case LI_IR_BINARY:
        return in->imm == (uint32_t)LI_TT_EQEQ ||
               in->imm == (uint32_t)LI_TT_NE ||
               in->imm == (uint32_t)LI_TT_LT ||
               in->imm == (uint32_t)LI_TT_LE ||
               in->imm == (uint32_t)LI_TT_GT ||
               in->imm == (uint32_t)LI_TT_GE;
    default:
        return false;
    }
}

static bool opt_dce(opt_work_fn *w, li_opt_stats *stats, bool *changed)
{
    *changed = false;
    if (w->count == 0) {
        return true;
    }
    size_t temp_count = w->temp_count > 0 ? (size_t)w->temp_count : 0;
    size_t *use_count = NULL;
    if (temp_count != 0) {
        use_count = (size_t *)opt_calloc_array(temp_count, sizeof(size_t));
        if (use_count == NULL) {
            return false;
        }
        for (size_t i = 0; i < w->count; i++) {
            opt_update_uses(&w->insns[i], use_count, true);
        }
    }
    bool removed_any = false;
    for (;;) {
        bool removed = false;
        size_t write = 0;
        for (size_t read = 0; read < w->count; read++) {
            li_ir_insn cur = w->insns[read];
            bool dead = opt_is_pure_removable(&cur) && cur.dst >= 0 &&
                        (size_t)cur.dst < temp_count &&
                        use_count[(size_t)cur.dst] == 0;
            if (dead) {
                opt_update_uses(&cur, use_count, false);
                opt_clear_args(&cur);
                stats->dead_removed++;
                removed = true;
                removed_any = true;
                continue;
            }
            if (write != read) {
                w->insns[write] = cur;
            }
            write++;
        }
        w->count = write;
        if (!removed) {
            break;
        }
    }
    free(use_count);
    if (removed_any) {
        *changed = true;
    }
    return true;
}

static bool opt_work_init_from_fn(opt_work_fn *w, const li_ir_function *fn)
{
    memset(w, 0, sizeof(*w));
    w->count = fn->insn_count;
    w->temp_count = fn->temp_count;
    w->label_count = fn->label_count;
    if (fn->insn_count == 0) {
        return true;
    }
    li_ir_insn *insns =
        (li_ir_insn *)opt_calloc_array(fn->insn_count, sizeof(li_ir_insn));
    if (insns == NULL) {
        return false;
    }
    for (size_t i = 0; i < fn->insn_count; i++) {
        insns[i] = fn->insns[i];
        insns[i].args = NULL;
        if (fn->insns[i].op == LI_IR_CALL && fn->insns[i].arg_count > 0) {
            size_t arg_count = (size_t)fn->insns[i].arg_count;
            int *args = (int *)opt_malloc_array(arg_count, sizeof(int));
            if (args == NULL) {
                for (size_t j = 0; j < fn->insn_count; j++) {
                    free(insns[j].args);
                }
                free(insns);
                return false;
            }
            memcpy(args, fn->insns[i].args, arg_count * sizeof(int));
            insns[i].args = args;
        }
    }
    w->insns = insns;
    return true;
}

static void opt_work_free(opt_work_fn *w)
{
    if (w->insns != NULL) {
        for (size_t i = 0; i < w->count; i++) {
            free(w->insns[i].args);
        }
        free(w->insns);
    }
    memset(w, 0, sizeof(*w));
}

static bool opt_optimize_work_fn(opt_work_fn *w, li_opt_stats *stats)
{
    opt_state st;
    if (!opt_state_init(&st, w)) {
        return false;
    }
    for (;;) {
        bool any = false;
        bool changed = false;
        any |= opt_local_pass(w, &st, stats);
        if (!opt_remove_unreachable(w, stats, &changed)) {
            opt_state_free(&st);
            return false;
        }
        any |= changed;
        changed = false;
        if (!opt_remove_unused_labels(w, stats, &changed)) {
            opt_state_free(&st);
            return false;
        }
        any |= changed;
        changed = false;
        if (!opt_dce(w, stats, &changed)) {
            opt_state_free(&st);
            return false;
        }
        any |= changed;
        if (!any) {
            break;
        }
    }
    opt_state_free(&st);
    return true;
}

static bool opt_emit_module(const li_ir_module *input, opt_work_fn *work,
                            li_arena *arena, li_ir_module *out)
{
    li_ir_module built;
    memset(&built, 0, sizeof(built));
    built.entry_fn = input->entry_fn;
    built.fn_count = input->fn_count;
    built.fns = (li_ir_function *)li_arena_calloc(
        arena, input->fn_count, sizeof(li_ir_function),
        _Alignof(li_ir_function));
    if (built.fns == NULL) {
        return false;
    }
    for (size_t i = 0; i < input->fn_count; i++) {
        const li_ir_function *src = &input->fns[i];
        li_ir_function *dst = &built.fns[i];
        dst->name = src->name;
        dst->name_len = src->name_len;
        dst->return_type = src->return_type;
        dst->temp_count = src->temp_count;
        dst->label_count = src->label_count;
        dst->insn_count = work[i].count;
        if (work[i].count == 0) {
            dst->insns = NULL;
            continue;
        }
        li_ir_insn *out_insns = (li_ir_insn *)li_arena_calloc(
            arena, work[i].count, sizeof(li_ir_insn),
            _Alignof(li_ir_insn));
        if (out_insns == NULL) {
            return false;
        }
        for (size_t j = 0; j < work[i].count; j++) {
            out_insns[j] = work[i].insns[j];
            out_insns[j].args = NULL;
            if (work[i].insns[j].op == LI_IR_CALL &&
                work[i].insns[j].arg_count > 0) {
                size_t arg_count = (size_t)work[i].insns[j].arg_count;
                int *out_args = (int *)li_arena_calloc(
                    arena, arg_count, sizeof(int), _Alignof(int));
                if (out_args == NULL) {
                    return false;
                }
                memcpy(out_args, work[i].insns[j].args,
                       arg_count * sizeof(int));
                out_insns[j].args = out_args;
            }
        }
        dst->insns = out_insns;
    }
    *out = built;
    return true;
}

bool li_opt_module(const li_ir_module *input, li_ir_module *out,
                   li_arena *arena, li_opt_stats *stats)
{
    if (input == NULL || out == NULL || arena == NULL) {
        return false;
    }
    if (!opt_validate_module(input)) {
        return false;
    }
    opt_work_fn *work = (opt_work_fn *)opt_calloc_array(
        input->fn_count, sizeof(opt_work_fn));
    if (work == NULL) {
        return false;
    }
    li_opt_stats local;
    memset(&local, 0, sizeof(local));
    bool ok = true;
    for (size_t i = 0; i < input->fn_count; i++) {
        if (input->fns[i].insn_count > SIZE_MAX - local.insns_before) {
            ok = false;
            break;
        }
        local.insns_before += input->fns[i].insn_count;
        if (!opt_work_init_from_fn(&work[i], &input->fns[i])) {
            ok = false;
            break;
        }
        if (!opt_optimize_work_fn(&work[i], &local)) {
            ok = false;
            break;
        }
        if (work[i].count > SIZE_MAX - local.insns_after) {
            ok = false;
            break;
        }
        local.insns_after += work[i].count;
    }
    if (ok) {
        li_ir_module built;
        if (!opt_emit_module(input, work, arena, &built)) {
            ok = false;
        } else {
            for (size_t i = 0; i < input->fn_count; i++) {
                opt_work_free(&work[i]);
            }
            free(work);
            *out = built;
            if (stats != NULL) {
                *stats = local;
            }
            return true;
        }
    }
    for (size_t i = 0; i < input->fn_count; i++) {
        opt_work_free(&work[i]);
    }
    free(work);
    return false;
}

bool li_opt_module_inplace(li_ir_module *module, li_arena *arena,
                           li_opt_stats *stats)
{
    if (module == NULL) {
        return false;
    }
    li_ir_module optimized;
    li_opt_stats local;
    if (!li_opt_module(module, &optimized, arena, &local)) {
        return false;
    }
    *module = optimized;
    if (stats != NULL) {
        *stats = local;
    }
    return true;
}
