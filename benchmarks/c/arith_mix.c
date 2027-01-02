/* 中文：M5 基准内核的 C 参考实现：算术混合循环（n=200000）。 */
/* English: C reference for the M5 benchmark kernel: arithmetic-mix loop (n=200000). */
#include <stdint.h>

static int32_t arith(int32_t n)
{
    int32_t acc = 3;
    int32_t i = 1;
    while (i <= n) {
        acc = (acc * 3 + i) % 1000003;
        acc = acc + (i / 7) % 13;
        i = i + 1;
    }
    return acc;
}

int main(void)
{
    return (int)(arith(200000) % 251);
}
