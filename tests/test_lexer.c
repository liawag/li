/* 中文：词法分析器单元测试；所有断言均为可执行检查。 */
/* English: Lexer unit tests; every assertion is an executable check. */
#include "li/base.h"
#include "li/lexer.h"

#include <stdio.h>
#include <string.h>

static int tests_run = 0;
static int tests_failed = 0;

#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
            tests_failed++;                                                    \
        }                                                                      \
    } while (0)

static li_lex_result lex_ok(const char *src, size_t len)
{
    li_lex_result r;
    bool ok = li_lex(src, len, &r);
    CHECK(ok);
    CHECK(r.diag_count == 0);
    return r;
}

static void test_keywords_bilingual(void)
{
    tests_run++;
    li_lex_result a = lex_ok("fn", 2);
    li_lex_result b = lex_ok("函", 3);
    CHECK(a.token_count == 2);
    CHECK(b.token_count == 2);
    CHECK(a.tokens[0].kind == LI_TT_KEYWORD);
    CHECK(b.tokens[0].kind == LI_TT_KEYWORD);
    CHECK(a.tokens[0].kw == LI_KW_FN);
    CHECK(b.tokens[0].kw == LI_KW_FN);
    CHECK(a.tokens[1].kind == LI_TT_EOF);
    CHECK(a.tokens[0].col == 1);
    CHECK(b.tokens[0].col == 1);
    li_lex_result_free(&a);
    li_lex_result_free(&b);
}

static void test_identifiers(void)
{
    tests_run++;
    li_lex_result r = lex_ok("foo 变量 r#match _x9", strlen("foo 变量 r#match _x9"));
    CHECK(r.token_count == 5);
    CHECK(r.tokens[0].kind == LI_TT_IDENT);
    CHECK(r.tokens[1].kind == LI_TT_IDENT);
    CHECK(r.tokens[2].kind == LI_TT_IDENT);
    CHECK(r.tokens[2].len == 7);
    CHECK(r.tokens[3].kind == LI_TT_IDENT);
    li_lex_result_free(&r);

    tests_run++;
    li_lex_result bad;
    CHECK(li_lex("r#_", 3, &bad));
    CHECK(bad.diag_count == 1);
    CHECK(strcmp(bad.diags[0].code, "LI-LEX-0002") == 0);
    li_lex_result_free(&bad);
}

static void test_numbers(void)
{
    tests_run++;
    li_lex_result r = lex_ok("0 42 1_000 0xFF 0o17 0b1010 3.14 1e9 2.5e-3f32", strlen("0 42 1_000 0xFF 0o17 0b1010 3.14 1e9 2.5e-3f32"));
    CHECK(r.token_count == 10);
    CHECK(r.tokens[0].kind == LI_TT_INTEGER);
    CHECK(r.tokens[3].kind == LI_TT_INTEGER);
    CHECK(r.tokens[6].kind == LI_TT_FLOAT);
    CHECK(r.tokens[7].kind == LI_TT_FLOAT);
    CHECK(r.tokens[8].kind == LI_TT_FLOAT);
    li_lex_result_free(&r);

    tests_run++;
    li_lex_result bad;
    CHECK(li_lex("0123", 4, &bad));
    CHECK(bad.diag_count == 1);
    CHECK(strcmp(bad.diags[0].code, "LI-LEX-0005") == 0);
    li_lex_result_free(&bad);
}

