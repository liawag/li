/* 中文：JSON-RPC / DAP 内容长度帧与最小 JSON 读取辅助（工具链共用）。 */
/* English: Content-Length framing and minimal JSON reader helpers shared by JSON-RPC/DAP tools. */
#ifndef LI_PROTOCOL_H
#define LI_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

/* 中文：从流读取一条 Content-Length 帧；返回 malloc 的消息体，EOF 返回 NULL。 */
/* English: Read one Content-Length frame from stream; returns malloc'd body, NULL on EOF. */
char *li_proto_read_message(FILE *in, size_t *len_out);

/* 中文：写入一条 Content-Length 帧。 */
/* English: Write one Content-Length frame. */
bool li_proto_write_message(FILE *out, const char *json, size_t len);

/* 中文：把字符串按 JSON 字符串规则转义写入缓冲区（不含首尾引号）。 */
/* English: Escape a string body per JSON string rules (without surrounding quotes). */
void li_json_escape(const char *s, size_t len, char *out, size_t cap);

/* 中文：提取顶层/嵌套对象中指定键的字符串值（支持常见转义与 \uXXXX）。找到返回 true。 */
/* English: Extract a string value for a key from a JSON object (handles common escapes and \uXXXX). */
bool li_json_get_string(const char *json, const char *key, char *out,
                        size_t cap);

/* 中文：提取整数值（找到返回 true）。 */
/* English: Extract an integer value (returns true when found). */
bool li_json_get_int(const char *json, const char *key, long *out);

/* 中文：复制原始 id 字段（数字或字符串）用于响应回显。 */
/* English: Copy the raw id field (number or string) for response echo. */
bool li_json_get_id(const char *json, char *out, size_t cap);

#endif
