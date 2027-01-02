/* 中文：M5 函数内联优化遍实现；保守、非递归、确定性，不含 IO、环境、时钟或随机性。 */
/* English: M5 function-inlining pass implementation; conservative, non-recursive, deterministic, with no IO, environment, clock, or randomness. */
#include "li/inline.h"

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "li/lexer.h"

typedef struct {
    li_ir_insn *insns;
    size_t count;
    size_t cap;
    int **owned_args;
    size_t owned_count;
    size_t owned_cap;
    int local_count;
    int temp_count;
    int label_count;
} fn_builder;

/* 中文：与现有 IR 降低一致，按名称查找模块中的第一个函数；重名在验证阶段被拒绝。 */
/* English: Match existing IR lowering by resolving the first function by name; duplicates are rejected during validation. */
static int find_function(const li_ir_module *module, const char *name,
                         size_t len)
{
    if (module == NULL || module->fns == NULL ||
        (name == NULL && len != 0)) {
        return -1;
    }
    for (size_t i = 0; i < module->fn_count; i++) {
        const li_ir_function *fn = &module->fns[i];
        if (fn->name_len == len &&
            (len == 0 ||
             (fn->name != NULL && memcmp(fn->name, name, len) == 0))) {
            return (int)i;
        }
    }
    return -1;
}

static bool name_eq(const char *a, size_t alen, const char *b, size_t blen)
{
    if (alen != blen) {
        return false;
    }
    if (alen == 0) {
        return true;
    }
    if (a == NULL || b == NULL) {
        return false;
    }
    return memcmp(a, b, alen) == 0;
}

static bool basic_type(const li_type *t)
{
    if (t == NULL) {
        return false;
    }
    return t->kind == LI_TK_UNIT || t->kind == LI_TK_I32 ||
           t->kind == LI_TK_BOOL;
}

static bool temp_ok(int temp, int temp_count)
{
    return temp >= 0 && temp < temp_count;
}

static bool label_ok(int label, int label_count)
{
    return label >= 0 && label < label_count;
}

static bool slot_ok(int slot, int local_count)
{
    return slot >= 0 && slot < local_count;
}

static bool unary_op_ok(uint32_t op)
{
    return op == (uint32_t)LI_TT_MINUS || op == (uint32_t)LI_TT_BANG;
}

static bool binary_op_ok(uint32_t op)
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

