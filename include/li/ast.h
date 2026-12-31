/* 中文：AST 定义（M1 试点子集：函数、局部变量、表达式、控制流）。 */
/* English: AST definitions (M1 pilot subset: functions, locals, expressions, control flow). */
#ifndef LI_AST_H
#define LI_AST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "li/base.h"

typedef enum {
    LI_TYPE_UNIT = 0,
    LI_TYPE_I32,
    LI_TYPE_BOOL,
    LI_TYPE_ERROR
} li_type;

typedef enum {
    LI_EXPR_INT = 0,
    LI_EXPR_BOOL,
    LI_EXPR_IDENT,
    LI_EXPR_UNARY,
    LI_EXPR_BINARY,
    LI_EXPR_CALL,
    LI_EXPR_ASSIGN
} li_expr_kind;

typedef enum {
    LI_STMT_LET = 0,
    LI_STMT_RETURN,
    LI_STMT_EXPR,
    LI_STMT_IF,
    LI_STMT_WHILE,
    LI_STMT_LOOP,
    LI_STMT_BREAK,
    LI_STMT_CONTINUE
} li_stmt_kind;

typedef struct li_expr li_expr;
typedef struct li_stmt li_stmt;
typedef struct li_block li_block;

struct li_expr {
    li_expr_kind kind;
    uint32_t line;
    uint32_t col;
    li_type type;
    union {
        uint64_t int_value;
        bool bool_value;
        struct {
            const char *name;
            size_t len;
            int slot;           /* 中文：语义分析后的局部变量槽位。 / English: local slot assigned by semantic analysis. */
        } ident;
        struct {
            int op;             /* 中文：li_tok_kind 运算符。 / English: li_tok_kind operator. */
            li_expr *operand;
        } unary;
        struct {
            int op;
            li_expr *lhs;
            li_expr *rhs;
        } binary;
        struct {
            const char *name;
            size_t len;
            int fn_index;
            li_expr **args;
            size_t arg_count;
        } call;
        struct {
            li_expr *target;
            li_expr *value;
        } assign;
    } u;
};

struct li_stmt {
    li_stmt_kind kind;
    uint32_t line;
    uint32_t col;
    union {
        struct {
            const char *name;
            size_t len;
            bool is_mut;
            bool has_type;
            li_type declared_type;
            li_expr *init;
            int slot;
        } let;
        struct {
            li_expr *value;     /* 中文：可为 NULL（返回单元）。 / English: may be NULL (return unit). */
        } ret;
        struct {
            li_expr *value;
        } expr;
        struct {
            li_expr *cond;
            li_block *then_block;
            li_block *else_block; /* 中文：可为 NULL。 / English: may be NULL. */
        } if_stmt;
        struct {
            li_expr *cond;
            li_block *body;
        } while_stmt;
        struct {
            li_block *body;
        } loop_stmt;
    } u;
};

struct li_block {
    li_stmt **stmts;
    size_t stmt_count;
};

typedef struct {
    const char *name;
    size_t len;
    li_type type;
    int slot;
} li_param;

typedef struct {
    const char *name;
    size_t len;
    bool is_public;
    bool is_unsafe;
    bool is_async;
    bool is_const;
    char entry_kind[16];    /* 中文：空串表示非入口；"main"/"script"/"bare"/"task"。 / English: empty if not an entry. */
    li_param *params;
    size_t param_count;
    li_type return_type;
    li_block body;
    int local_count;
    int fn_index;
    uint32_t line;
    uint32_t col;
} li_fn;

typedef struct {
    li_fn *fns;
    size_t fn_count;
} li_program;

/* 中文：导出与位置无关、结构稳定的 AST 文本，用于中英文等价性检查。 */
/* English: Dump a position-independent, structurally stable AST text for Chinese/English equivalence checks. */
bool li_ast_dump(const li_program *program, li_buf *out);

#endif /* LI_AST_H */
