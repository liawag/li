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

int main(void)
{
    test_keywords_bilingual();
    test_identifiers();
    test_numbers();
    test_strings_and_chars();
    test_trivia_and_errors();
    test_operators();
    test_buf();

    printf("%d tests, %d failed\n", tests_run, tests_failed);
    return tests_failed == 0 ? 0 : 1;
}