/* 中文：验证模块与程序元数据及全部 IR 操作数，失败时调用方必须放弃整个内联遍。 */
/* English: Validate module and program metadata plus all IR operands; callers must abandon the whole pass on failure. */
static bool validate_module(const li_program *program,
                            const li_ir_module *module)
{
    if (program == NULL || module == NULL) {
        return false;
    }
    if (module->unsupported || module->oom) {
        return false;
    }
    if (module->fn_count != program->fn_count || module->fn_count == 0 ||
        module->fn_count > (size_t)INT_MAX) {
        return false;
    }
    if (program->fns == NULL || module->fns == NULL) {
        return false;
    }
    if (module->entry_fn < 0 ||
        (size_t)module->entry_fn >= module->fn_count) {
        return false;
    }
    for (size_t i = 0; i < module->fn_count; i++) {
        const li_fn *pf = &program->fns[i];
        const li_ir_function *irf = &module->fns[i];
        if (!name_eq(pf->name, pf->len, irf->name, irf->name_len)) {
            return false;
        }
        if (!basic_type(pf->return_type) || irf->return_type == NULL ||
            !li_type_equal(pf->return_type, irf->return_type)) {
            return false;
        }
        if (pf->local_count < 0 || irf->temp_count < 0 ||
            irf->label_count < 0) {
            return false;
        }
        if (pf->param_count > 0 && pf->params == NULL) {
            return false;
        }
        for (size_t p = 0; p < pf->param_count; p++) {
            if (!basic_type(pf->params[p].type) ||
                !slot_ok(pf->params[p].slot, pf->local_count)) {
                return false;
            }
        }
        if (irf->insn_count > 0 && irf->insns == NULL) {
            return false;
        }
    }
    for (size_t i = 0; i < module->fn_count; i++) {
        const li_fn *pf = &program->fns[i];
        const li_ir_function *irf = &module->fns[i];
        unsigned char *label_defs = NULL;
        if (irf->label_count > 0) {
            label_defs = (unsigned char *)calloc((size_t)irf->label_count, 1);
            if (label_defs == NULL) {
                return false;
            }
        }
        bool ok = true;
        for (size_t j = 0; ok && j < irf->insn_count; j++) {
            const li_ir_insn *in = &irf->insns[j];
            switch (in->op) {
            case LI_IR_CONST:
                ok = temp_ok(in->dst, irf->temp_count);
                break;
            case LI_IR_LOAD:
                ok = temp_ok(in->dst, irf->temp_count) &&
                     slot_ok(in->src1, pf->local_count);
                break;
            case LI_IR_STORE:
                ok = slot_ok(in->src1, pf->local_count) &&
                     temp_ok(in->src2, irf->temp_count);
                break;
            case LI_IR_MOVE:
                ok = temp_ok(in->dst, irf->temp_count) &&
                     temp_ok(in->src1, irf->temp_count);
                break;
            case LI_IR_UNARY:
                ok = temp_ok(in->dst, irf->temp_count) &&
                     temp_ok(in->src1, irf->temp_count) &&
                     unary_op_ok(in->imm);
                break;
            case LI_IR_BINARY:
                ok = temp_ok(in->dst, irf->temp_count) &&
                     temp_ok(in->src1, irf->temp_count) &&
                     temp_ok(in->src2, irf->temp_count) &&
                     binary_op_ok(in->imm);
                break;
            case LI_IR_CALL: {
                if (!temp_ok(in->dst, irf->temp_count) ||
                    (size_t)in->arg_count > LI_INLINE_MAX_CALL_ARGS ||
                    (in->arg_count > 0 && in->args == NULL) ||
                    in->callee == NULL || in->callee_len == 0) {
                    ok = false;
                    break;
                }
                int callee = find_function(module, in->callee, in->callee_len);
                if (callee < 0) {
                    ok = false;
                    break;
                }
                if ((size_t)in->arg_count !=
                    program->fns[callee].param_count) {
                    ok = false;
                    break;
                }
                for (int a = 0; ok && a < in->arg_count; a++) {
                    ok = temp_ok(in->args[a], irf->temp_count);
                }
                break;
            }
            case LI_IR_LABEL:
                if (!label_ok(in->dst, irf->label_count) ||
                    label_defs == NULL || label_defs[in->dst] != 0) {
                    ok = false;
                    break;
                }
                label_defs[in->dst] = 1;
                break;
            case LI_IR_JUMP:
                ok = label_ok(in->dst, irf->label_count);
                break;
            case LI_IR_JUMP_IF_FALSE:
            case LI_IR_JUMP_IF_TRUE:
                ok = temp_ok(in->src1, irf->temp_count) &&
                     label_ok(in->dst, irf->label_count);
                break;
            case LI_IR_RETURN:
                ok = in->src1 == -1 ||
                     temp_ok(in->src1, irf->temp_count);
                break;
            default:
                ok = false;
                break;
            }
        }
        for (size_t j = 0; ok && j < irf->insn_count; j++) {
            const li_ir_insn *in = &irf->insns[j];
            if (in->op == LI_IR_JUMP ||
                in->op == LI_IR_JUMP_IF_FALSE ||
                in->op == LI_IR_JUMP_IF_TRUE) {
                if (label_defs == NULL || label_defs[in->dst] == 0) {
                    ok = false;
                }
            }
        }
        free(label_defs);
        if (!ok) {
            return false;
        }
    }
    return true;
}

