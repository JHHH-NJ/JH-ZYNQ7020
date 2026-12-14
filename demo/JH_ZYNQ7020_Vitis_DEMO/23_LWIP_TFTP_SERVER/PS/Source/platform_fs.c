/*
 * SD 卡 FAT 文件系统初始化模块
 * 自动挂载 0:/ 分区，未格式化时自动执行 FAT 格式化并重新挂载
 */
#include "ff.h"
#include "xil_printf.h"
#include "platform_fs.h"

int platform_init_fs(void)
{
    static FATFS fatfs;
    static const MKFS_PARM mkfs_opt = {FM_ANY, 0, 0, 0, 0};
    FRESULT res;
    const TCHAR *path = "0:/";
    BYTE work[FF_MAX_SS];

    res = f_mount(&fatfs, path, 1);
    if (res != FR_OK) {
        xil_printf("Volume is not FAT formatted; formatting FAT\r\n");
        res = f_mkfs(path, &mkfs_opt, work, sizeof(work));
        if (res != FR_OK) {
            xil_printf("Unable to format FATfs (err=%d)\r\n", res);
            return -1;
        }

        res = f_mount(&fatfs, path, 1);
        if (res != FR_OK) {
            xil_printf("Unable to mount FATfs (err=%d)\r\n", res);
            return -1;
        }
    }

    xil_printf("File system initialization successful\r\n");
    return 0;
}
