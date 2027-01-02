/* 中文：AST 定义（M2：类型系统与所有权子集——整数/浮点/char、引用、裸指针、元组、数组、内存模式句柄）。 */
/* English: AST definitions (M2: type-system and ownership subset — integers/floats/char, references, raw pointers, tuples, arrays, memory-mode handles). */
#ifndef LI_AST_H
#define LI_AST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "li/base.h"

/* 中文：类型种类；参数化类型（引用、元组、数组、句柄）通过 elem/elems/array_len 携带。 */
/* English: Type kinds; parameterized types (references, tuples, arrays, handles) carry their parameters via elem/elems/array_len. */
typedef enum {
    LI_TK_UNIT = 0,
    LI_TK_NEVER,
    LI_TK_BOOL,
    LI_TK_I8,
    LI_TK_I16,
    LI_TK_I32,
    LI_TK_I64,
    LI_TK_ISIZE,
    LI_TK_U8,
    LI_TK_U16,
    LI_TK_U32,
    LI_TK_U64,
    LI_TK_USIZE,
    LI_TK_F32,
    LI_TK_F64,
    LI_TK_CHAR,
    LI_TK_STR,
    LI_TK_STRUCT,   /* 中文：结构体类型（param_name 保存结构体名）。 / English: struct type (param_name stores the struct name). */
    LI_TK_REF,       /* 中文：共享引用 &T。 / English: shared reference &T. */
    LI_TK_MUT_REF,   /* 中文：可变引用 &mut T。 / English: mutable reference &mut T. */
    LI_TK_RAW_CONST, /* 中文：裸指针 *const T。 / English: raw pointer *const T. */
    LI_TK_RAW_MUT,   /* 中文：裸指针 *mut T。 / English: raw pointer *mut T. */
    LI_TK_TUPLE,     /* 中文：元组 (T, U, ...)；elems 存放元素类型。 / English: tuple (T, U, ...); elems holds the element types. */
    LI_TK_ARRAY,     /* 中文：数组 [T; N]；elem 为元素类型，array_len 为长度。 / English: array [T; N]; elem is the element type, array_len the length. */
    LI_TK_GC,        /* 中文：gc 模式句柄 Gc<T>。 / English: gc-mode handle Gc<T>. */
    LI_TK_RC,        /* 中文：rc 模式句柄 Rc<T>。 / English: rc-mode handle Rc<T>. */
    LI_TK_ARC,       /* 中文：rc 模式原子句柄 Arc<T>。 / English: atomic rc-mode handle Arc<T>. */
    LI_TK_TYPE_PARAM, /* 中文：函数级类型参数引用（泛型基础）。 / English: function-level type parameter reference (generics basics). */
    LI_TK_ERROR
    } li_type_kind;

typedef struct li_type {
    li_type_kind kind;
    const struct li_type *elem;    /* 中文：引用/指针/句柄/数组的元素类型。 / English: element type of references/pointers/handles/arrays. */
    const struct li_type **elems;  /* 中文：元组元素类型数组。 / English: tuple element type array. */
    size_t count;            /* 中文：元组元素个数。 / English: number of tuple elements. */
    uint64_t array_len;      /* 中文：数组长度。 / English: array length. */
    const char *param_name;  /* 中文：类型参数名（仅 LI_TK_TYPE_PARAM）。 / English: type parameter name (only for LI_TK_TYPE_PARAM). */
    size_t param_len;        /* 中文：类型参数名长度。 / English: type parameter name length. */
} li_type;

/* 中文：原始类型单例访问器。 / English: Primitive type singleton accessors. */
const li_type *li_ty_unit(void);
const li_type *li_ty_never(void);
const li_type *li_ty_bool(void);
const li_type *li_ty_i8(void);
const li_type *li_ty_i16(void);
const li_type *li_ty_i32(void);
const li_type *li_ty_i64(void);
const li_type *li_ty_isize(void);
const li_type *li_ty_u8(void);
const li_type *li_ty_u16(void);
const li_type *li_ty_u32(void);
const li_type *li_ty_u64(void);
const li_type *li_ty_usize(void);
const li_type *li_ty_f32(void);
const li_type *li_ty_f64(void);
const li_type *li_ty_char(void);
const li_type *li_ty_str(void);
const li_type *li_ty_error(void);

/* 中文：类型相等（结构相等，含参数递归比较）。 / English: Structural type equality (recursive over parameters). */
bool li_type_equal(const li_type *a, const li_type *b);
/* 中文：是否 Copy 类型（按 03 §1.1 / 04 §1.1：整数、浮点、bool、char、()、共享引用、裸指针、全 Copy 元组/数组）。 */
/* English: Whether the type is Copy (per 03 §1.1 / 04 §1.1: integers, floats, bool, char, (), shared references, raw pointers, all-Copy tuples/arrays). */
bool li_type_is_copy(const li_type *t);
/* 中文：是否整数类型（含 isize/usize）。 / English: Whether the type is an integer (including isize/usize). */
bool li_type_is_int(const li_type *t);
/* 中文：是否浮点类型。 / English: Whether the type is a float type. */
bool li_type_is_float(const li_type *t);