/* 中文：计算每个函数是否直接或间接调用了自身（递归集合），供保守排除使用。 */
/* English: Compute whether each function directly or indirectly calls itself (recursive set) for conservative exclusion. */
static bool compute_recursive(const li_ir_module *module, bool **out_rec)
{
    size_t n = module->fn_count;
    *out_rec = NULL;
    size_t *offsets = (size_t *)calloc(n + 1, sizeof(size_t));
    size_t *cursor = (size_t *)calloc(n, sizeof(size_t));
    bool *rec = (bool *)calloc(n, sizeof(bool));
    if (offsets == NULL || cursor == NULL || rec == NULL) {
        free(offsets);
        free(cursor);
        free(rec);
        return false;
    }
    bool ok = true;
    for (size_t i = 0; ok && i < n; i++) {
        size_t calls = 0;
        for (size_t j = 0; j < module->fns[i].insn_count; j++) {
            if (module->fns[i].insns[j].op == LI_IR_CALL) {
                if (calls == SIZE_MAX) {
                    ok = false;
                    break;
                }
                calls++;
            }
        }
        if (ok && offsets[i] > SIZE_MAX - calls) {
            ok = false;
            break;
        }
        if (ok) {
            offsets[i + 1] = offsets[i] + calls;
        }
    }
    int *edges = NULL;
    if (ok && offsets[n] != 0) {
        if (offsets[n] > SIZE_MAX / sizeof(int)) {
            ok = false;
        } else {
            edges = (int *)malloc(offsets[n] * sizeof(int));
            if (edges == NULL) {
                ok = false;
            }
        }
    }
    unsigned char *visited = NULL;
    int *stack = NULL;
    if (ok) {
        for (size_t i = 0; i < n; i++) {
            cursor[i] = offsets[i];
        }
        for (size_t i = 0; i < n; i++) {
            for (size_t j = 0; j < module->fns[i].insn_count; j++) {
                const li_ir_insn *in = &module->fns[i].insns[j];
                if (in->op != LI_IR_CALL) {
                    continue;
                }
                int callee = find_function(module, in->callee, in->callee_len);
                edges[cursor[i]++] = callee;
            }
        }
        visited = (unsigned char *)malloc(n);
        stack = (int *)malloc(n * sizeof(int));
        if (visited == NULL || stack == NULL) {
            ok = false;
        }
    }
    if (ok) {
        for (size_t target = 0; target < n; target++) {
            memset(visited, 0, n);
            size_t top = 0;
            stack[top++] = (int)target;
            visited[target] = 1;
            bool found = false;
            while (top > 0 && !found) {
                int u = stack[--top];
                for (size_t e = offsets[u]; e < offsets[u + 1]; e++) {
                    int v = edges[e];
                    if (v < 0) {
                        continue;
                    }
                    if ((size_t)v == target) {
                        found = true;
                        break;
                    }
                    if (!visited[v]) {
                        visited[v] = 1;
                        stack[top++] = v;
                    }
                }
            }
            rec[target] = found;
        }
    }
    free(visited);
    free(stack);
    free(edges);
    free(offsets);
    free(cursor);
    if (!ok) {
        free(rec);
        return false;
    }
    *out_rec = rec;
    return true;
}

static li_ir_insn blank_insn(void)
{
    li_ir_insn in;
    memset(&in, 0, sizeof(in));
    in.dst = -1;
    in.src1 = -1;
    in.src2 = -1;
    return in;
}

static bool builder_push(fn_builder *b, const li_ir_insn *in)
{
    if (b->count == b->cap) {
        size_t new_cap = b->cap == 0 ? 16 : b->cap * 2;
        if (new_cap < b->cap ||
            new_cap > SIZE_MAX / sizeof(li_ir_insn)) {
            return false;
        }
        li_ir_insn *grown =
            (li_ir_insn *)realloc(b->insns, new_cap * sizeof(li_ir_insn));
        if (grown == NULL) {
            return false;
        }
        b->insns = grown;
        b->cap = new_cap;
    }
    b->insns[b->count++] = *in;
    return true;
}