static void test_strings_and_chars(void)
{
    tests_run++;
    li_lex_result r = lex_ok("\"hello\\n\" r#\"raw\"# b\"bytes\" c\"cstr\" "
                             "'a' b'\\x7f' '\\u{4E2D}' 'static",
                      strlen("\"hello\\n\" r#\"raw\"# b\"bytes\" c\"cstr\" "
                             "'a' b'\\x7f' '\\u{4E2D}' 'static"));
    CHECK(r.diag_count == 0);
    CHECK(r.tokens[0].kind == LI_TT_STRING);
    CHECK(r.tokens[1].kind == LI_TT_STRING);
    CHECK(r.tokens[2].kind == LI_TT_BYTE_STRING);
    CHECK(r.tokens[3].kind == LI_TT_C_STRING);
    CHECK(r.tokens[4].kind == LI_TT_CHAR);
    CHECK(r.tokens[5].kind == LI_TT_BYTE_CHAR);
    CHECK(r.tokens[6].kind == LI_TT_CHAR);
    CHECK(r.tokens[7].kind == LI_TT_LIFETIME);
    li_lex_result_free(&r);

    tests_run++;
    li_lex_result bad;
    CHECK(li_lex("''", 2, &bad));
    CHECK(bad.diag_count == 1);
    CHECK(strcmp(bad.diags[0].code, "LI-LEX-0006") == 0);
    li_lex_result_free(&bad);

    tests_run++;
    li_lex_result raw;
    CHECK(li_lex("r##\"a\"#b\"##", strlen("r##\"a\"#b\"##"), &raw));
    CHECK(raw.diag_count == 0);
    CHECK(raw.tokens[0].kind == LI_TT_STRING);
    CHECK(raw.tokens[0].len == 11);
    li_lex_result_free(&raw);
}

static void test_trivia_and_errors(void)
{
    tests_run++;
    li_lex_result r = lex_ok("/* outer /* inner */ end */ // line\nx", strlen("/* outer /* inner */ end */ // line\nx"));
    CHECK(r.token_count == 2);
    CHECK(r.tokens[0].line == 2);
    CHECK(r.tokens[0].col == 1);
    li_lex_result_free(&r);

    tests_run++;
    li_lex_result bad;
    CHECK(li_lex("/* never closed", 15, &bad));
    CHECK(bad.diag_count == 1);
    CHECK(strcmp(bad.diags[0].code, "LI-LEX-0003") == 0);
    li_lex_result_free(&bad);

    tests_run++;
    li_lex_result utf;
    CHECK(li_lex("\xFF", 1, &utf));
    CHECK(utf.diag_count == 1);
    CHECK(strcmp(utf.diags[0].code, "LI-LEX-0001") == 0);
    li_lex_result_free(&utf);

    tests_run++;
    li_lex_result bom;
    CHECK(li_lex("\xEF\xBB\xBFx", 4, &bom));
    CHECK(bom.token_count == 2);
    CHECK(bom.tokens[0].kind == LI_TT_IDENT);
    CHECK(bom.tokens[1].kind == LI_TT_EOF);
    li_lex_result_free(&bom);
}

static void test_operators(void)
{
    tests_run++;
    li_lex_result r = lex_ok("<<= >>= ..= ... -> => ? +| <<%", strlen("<<= >>= ..= ... -> => ? +| <<%"));
    CHECK(r.diag_count == 0);
    CHECK(r.token_count == 10);
    CHECK(r.tokens[0].kind == LI_TT_SHLEQ);
    CHECK(r.tokens[1].kind == LI_TT_SHREQ);
    CHECK(r.tokens[2].kind == LI_TT_DOTDOTEQ);
    CHECK(r.tokens[3].kind == LI_TT_DOTDOTDOT);
    CHECK(r.tokens[4].kind == LI_TT_ARROW);
    CHECK(r.tokens[5].kind == LI_TT_FATARROW);
    CHECK(r.tokens[6].kind == LI_TT_QUESTION);
    CHECK(r.tokens[7].kind == LI_TT_PLUSPIPE);
    CHECK(r.tokens[8].kind == LI_TT_SHLPCT);
    li_lex_result_free(&r);
}

static void test_buf(void)
{
    tests_run++;
    li_buf b;
    li_buf_init(&b);
    CHECK(li_buf_append(&b, "hello", 5));
    CHECK(li_buf_append_byte(&b, ' '));
    CHECK(li_buf_append(&b, "world", 5));
    CHECK(b.len == 11);
    CHECK(memcmp(b.data, "hello world", 11) == 0);
    li_buf_free(&b);

    tests_run++;
    li_strview x = li_sv("abc");
    li_strview y = li_sv_n("abcdef", 3);
    CHECK(li_sv_eq(x, y));
    CHECK(li_sv_cmp(x, li_sv("abd")) < 0);
}

