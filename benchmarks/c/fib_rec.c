/* 中文：M5 基准内核的 C 参考实现：递归斐波那契 fib(24)。 */
/* English: C reference for the M5 benchmark kernel: recursive Fibonacci fib(24). */
#include <stdint.h>

static int32_t fib(int32_t n)
{
    if (n < 2) {
        return n;
    }
    return fib(n - 1) + fib(n - 2);
}

int main(void)
{
    return (int)(fib(24) % 251);
}