/* 中文：为内联体中的嵌套 CALL 复制参数数组并登记释放；输出克隆时会再复制进 arena。 */
/* English: Copy argument arrays for nested CALLs in the inlined body and track them for freeing; the output clone copies them into the arena again. */
static int *builder_own_args(fn_builder *b, const int *args, int count)
{
    if (count <= 0) {
        return NULL;
    }
    if (b->owned_count == b->owned_cap) {
        size_t new_cap = b->owned_cap == 0 ? 8 : b->owned_cap * 2;
        if (new_cap < b->owned_cap ||
            new_cap > SIZE_MAX / sizeof(int *)) {
            return NULL;
        }
        int **grown = (int **)realloc(b->owned_args,
                                      new_cap * sizeof(int *));
        if (grown == NULL) {
            return NULL;
        }
        b->owned_args = grown;
        b->owned_cap = new_cap;
    }
    int *copy = (int *)malloc((size_t)count * sizeof(int));
    if (copy == NULL) {
        return NULL;
    }
    memcpy(copy, args, (size_t)count * sizeof(int));
    b->owned_args[b->owned_count++] = copy;
    return copy;
}

static void builder_free(fn_builder *b)
{
    free(b->insns);
    for (size_t i = 0; i < b->owned_count; i++) {
        free(b->owned_args[i]);
    }
    free(b->owned_args);
    memset(b, 0, sizeof(*b));
}

static bool size_add_ok(size_t a, size_t b, size_t *out)
{
    if (a > SIZE_MAX - b) {
        return false;
    }
    *out = a + b;
    return true;
}

/* 中文：计算一次调用点展开后精确发射的指令数（不含被替换的原 CALL）。 */
/* English: Compute the exact number of emitted instructions for one call-site expansion (excluding the replaced CALL). */
static bool expansion_cost(const li_fn *callee_src,
                           const li_ir_function *callee_ir, size_t *out)
{
    size_t cost = 1; /* 中文：结果临时初始化为 0 的 CONST。 / English: CONST that initializes the result temp to 0. */
    if (!size_add_ok(cost, callee_src->param_count, &cost)) {
        return false;
    }
    for (size_t i = 0; i < callee_ir->insn_count; i++) {
        const li_ir_insn *in = &callee_ir->insns[i];
        size_t add = 1;
        if (in->op == LI_IR_RETURN) {
            /* 中文：非空返回值需 MOVE + JUMP，空返回值只需 JUMP。 */
            /* English: Non-void return needs MOVE + JUMP; void return needs only JUMP. */
            add = in->src1 >= 0 ? 2 : 1;
        }
        if (!size_add_ok(cost, add, &cost)) {
            return false;
        }
    }
    /* 中文：汇合标签与写回调用点目标临时各一条。 */
    /* English: One join label and one move back to the call-site destination temp. */
    if (!size_add_ok(cost, 2, &cost)) {
        return false;
    }
    *out = cost;
    return true;
}