typedef enum {
    LI_EXPR_INT = 0,
    LI_EXPR_FLOAT,
    LI_EXPR_CHAR,
    LI_EXPR_BOOL,
    LI_EXPR_IDENT,
    LI_EXPR_UNARY,
    LI_EXPR_BINARY,
    LI_EXPR_CALL,
    LI_EXPR_ASSIGN,
    LI_EXPR_BORROW, /* 中文：&x / &mut x。 / English: &x / &mut x. */
    LI_EXPR_DEREF,  /* 中文：*x。 / English: *x. */
    LI_EXPR_TUPLE,  /* 中文：(a, b, ...) 元组字面量。 / English: (a, b, ...) tuple literal. */
    LI_EXPR_ARRAY,  /* 中文：[a, b, ...] 数组字面量。 / English: [a, b, ...] array literal. */
    LI_EXPR_INDEX,  /* 中文：base[index]。 / English: base[index]. */
    LI_EXPR_FIELD,  /* 中文：base.0 元组字段或 base.name 结构体字段访问。 / English: base.0 tuple field or base.name struct field access. */
    LI_EXPR_STRUCT_LIT /* 中文：Name { field: value, ... } 结构体字面量。 / English: Name { field: value, ... } struct literal. */
} li_expr_kind;

typedef enum {
    LI_STMT_LET = 0,
    LI_STMT_RETURN,
    LI_STMT_EXPR,
    LI_STMT_IF,
    LI_STMT_WHILE,
    LI_STMT_LOOP,
    LI_STMT_BREAK,
    LI_STMT_CONTINUE,
    LI_STMT_UNSAFE /* 中文：unsafe { ... } 块。 / English: unsafe { ... } block. */
} li_stmt_kind;

typedef struct li_expr li_expr;
typedef struct li_stmt li_stmt;
typedef struct li_block li_block;

/* 中文：@cfg / @cfg_attr 展开后附着在节点上的条件编译谓词（LI-SPEC-LANG-110 §3）。 */
/* English: Conditional-compilation predicates attached to a node after @cfg / @cfg_attr expansion (LI-SPEC-LANG-110 §3). */
typedef struct {
    const char *text;
    size_t len;
    uint32_t line;
    uint32_t col;
} li_cfg_pred;

struct li_expr {
    /* 中文：48 字节紧凑布局：指针在前、行号 32 位、列号 16 位、种类 8 位，降低百万行源码 AST 占用。 */
    /* English: compact 48-byte layout: pointer first, 32-bit line, 16-bit column, 8-bit kind, cutting AST size for million-line sources. */
    const li_type *type;
    uint32_t line;
    uint16_t col;
    uint8_t kind;           /* 中文：li_expr_kind。 / English: li_expr_kind. */
    uint8_t reserved;
    union {
        uint64_t int_value;
        double float_value;
        uint32_t char_value;
        bool bool_value;
        struct {
            const char *name;
            uint32_t len;
            int32_t slot;   /* 中文：语义分析后的局部变量槽位。 / English: local slot assigned by semantic analysis. */
        } ident;
        struct {
            li_expr *operand;
            int op;         /* 中文：li_tok_kind 运算符。 / English: li_tok_kind operator. */
        } unary;
        struct {
            li_expr *lhs;
            li_expr *rhs;
            int op;
        } binary;
        struct {
            const char *name;
            li_expr **args;
            uint32_t len;
            int32_t fn_index;
            uint32_t arg_count;
        } call;
        struct {
            li_expr *target;
            li_expr *value;
        } assign;
        struct {
            li_expr *target;
            bool is_mut;    /* 中文：true 为 &mut，false 为 &。 / English: true for &mut, false for &. */
        } borrow;
        struct {
            li_expr *operand;
        } deref;
        struct {
            li_expr **items;
            uint32_t count;
        } tuple;
        struct {
            li_expr **items;
            uint32_t count;
        } array;
        struct {
            li_expr *base;
            li_expr *index;
        } index;
        struct {
            uint64_t field_index;
            li_expr *base;
            const char *name;
            uint32_t name_len;
            bool named;
        } field;
        struct {
            const char *name;
            size_t len;
            const char **field_names;
            uint32_t *field_lens;
            li_expr **values;
            uint32_t count;
        } struct_lit;
    } u;
};

