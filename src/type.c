/* 中文：li 类型辅助函数（相等、Copy、整数/浮点判定）与原始类型单例。 */
/* English: li type helpers (equality, Copy, integer/float classification) and primitive type singletons. */
#include "li/ast.h"

#include <stddef.h>
#include <string.h>

/* 中文：原始类型单例；参数为 NULL/0，进程生命周期内只读。 */
/* English: Primitive type singletons; parameters are NULL/0, read-only for the process lifetime. */
static li_type li_t_unit = { LI_TK_UNIT, NULL, NULL, 0, 0, NULL, 0 };
static li_type li_t_never = { LI_TK_NEVER, NULL, NULL, 0, 0, NULL, 0 };
static li_type li_t_bool = { LI_TK_BOOL, NULL, NULL, 0, 0, NULL, 0 };
static li_type li_t_i8 = { LI_TK_I8, NULL, NULL, 0, 0, NULL, 0 };
static li_type li_t_i16 = { LI_TK_I16, NULL, NULL, 0, 0, NULL, 0 };
static li_type li_t_i32 = { LI_TK_I32, NULL, NULL, 0, 0, NULL, 0 };
static li_type li_t_i64 = { LI_TK_I64, NULL, NULL, 0, 0, NULL, 0 };
static li_type li_t_isize = { LI_TK_ISIZE, NULL, NULL, 0, 0, NULL, 0 };
static li_type li_t_u8 = { LI_TK_U8, NULL, NULL, 0, 0, NULL, 0 };
static li_type li_t_u16 = { LI_TK_U16, NULL, NULL, 0, 0, NULL, 0 };
static li_type li_t_u32 = { LI_TK_U32, NULL, NULL, 0, 0, NULL, 0 };
static li_type li_t_u64 = { LI_TK_U64, NULL, NULL, 0, 0, NULL, 0 };
static li_type li_t_usize = { LI_TK_USIZE, NULL, NULL, 0, 0, NULL, 0 };
static li_type li_t_f32 = { LI_TK_F32, NULL, NULL, 0, 0, NULL, 0 };
static li_type li_t_f64 = { LI_TK_F64, NULL, NULL, 0, 0, NULL, 0 };
static li_type li_t_char = { LI_TK_CHAR, NULL, NULL, 0, 0, NULL, 0 };
static li_type li_t_str = { LI_TK_STR, NULL, NULL, 0, 0, NULL, 0 };
static li_type li_t_error = { LI_TK_ERROR, NULL, NULL, 0, 0, NULL, 0 };

const li_type *li_ty_unit(void) { return &li_t_unit; }
const li_type *li_ty_never(void) { return &li_t_never; }
const li_type *li_ty_bool(void) { return &li_t_bool; }
const li_type *li_ty_i8(void) { return &li_t_i8; }
const li_type *li_ty_i16(void) { return &li_t_i16; }
const li_type *li_ty_i32(void) { return &li_t_i32; }
const li_type *li_ty_i64(void) { return &li_t_i64; }
const li_type *li_ty_isize(void) { return &li_t_isize; }
const li_type *li_ty_u8(void) { return &li_t_u8; }
const li_type *li_ty_u16(void) { return &li_t_u16; }
const li_type *li_ty_u32(void) { return &li_t_u32; }
const li_type *li_ty_u64(void) { return &li_t_u64; }
const li_type *li_ty_usize(void) { return &li_t_usize; }
const li_type *li_ty_f32(void) { return &li_t_f32; }
const li_type *li_ty_f64(void) { return &li_t_f64; }
const li_type *li_ty_char(void) { return &li_t_char; }
const li_type *li_ty_str(void) { return &li_t_str; }
const li_type *li_ty_error(void) { return &li_t_error; }

/* 中文：结构相等，递归比较参数。 */
/* English: Structural equality, comparing parameters recursively. */
bool li_type_equal(const li_type *a, const li_type *b)
{
    if (a == NULL || b == NULL) {
        return a == b;
    }
    if (a == b) {
        return true;
    }
    if (a->kind != b->kind) {
        return false;
    }
    switch (a->kind) {
    case LI_TK_TUPLE:
        if (a->count != b->count) {
            return false;
        }
        for (size_t i = 0; i < a->count; i++) {
            if (!li_type_equal(a->elems[i], b->elems[i])) {
                return false;
            }
        }
        return true;
    case LI_TK_ARRAY:
        return a->array_len == b->array_len && li_type_equal(a->elem, b->elem);
    case LI_TK_REF:
    case LI_TK_MUT_REF:
    case LI_TK_RAW_CONST:
    case LI_TK_RAW_MUT:
    case LI_TK_GC:
    case LI_TK_RC:
    case LI_TK_ARC:
        return li_type_equal(a->elem, b->elem);
    case LI_TK_TYPE_PARAM:
    case LI_TK_STRUCT:
        return a->param_len == b->param_len &&
               (a->param_len == 0 || memcmp(a->param_name, b->param_name, a->param_len) == 0);
    default:
        return true;
    }
}

/* 中文：Copy 判定：整数、浮点、bool、char、()、共享引用、裸指针，以及全 Copy 元组/数组。 */
/* English: Copy classification: integers, floats, bool, char, (), shared references, raw pointers, and all-Copy tuples/arrays. */
bool li_type_is_copy(const li_type *t)
{
    if (t == NULL) {
        return false;
    }
    switch (t->kind) {
    case LI_TK_UNIT:
    case LI_TK_BOOL:
    case LI_TK_I8:
    case LI_TK_I16:
    case LI_TK_I32:
    case LI_TK_I64:
    case LI_TK_ISIZE:
    case LI_TK_U8:
    case LI_TK_U16:
    case LI_TK_U32:
    case LI_TK_U64:
    case LI_TK_USIZE:
    case LI_TK_F32:
    case LI_TK_F64:
    case LI_TK_CHAR:
    case LI_TK_STRUCT:
    case LI_TK_REF:
    case LI_TK_RAW_CONST:
    case LI_TK_RAW_MUT:
        return true;
    case LI_TK_TUPLE:
        for (size_t i = 0; i < t->count; i++) {
            if (!li_type_is_copy(t->elems[i])) {
                return false;
            }
        }
        return true;
    case LI_TK_ARRAY:
        return li_type_is_copy(t->elem);
    default:
        return false;
    }
}

/* 中文：是否整数类型（含 isize/usize）。 */
/* English: Whether the type is an integer (including isize/usize). */
bool li_type_is_int(const li_type *t)
{
    if (t == NULL) {
        return false;
    }
    switch (t->kind) {
    case LI_TK_I8:
    case LI_TK_I16:
    case LI_TK_I32:
    case LI_TK_I64:
    case LI_TK_ISIZE:
    case LI_TK_U8:
    case LI_TK_U16:
    case LI_TK_U32:
    case LI_TK_U64:
    case LI_TK_USIZE:
        return true;
    default:
        return false;
    }
}

/* 中文：是否浮点类型。 */
/* English: Whether the type is a float type. */
bool li_type_is_float(const li_type *t)
{
    if (t == NULL) {
        return false;
    }
    return t->kind == LI_TK_F32 || t->kind == LI_TK_F64;
}