typedef struct {
    const char *en;
    const char *zh;
    li_kw kw;
} kw_pair;

static void test_all_keywords_bilingual(void)
{
    static const kw_pair pairs[] = {
        { "as", "为", LI_KW_AS },
        { "async", "异步", LI_KW_ASYNC },
        { "await", "等待", LI_KW_AWAIT },
        { "break", "跳出", LI_KW_BREAK },
        { "catch", "捕获", LI_KW_CATCH },
        { "const", "常量", LI_KW_CONST },
        { "continue", "继续", LI_KW_CONTINUE },
        { "crate", "本包", LI_KW_CRATE },
        { "dyn", "动态", LI_KW_DYN },
        { "else", "否则", LI_KW_ELSE },
        { "enum", "枚举", LI_KW_ENUM },
        { "exception", "异常", LI_KW_EXCEPTION },
        { "extern", "外部", LI_KW_EXTERN },
        { "false", "假", LI_KW_FALSE },
        { "fn", "函", LI_KW_FN },
        { "for", "对", LI_KW_FOR },
        { "if", "若", LI_KW_IF },
        { "impl", "实现", LI_KW_IMPL },
        { "in", "于", LI_KW_IN },
        { "let", "令", LI_KW_LET },
        { "loop", "循环", LI_KW_LOOP },
        { "macro", "宏", LI_KW_MACRO },
        { "match", "匹配", LI_KW_MATCH },
        { "mod", "模块", LI_KW_MOD },
        { "move", "移动", LI_KW_MOVE },
        { "mut", "可变", LI_KW_MUT },
        { "null", "空", LI_KW_NULL },
        { "pkg", "包内", LI_KW_PKG },
        { "priv", "私有", LI_KW_PRIV },
        { "pub", "公开", LI_KW_PUB },
        { "ref", "引用", LI_KW_REF },
        { "return", "返回", LI_KW_RETURN },
        { "self", "自身", LI_KW_SELF },
        { "Self", "本类型", LI_KW_SELF_TYPE },
        { "static", "静态", LI_KW_STATIC },
        { "struct", "结构", LI_KW_STRUCT },
        { "super", "父模块", LI_KW_SUPER },
        { "throw", "抛出", LI_KW_THROW },
        { "throws", "可抛", LI_KW_THROWS },
        { "trait", "特征", LI_KW_TRAIT },
        { "true", "真", LI_KW_TRUE },
        { "try", "尝试", LI_KW_TRY },
        { "type", "类型", LI_KW_TYPE },
        { "union", "联合", LI_KW_UNION },
        { "unsafe", "不安全", LI_KW_UNSAFE },
        { "use", "导入", LI_KW_USE },
        { "where", "其中", LI_KW_WHERE },
        { "while", "当", LI_KW_WHILE },
    };
    tests_run++;
    for (size_t i = 0; i < sizeof(pairs) / sizeof(pairs[0]); i++) {
        li_lex_result a;
        li_lex_result b;
        CHECK(li_lex(pairs[i].en, strlen(pairs[i].en), &a));
        CHECK(li_lex(pairs[i].zh, strlen(pairs[i].zh), &b));
        CHECK(a.diag_count == 0 && b.diag_count == 0);
        CHECK(a.token_count == 2 && b.token_count == 2);
        CHECK(a.tokens[0].kind == LI_TT_KEYWORD);
        CHECK(b.tokens[0].kind == LI_TT_KEYWORD);
        CHECK(a.tokens[0].kw == pairs[i].kw);
        CHECK(b.tokens[0].kw == pairs[i].kw);
        li_lex_result_free(&a);
        li_lex_result_free(&b);
    }
}