struct li_stmt {
    /* 中文：48 字节紧凑布局（语句无类型指针，头部 8 字节后接联合体）。 */
    /* English: compact 48-byte layout (statements have no type pointer; 8-byte header followed by the union). */
    uint32_t line;
    uint16_t col;
    uint8_t kind;           /* 中文：li_stmt_kind。 / English: li_stmt_kind. */
    uint8_t reserved;
    union {
        struct {
            const char *name;
            li_expr *init;
            const li_type *declared_type;
            uint32_t len;
            int32_t slot;
            bool is_mut;
            bool has_type;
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
        struct {
            li_block *body;
        } unsafe_stmt;
    } u;
    li_cfg_pred *cfg_preds;   /* 中文：节点级 @cfg 谓词（通常为空）。 / English: node-level @cfg predicates (usually empty). */
    size_t cfg_pred_count;
};

struct li_block {
    li_stmt **stmts;
    size_t stmt_count;
};

typedef struct {
    const char *name;
    size_t len;
    const li_type *type;
    int slot;
} li_param;

/* 中文：FFI 边界信息（仅出现在 extern 声明或带 @export/@link/@abort_on_unwind 的函数上，节省普通函数的 AST 占用）。 */
/* English: FFI boundary info (only on extern declarations or functions with @export/@link/@abort_on_unwind; keeps ordinary function AST small). */
typedef struct {
    bool is_extern;          /* 中文：无函数体的 extern 声明。 / English: body-less extern declaration. */
    bool is_variadic;        /* 中文：含 ... 可变参数。 / English: has ... variadic parameters. */
    bool has_export;         /* 中文：带 @export。 / English: has @export. */
    bool abort_on_unwind;    /* 中文：带 @abort_on_unwind。 / English: has @abort_on_unwind. */
    bool dynamic_link;       /* 中文：@link(kind="dynamic")。 / English: @link(kind="dynamic"). */
    char abi[16];            /* 中文：ABI 名（"li"/"C"/"system"/...）。 / English: ABI name ("li"/"C"/"system"/...). */
    char link_name[128];     /* 中文：导入符号名（@link_name）。 / English: import symbol name (@link_name). */
    uint16_t link_name_len;
    char export_name[128];   /* 中文：导出符号名（@export name）。 / English: export symbol name (@export name). */
    uint16_t export_name_len;
    char link_lib[128];      /* 中文：@link 库名。 / English: @link library name. */
    uint16_t link_lib_len;
    char abi_version[32];    /* 中文：接口描述 ABI 版本（@link abi_version）。 / English: interface description ABI version (@link abi_version). */
    bool has_abi_version;
    char desc_hash[64];      /* 中文：接口描述哈希（@link hash）。 / English: interface description hash (@link hash). */
    bool has_desc_hash;
    uint32_t line;
    uint32_t col;
} li_ffi_info;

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
    const li_type *return_type;
    li_block body;
    int local_count;
    int fn_index;
    uint32_t line;
    uint32_t col;
    /* 中文：函数级类型参数（泛型基础）。 / English: function-level type parameters (generics basics). */
    const char **type_params;
    size_t type_param_count;
    li_cfg_pred *cfg_preds;   /* 中文：项级 @cfg 谓词（通常为空）。 / English: item-level @cfg predicates (usually empty). */
    size_t cfg_pred_count;
    const char *bilingual_name; /* 中文：@bilingual 声明的另一语言别名（可空）。 / English: other-language alias declared by @bilingual (nullable). */
    size_t bilingual_len;
    li_ffi_info *ffi;         /* 中文：FFI 边界信息（可空）。 / English: FFI boundary info (nullable). */
} li_fn;

static inline bool li_fn_is_extern(const li_fn *f)
{
    return f != NULL && f->ffi != NULL && f->ffi->is_extern;
}

typedef struct {
    const char *name;
    size_t len;
    const li_type *type;
    bool is_public;
} li_struct_field;

typedef struct {
    const char *name;
    size_t len;
    bool is_public;
    const li_type *type;
    li_struct_field *fields;
    size_t field_count;
} li_struct_def;

typedef struct {
    li_fn *fns;
    size_t fn_count;
    li_struct_def *structs;
    size_t struct_count;
    uint64_t package_hash;    /* 中文：包源哈希（当前为源文件内容 FNV-1a 64；接口描述/来源证明使用）。 / English: package source hash (FNV-1a 64 of source content; used by interface descriptions/provenance). */
} li_program;

/* 中文：导出与位置无关、结构稳定的 AST 文本，用于中英文等价性检查。 */
/* English: Dump a position-independent, structurally stable AST text for Chinese/English equivalence checks. */
bool li_ast_dump(const li_program *program, li_buf *out);

#endif /* LI_AST_H */
