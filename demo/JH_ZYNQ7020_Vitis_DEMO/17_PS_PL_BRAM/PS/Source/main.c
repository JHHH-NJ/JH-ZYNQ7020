#include <stdio.h>
#include <string.h>
#include "xil_printf.h"
#include "pl_rd_bram.h"
#include "xbram.h"

/* 自定义 IP 基地址与控制寄存器偏移 */
#define PL_BRAM_BASE       XPAR_PL_RD_BRAM_0_S00_AXI_BASEADDR
#define PL_BRAM_START      PL_RD_BRAM_S00_AXI_SLV_REG0_OFFSET
#define PL_BRAM_START_ADDR PL_RD_BRAM_S00_AXI_SLV_REG1_OFFSET
#define PL_BRAM_LEN        PL_RD_BRAM_S00_AXI_SLV_REG2_OFFSET

#define START_ADDR         0   /* BRAM 字起始编号，范围 0~1023 */
#define BRAM_DATA_BYTE     4   /* 单次 AXI 读写占 4 字节 */

char ch_data[1024];
int ch_data_len;

void str_wr_bram(void);
void str_rd_bram(void);

int main(void)
{
    while (1) {
        printf("Please enter data to read and write BRAM\r\n");
        scanf("%1023s", ch_data);
        ch_data_len = strlen(ch_data);

        str_wr_bram();
        str_rd_bram();
    }
}

/* 将串口字符串写入 BRAM，并配置自定义 IP 启动 PL 侧读取 */
void str_wr_bram(void)
{
    int i = 0;
    int wr_cnt = 0;
    int byte_start = BRAM_DATA_BYTE * START_ADDR;
    int byte_end = BRAM_DATA_BYTE * (START_ADDR + ch_data_len);

    for (i = byte_start; i < byte_end; i += BRAM_DATA_BYTE) {
        XBram_WriteReg(XPAR_BRAM_0_BASEADDR, i, ch_data[wr_cnt]);
        wr_cnt++;
    }

    PL_RD_BRAM_mWriteReg(PL_BRAM_BASE, PL_BRAM_LEN,
        BRAM_DATA_BYTE * ch_data_len);
    PL_RD_BRAM_mWriteReg(PL_BRAM_BASE, PL_BRAM_START_ADDR,
        byte_start);
    PL_RD_BRAM_mWriteReg(PL_BRAM_BASE, PL_BRAM_START, 1);
    PL_RD_BRAM_mWriteReg(PL_BRAM_BASE, PL_BRAM_START, 0);
}

/* 通过 AXI BRAM 控制器逐字节单元读回并打印检验 */
void str_rd_bram(void)
{
    int read_data = 0;
    int i = 0;
    int byte_start = BRAM_DATA_BYTE * START_ADDR;
    int byte_end = BRAM_DATA_BYTE * (START_ADDR + ch_data_len);

    for (i = byte_start; i < byte_end; i += BRAM_DATA_BYTE) {
        read_data = XBram_ReadReg(XPAR_BRAM_0_BASEADDR, i);
        printf("BRAM address is %d\t,Read data is %c\r\n",
            i / BRAM_DATA_BYTE, read_data);
    }
}
