/* 中文：C ABI 黄金向量参考实现（仅测试期由宿主 C 编译器构建，不进入 li 生成路径）。 */
/* English: C ABI golden vector reference implementation (built by host C compiler for tests only; never in li's generation path). */
#include <stdbool.h>
#include <stdio.h>

int ffi_ret0(void) { return 7; }
int ffi_add1(int x) { return x + 1; }
int ffi_mix(int a, int b, int c, int d, int e, int f)
{
    return a * 2 + b - c + d * 3 - e + f;
}
int ffi_sum8(int a, int b, int c, int d, int e, int f, int g, int h)
{
    return a + b + c + d + e + f + g + h;
}
bool ffi_flag(bool b) { return !b; }

int main(void)
{
    printf("ffi_ret0() = %d\n", ffi_ret0());
    printf("ffi_add1(35) = %d\n", ffi_add1(35));
    printf("ffi_mix(3,5,7,11,13,17) = %d\n", ffi_mix(3, 5, 7, 11, 13, 17));
    printf("ffi_sum8(1,2,3,4,5,6,7,8) = %d\n",
           ffi_sum8(1, 2, 3, 4, 5, 6, 7, 8));
    printf("ffi_flag(true) = %s\n", ffi_flag(true) ? "true" : "false");
    printf("ffi_flag(false) = %s\n", ffi_flag(false) ? "true" : "false");
    return 0;
}
