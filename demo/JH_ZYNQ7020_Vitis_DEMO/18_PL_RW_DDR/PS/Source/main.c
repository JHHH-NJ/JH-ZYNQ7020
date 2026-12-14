#include <stdio.h>
#include "xil_cache.h"
#include "xil_printf.h"
#include "xil_io.h"

int main(void)
{
    int i;
    char c;

    /* 关闭数据缓存，避免读出 Cache 中的旧值而非 DDR3 真实数据 */
    Xil_DCacheDisable();
    printf("AXI4 PL DDR TEST!\r\n");

    while (1) {
        scanf("%c", &c);
        if (c == 'c') {
            printf("start\r\n");
            for (i = 0; i < 4096; i += 4) {
                printf("%d is %d\r\n", i, (int)Xil_In32(0x10000000 + i));
            }
        }
    }

    return 0;
}