/* 中文：把被调函数体展开到调用点；调用方已检查启发式与预算。 */
/* English: Expand the callee body at a call site; the caller has already checked heuristic and budget. */
static bool inline_call_site(fn_builder *b, const li_ir_insn *call,
                             const li_fn *callee_src,
                             const li_ir_function *callee_ir)
{
    int base_slot = b->local_count;
    int base_temp = b->temp_count;
    int ret_temp = base_temp + callee_ir->temp_count;
    int base_label = b->label_count;
    int join_label = base_label + callee_ir->label_count;
    b->local_count = base_slot + callee_src->local_count;
    b->temp_count = ret_temp + 1;
    b->label_count = join_label + 1;

    li_ir_insn init = blank_insn();
    init.op = LI_IR_CONST;
    init.dst = ret_temp;
    init.imm = 0;
    if (!builder_push(b, &init)) {
        return false;
    }
    for (size_t k = 0; k < callee_src->param_count; k++) {
        li_ir_insn bind = blank_insn();
        bind.op = LI_IR_STORE;
        bind.src1 = base_slot + callee_src->params[k].slot;
        bind.src2 = call->args[k];
        if (!builder_push(b, &bind)) {
            return false;
        }
    }
    for (size_t i = 0; i < callee_ir->insn_count; i++) {
        const li_ir_insn *ci = &callee_ir->insns[i];
        if (ci->op == LI_IR_RETURN) {
            if (ci->src1 >= 0) {
                li_ir_insn mv = blank_insn();
                mv.op = LI_IR_MOVE;
                mv.dst = ret_temp;
                mv.src1 = base_temp + ci->src1;
                if (!builder_push(b, &mv)) {
                    return false;
                }
            }
            li_ir_insn jump = blank_insn();
            jump.op = LI_IR_JUMP;
            jump.dst = join_label;
            if (!builder_push(b, &jump)) {
                return false;
            }
            continue;
        }
        li_ir_insn ni = *ci;
        ni.args = NULL;
        switch (ci->op) {
        case LI_IR_CONST:
            ni.dst = base_temp + ci->dst;
            break;
        case LI_IR_LOAD:
            ni.dst = base_temp + ci->dst;
            ni.src1 = base_slot + ci->src1;
            break;
        case LI_IR_STORE:
            ni.src1 = base_slot + ci->src1;
            ni.src2 = base_temp + ci->src2;
            break;
        case LI_IR_MOVE:
            ni.dst = base_temp + ci->dst;
            ni.src1 = base_temp + ci->src1;
            break;
        case LI_IR_UNARY:
            ni.dst = base_temp + ci->dst;
            ni.src1 = base_temp + ci->src1;
            break;
        case LI_IR_BINARY:
            ni.dst = base_temp + ci->dst;
            ni.src1 = base_temp + ci->src1;
            ni.src2 = base_temp + ci->src2;
            break;
        case LI_IR_CALL: {
            ni.dst = base_temp + ci->dst;
            int mapped[LI_INLINE_MAX_CALL_ARGS];
            for (int a = 0; a < ci->arg_count; a++) {
                mapped[a] = base_temp + ci->args[a];
            }
            if (ci->arg_count > 0) {
                ni.args = builder_own_args(b, mapped, ci->arg_count);
                if (ni.args == NULL) {
                    return false;
                }
            } else {
                ni.args = NULL;
            }
            break;
        }
        case LI_IR_LABEL:
            ni.dst = base_label + ci->dst;
            break;
        case LI_IR_JUMP:
            ni.dst = base_label + ci->dst;
            break;
        case LI_IR_JUMP_IF_FALSE:
        case LI_IR_JUMP_IF_TRUE:
            ni.src1 = base_temp + ci->src1;
            ni.dst = base_label + ci->dst;
            break;
        default:
            return false;
        }
        if (!builder_push(b, &ni)) {
            return false;
        }
    }
    li_ir_insn join = blank_insn();
    join.op = LI_IR_LABEL;
    join.dst = join_label;
    if (!builder_push(b, &join)) {
        return false;
    }
    li_ir_insn result = blank_insn();
    result.op = LI_IR_MOVE;
    result.dst = call->dst;
    result.src1 = ret_temp;
    return builder_push(b, &result);
}

/* 中文：把构建完成的函数指令复制进 arena 输出并立即释放构建期堆缓冲，避免同时保留全部函数的构建副本与输出副本。 */
/* English: Copy one finished function's instructions into the arena output and free its heap builder immediately, avoiding holding all builders and output copies at once. */
static bool emit_built_function(li_arena *arena, const li_ir_module *module,
                                size_t index, fn_builder *b,
                                li_ir_function *dst)
{
    dst->name = module->fns[index].name;
    dst->name_len = module->fns[index].name_len;
    dst->return_type = module->fns[index].return_type;
    dst->insn_count = b->count;
    dst->temp_count = b->temp_count;
    dst->label_count = b->label_count;
    if (b->count == 0) {
        dst->insns = NULL;
        return true;
    }
    dst->insns = (li_ir_insn *)li_arena_calloc(
        arena, b->count, sizeof(li_ir_insn), _Alignof(li_ir_insn));
    if (dst->insns == NULL) {
        return false;
    }
    for (size_t j = 0; j < b->count; j++) {
        const li_ir_insn *src = &b->insns[j];
        li_ir_insn *out = &dst->insns[j];
        *out = *src;
        if (src->op == LI_IR_CALL && src->arg_count > 0) {
            int *args = (int *)li_arena_calloc(
                arena, (size_t)src->arg_count, sizeof(int), _Alignof(int));
            if (args == NULL) {
                return false;
            }
            memcpy(args, src->args, (size_t)src->arg_count * sizeof(int));
            out->args = args;
        } else {
            out->args = NULL;
        }
    }
    return true;
}