static void test_lexer_modes_and_unicode(void)
{
    tests_run++;
    const char *shebang_src = "#!/usr/bin/env li\nreturn42;";
    li_lex_result shebang;
    CHECK(li_lex(shebang_src, strlen(shebang_src), &shebang));
    CHECK(shebang.diag_count == 1);
    CHECK(strcmp(shebang.diags[0].code, "LI-LEX-0002") == 0);
    li_lex_result_free(&shebang);

    tests_run++;
    li_lex_options opts = { true, false };
    li_lex_result script;
    const char *script_src = "#!/usr/bin/env li\nx";
    CHECK(li_lex_ex(script_src, strlen(script_src), opts, &script));
    CHECK(script.diag_count == 0);
    CHECK(script.token_count == 2);
    CHECK(script.tokens[0].kind == LI_TT_IDENT);
    CHECK(script.tokens[0].line == 2);
    li_lex_result_free(&script);

    tests_run++;
    li_lex_result dollar;
    CHECK(li_lex("$x", 2, &dollar));
    CHECK(dollar.diag_count == 1);
    CHECK(strcmp(dollar.diags[0].code, "LI-LEX-0008") == 0);
    li_lex_result_free(&dollar);

    tests_run++;
    li_lex_options macro = { false, true };
    li_lex_result macro_r;
    CHECK(li_lex_ex("$x", 2, macro, &macro_r));
    CHECK(macro_r.diag_count == 0);
    CHECK(macro_r.tokens[0].kind == LI_TT_DOLLAR);
    li_lex_result_free(&macro_r);

    tests_run++;
    li_lex_result nbsp;
    CHECK(li_lex("\xC2\xA0x", 3, &nbsp));
    CHECK(nbsp.diag_count == 1);
    CHECK(strcmp(nbsp.diags[0].code, "LI-LEX-0002") == 0);
    li_lex_result_free(&nbsp);

    tests_run++;
    const char *idents = "αβγ 变量 مرحبا";
    li_lex_result unicode;
    CHECK(li_lex(idents, strlen(idents), &unicode));
    CHECK(unicode.diag_count == 0);
    CHECK(unicode.token_count == 4);
    CHECK(unicode.tokens[0].kind == LI_TT_IDENT);
    CHECK(unicode.tokens[1].kind == LI_TT_IDENT);
    CHECK(unicode.tokens[2].kind == LI_TT_IDENT);
    li_lex_result_free(&unicode);

    tests_run++;
    li_lex_result zwsp;
    CHECK(li_lex("a\xE2\x80\x8B" "b", 5, &zwsp));
    CHECK(zwsp.diag_count == 1);
    CHECK(strcmp(zwsp.diags[0].code, "LI-LEX-0002") == 0);
    li_lex_result_free(&zwsp);
}

static void test_doc_comments_and_literals(void)
{
    tests_run++;
    const char *src = "/// outer doc\n//! inner doc\npub fn x() {}";
    li_lex_result r;
    CHECK(li_lex(src, strlen(src), &r));
    CHECK(r.diag_count == 0);
    CHECK(r.tokens[0].kind == LI_TT_KEYWORD);
    CHECK(r.tokens[0].line == 3);
    li_lex_result_free(&r);

    tests_run++;
    li_lex_result cstr;
    CHECK(li_lex("c\"a\\0b\"", 7, &cstr));
    CHECK(cstr.diag_count == 1);
    CHECK(strcmp(cstr.diags[0].code, "LI-LEX-0007") == 0);
    li_lex_result_free(&cstr);

    tests_run++;
    li_lex_result bchar;
    CHECK(li_lex("b'\\x80' '中'", strlen("b'\\x80' '中'"), &bchar));
    CHECK(bchar.diag_count == 0);
    CHECK(bchar.tokens[0].kind == LI_TT_BYTE_CHAR);
    CHECK(bchar.tokens[1].kind == LI_TT_CHAR);
    li_lex_result_free(&bchar);

    tests_run++;
    li_lex_result bchar_bad;
    CHECK(li_lex("b'中'", strlen("b'中'"), &bchar_bad));
    CHECK(bchar_bad.diag_count == 1);
    CHECK(strcmp(bchar_bad.diags[0].code, "LI-LEX-0006") == 0);
    li_lex_result_free(&bchar_bad);

    tests_run++;
    li_lex_result num_ok;
    CHECK(li_lex("42i64 1_0u32 3.5f32 1e-3", strlen("42i64 1_0u32 3.5f32 1e-3"), &num_ok));
    CHECK(num_ok.diag_count == 0);
    CHECK(num_ok.token_count == 5);
    li_lex_result_free(&num_ok);

    tests_run++;
    li_lex_result num_bad;
    CHECK(li_lex("1e 0x", 5, &num_bad));
    CHECK(num_bad.diag_count == 2);
    CHECK(strcmp(num_bad.diags[0].code, "LI-LEX-0005") == 0);
    CHECK(strcmp(num_bad.diags[1].code, "LI-LEX-0005") == 0);
    li_lex_result_free(&num_bad);
}


