/* 中文：M5 基准内核的 C 参考实现：分支密集循环（n=250000）。 */
/* English: C reference for the M5 benchmark kernel: branch-heavy loop (n=250000). */
#include <stdint.h>

static int32_t branch_work(int32_t n)
{
    int32_t acc = 0;
    int32_t i = 0;
    while (i < n) {
        if ((i % 5) == 0) {
            acc = acc + 1;
        } else if ((i % 3) == 0) {
            acc = acc + 3;
        } else if ((i % 7) == 0) {
            acc = acc + 5;
        } else if ((i % 2) == 0) {
            acc = acc + 2;
        } else {
            acc = acc + 1;
        }
        if (acc > 1000000) {
            acc = acc - 1000000;
        }
        i = i + 1;
    }
    return acc;
}

int main(void)
{
    return (int)(branch_work(250000) % 251);
}
