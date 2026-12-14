#include <string.h>
#include "xparameters.h"
#include "xil_printf.h"
#include "ff.h"                     // FATFS 文件系统（xilffs）
#include "xdevcfg.h"

#define FILE_NAME   "JH_ZYNQ.txt"

char src_str[32] = "JH-ZYNQ7020";   // 待写入文本内容
static FATFS fatfs;                 // FATFS 工作区对象

// 初始化并挂载 SD（TF）卡文件系统，若未格式化则自动格式化为 FAT
int platform_init_fs(void)
{
    FRESULT status;
    TCHAR *Path = "0:/";
    BYTE work[FF_MAX_SS];

    status = f_mount(&fatfs, Path, 1);
    if (status != FR_OK) {
        xil_printf("Volume is not FAT formatted; formatting FAT\r\n");
        status = f_mkfs(Path, 0, work, sizeof(work));
        if (status != FR_OK) {
            xil_printf("Unable to format FATfs\r\n");
            return -1;
        }
        status = f_mount(&fatfs, Path, 1);
        if (status != FR_OK) {
            xil_printf("Unable to mount FATfs\r\n");
            return -1;
        }
    }
    return 0;
}

// 挂载 SD 卡封装函数
int sd_mount(void)
{
    int status;

    status = platform_init_fs();
    if (status) {
        xil_printf("ERROR: f_mount returned %d!\r\n", status);
        return XST_FAILURE;
    }
    return XST_SUCCESS;
}

// 向 SD 卡指定文件写入数据
int sd_write_data(char *file_name, UINTPTR src_addr, u32 byte_len)
{
    FIL fil;
    UINT bw;
    FRESULT rc;

    rc = f_open(&fil, file_name, FA_CREATE_ALWAYS | FA_WRITE);
    if (rc != FR_OK) {
        return XST_FAILURE;
    }
    f_lseek(&fil, 0);
    rc = f_write(&fil, (void *)src_addr, byte_len, &bw);
    f_close(&fil);
    return (rc == FR_OK) ? XST_SUCCESS : XST_FAILURE;
}

// 从 SD 卡指定文件读取数据
int sd_read_data(char *file_name, UINTPTR dst_addr, u32 byte_len)
{
    FIL fil;
    UINT br;
    FRESULT rc;

    rc = f_open(&fil, file_name, FA_READ);
    if (rc != FR_OK) {
        return XST_FAILURE;
    }
    f_lseek(&fil, 0);
    rc = f_read(&fil, (void *)dst_addr, byte_len, &br);
    f_close(&fil);
    return (rc == FR_OK) ? XST_SUCCESS : XST_FAILURE;
}

int main(void)
{
    int status;
    u32 len;
    char dest_str[32] = "";

    status = sd_mount();
    if (status != XST_SUCCESS) {
        xil_printf("Failed to open SD card!\r\n");
        return XST_FAILURE;
    }
    xil_printf("Success to open SD card!\r\n");

    len = (u32)strlen(src_str);
    sd_write_data(FILE_NAME, (UINTPTR)src_str, len);
    sd_read_data(FILE_NAME, (UINTPTR)dest_str, len);

    if (strcmp(src_str, dest_str) == 0) {
        xil_printf("src_str is equal to dest_str, "
                   "SD card test success!\r\n");
    } else {
        xil_printf("src_str is not equal to dest_str, "
                   "SD card test failed!\r\n");
    }

    return XST_SUCCESS;
}