static void test_token_coverage_and_diagnostics(void)
{
    tests_run++;
    li_lex_result lifetimes;
    const char *lifetimes_src = "'a 'static '_ 'label:";
    CHECK(li_lex(lifetimes_src, strlen(lifetimes_src), &lifetimes));
    CHECK(lifetimes.diag_count == 0);
    CHECK(lifetimes.token_count == 6);
    CHECK(lifetimes.tokens[0].kind == LI_TT_LIFETIME);
    CHECK(lifetimes.tokens[1].kind == LI_TT_LIFETIME);
    CHECK(lifetimes.tokens[2].kind == LI_TT_LIFETIME);
    CHECK(lifetimes.tokens[3].kind == LI_TT_LIFETIME);
    CHECK(lifetimes.tokens[4].kind == LI_TT_COLON);
    li_lex_result_free(&lifetimes);

    tests_run++;
    li_lex_result boms;
    const char *boms_src = "\xEF\xBB\xBFx\xEF\xBB\xBF";
    CHECK(li_lex(boms_src, strlen(boms_src), &boms));
    CHECK(boms.diag_count == 1);
    CHECK(strcmp(boms.diags[0].code, "LI-LEX-0002") == 0);
    li_lex_result_free(&boms);

    tests_run++;
    li_lex_result unclosed;
    const char *unclosed_src = "\"never closed";
    CHECK(li_lex(unclosed_src, strlen(unclosed_src), &unclosed));
    CHECK(unclosed.diag_count == 1);
    CHECK(strcmp(unclosed.diags[0].code, "LI-LEX-0004") == 0);
    li_lex_result_free(&unclosed);

    tests_run++;
    li_lex_result all_ops;
    const char *ops = "()[]{} ,;: :: -> => . .. ..= ... @ ? $ "
                      "+ - * / % & && | || ^ ! << >> == != < <= > >= = "
                      "+= -= *= /= %= &= |= ^= <<= >>= "
                      "+? -? *? +% -% *% +| -| *| <<% >>%";
    CHECK(li_lex(ops, strlen(ops), &all_ops));
    CHECK(all_ops.diag_count == 1); /* 中文：只有 `$` 在宏外报错。 / English: only `$` outside macros is diagnosed. */
    CHECK(strcmp(all_ops.diags[0].code, "LI-LEX-0008") == 0);
    li_lex_result_free(&all_ops);
}

int main(void)
{
    test_keywords_bilingual();
    test_all_keywords_bilingual();
    test_identifiers();
    test_numbers();
    test_strings_and_chars();
    test_trivia_and_errors();
    test_operators();
    test_buf();
    test_lexer_modes_and_unicode();
    test_doc_comments_and_literals();
    test_token_coverage_and_diagnostics();

    printf("%d tests, %d failed\n", tests_run, tests_failed);
    return tests_failed == 0 ? 0 : 1;
}
