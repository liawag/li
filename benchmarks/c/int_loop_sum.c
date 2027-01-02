/* 中文：M5 基准内核的 C 参考实现：整数循环求和，累加 i % 97（n=500000）。 */
/* English: C reference for the M5 benchmark kernel: integer loop sum accumulating i % 97 (n=500000). */
#include <stdint.h>

static int32_t loop_sum(int32_t n)
{
    int32_t acc = 0;
    int32_t i = 1;
    while (i <= n) {
        acc = acc + (i % 97);
        i = i + 1;
    }
    return acc;
}

int main(void)
{
    return (int)(loop_sum(500000) % 251);
}