static bool build_functions(li_program *program, const li_ir_module *module,
                            const li_inline_options *opts,
                            const bool *recursive, fn_builder *builds,
                            li_ir_module *built, li_arena *arena,
                            li_inline_stats *st)
{
    /* 中文：构建期间 st->insns_after 暂存净增指令数，结束后再加上 insns_before。 */
    /* English: During building, st->insns_after temporarily accumulates net added instructions; insns_before is added afterward. */
    for (size_t i = 0; i < module->fn_count; i++) {
        const li_fn *caller_src = &program->fns[i];
        const li_ir_function *caller_ir = &module->fns[i];
        fn_builder *b = &builds[i];
        memset(b, 0, sizeof(*b));
        b->local_count = caller_src->local_count;
        b->temp_count = caller_ir->temp_count;
        b->label_count = caller_ir->label_count;
        /* 中文：无调用点的函数不会被内联改变，直接共享输入指令数组，避免逐指令复制。 */
        /* English: A function without call sites cannot be changed by inlining; share the input instruction array instead of copying it. */
        bool has_call = false;
        for (size_t j = 0; j < caller_ir->insn_count; j++) {
            if (caller_ir->insns[j].op == LI_IR_CALL) {
                has_call = true;
                break;
            }
        }
        if (!has_call) {
            built->fns[i] = *caller_ir;
            continue;
        }
        bool changed = false;
        for (size_t j = 0; j < caller_ir->insn_count; j++) {
            const li_ir_insn *in = &caller_ir->insns[j];
            if (in->op != LI_IR_CALL) {
                if (!builder_push(b, in)) {
                    return false;
                }
                continue;
            }
            st->call_sites_seen++;
            int callee_idx =
                find_function(module, in->callee, in->callee_len);
            if (callee_idx < 0) {
                return false;
            }
            if (callee_idx == (int)i || recursive[callee_idx]) {
                st->call_sites_skipped_recursive++;
                if (!builder_push(b, in)) {
                    return false;
                }
                continue;
            }
            const li_fn *callee_src = &program->fns[callee_idx];
            const li_ir_function *callee_ir = &module->fns[callee_idx];
            if (li_fn_is_extern(callee_src)) {
                if (!builder_push(b, in)) {
                    return false;
                }
                continue;
            }
            if (callee_ir->insn_count > opts->max_callee_insns ||
                (size_t)callee_src->local_count > opts->max_callee_locals ||
                callee_src->param_count > LI_INLINE_MAX_CALL_ARGS ||
                (size_t)in->arg_count != callee_src->param_count) {
                st->call_sites_skipped_heuristic++;
                if (!builder_push(b, in)) {
                    return false;
                }
                continue;
            }
            size_t cost = 0;
            if (!expansion_cost(callee_src, callee_ir, &cost) || cost < 3) {
                st->call_sites_skipped_budget++;
                st->budget_exhausted = true;
                if (!builder_push(b, in)) {
                    return false;
                }
                continue;
            }
            size_t net_added = cost - 1;
            bool within = true;
            if (st->call_sites_inlined >= opts->max_inlined_call_sites) {
                within = false;
            }
            if (st->insns_after > opts->max_added_insns ||
                net_added >
                    opts->max_added_insns - st->insns_after) {
                within = false;
            }
            if (st->local_slots_added > opts->max_added_local_slots ||
                (size_t)callee_src->local_count >
                    opts->max_added_local_slots - st->local_slots_added) {
                within = false;
            }
            if (callee_src->local_count > INT_MAX - b->local_count ||
                callee_ir->temp_count >= INT_MAX ||
                b->temp_count > INT_MAX - (callee_ir->temp_count + 1) ||
                callee_ir->label_count >= INT_MAX ||
                b->label_count > INT_MAX - (callee_ir->label_count + 1)) {
                within = false;
            }
            if (!within) {
                st->call_sites_skipped_budget++;
                st->budget_exhausted = true;
                if (!builder_push(b, in)) {
                    return false;
                }
                continue;
            }
            if (!inline_call_site(b, in, callee_src, callee_ir)) {
                return false;
            }
            st->call_sites_inlined++;
            st->insns_after += net_added;
            st->local_slots_added += (size_t)callee_src->local_count;
            changed = true;
        }
        if (changed) {
            st->functions_changed++;
        } else {
            /* 中文：未发生内联的函数共享输入 IR，输出区域不复制，输入模块生命周期需覆盖输出。 */
            /* English: Functions with no inlining share the input IR; the output arena stores no copy and the input module must outlive the output. */
            built->fns[i] = *caller_ir;
            int local_count = b->local_count;
            builder_free(b);
            b->local_count = local_count;
            continue;
        }
        if (!emit_built_function(arena, module, i, b, &built->fns[i])) {
            return false;
        }
        int local_count = b->local_count;
        builder_free(b);
        /* 中文：builder_free 会清零结构体，这里保留 local_count 供成功时回写 program。 */
        /* English: builder_free zeroes the struct; keep local_count so it can be written back to program on success. */
        b->local_count = local_count;
    }
    return true;
}

void li_inline_options_default(li_inline_options *out)
{
    if (out == NULL) {
        return;
    }
    out->max_callee_insns = LI_INLINE_DEFAULT_MAX_CALLEE_INSNS;
    out->max_callee_locals = LI_INLINE_DEFAULT_MAX_CALLEE_LOCALS;
    out->max_inlined_call_sites =
        LI_INLINE_DEFAULT_MAX_INLINED_CALL_SITES;
    out->max_added_insns = LI_INLINE_DEFAULT_MAX_ADDED_INSNS;
    out->max_added_local_slots =
        LI_INLINE_DEFAULT_MAX_ADDED_LOCAL_SLOTS;
}

bool li_inline_module(li_program *program, const li_ir_module *module,
                      li_arena *arena, const li_inline_options *options,
                      li_ir_module *out, li_inline_stats *stats)
{
    if (stats != NULL) {
        memset(stats, 0, sizeof(*stats));
    }
    if (out == NULL) {
        return false;
    }
    if (out != module) {
        memset(out, 0, sizeof(*out));
    }
    if (program == NULL || module == NULL || arena == NULL) {
        return false;
    }
    li_inline_options defaults;
    if (options == NULL) {
        li_inline_options_default(&defaults);
        options = &defaults;
    }
    if (!validate_module(program, module)) {
        return false;
    }
    bool *recursive = NULL;
    if (!compute_recursive(module, &recursive)) {
        return false;
    }
    fn_builder *builds = (fn_builder *)calloc(
        module->fn_count, sizeof(fn_builder));
    if (builds == NULL) {
        free(recursive);
        return false;
    }
    li_inline_stats st;
    memset(&st, 0, sizeof(st));
    for (size_t i = 0; i < module->fn_count; i++) {
        if (!size_add_ok(st.insns_before, module->fns[i].insn_count,
                         &st.insns_before)) {
            free(builds);
            free(recursive);
            return false;
        }
    }
    li_ir_module built;
    memset(&built, 0, sizeof(built));
    built.entry_fn = module->entry_fn;
    built.fn_count = module->fn_count;
    built.fns = (li_ir_function *)li_arena_calloc(
        arena, module->fn_count, sizeof(li_ir_function),
        _Alignof(li_ir_function));
    bool ok = built.fns != NULL;
    if (ok) {
        ok = build_functions(program, module, options, recursive, builds,
                             &built, arena, &st);
    }
    if (ok) {
        if (!size_add_ok(st.insns_after, st.insns_before, &st.insns_after)) {
            ok = false;
        }
    }
    if (ok) {
        for (size_t i = 0; i < module->fn_count; i++) {
            program->fns[i].local_count = builds[i].local_count;
        }
        *out = built;
        if (stats != NULL) {
            *stats = st;
        }
    }
    for (size_t i = 0; i < module->fn_count; i++) {
        builder_free(&builds[i]);
    }
    free(builds);
    free(recursive);
    return ok;
}
