#include "xv_demosaic.h"
#include "config.h"
#include "demosaic.h"

int demosaic_init(void)
{
    XV_demosaic demosaic;
    XV_demosaic_Config *demosaic_cfg;

    demosaic_cfg = XV_demosaic_LookupConfig(XPAR_V_DEMOSAIC_0_DEVICE_ID);
    if (demosaic_cfg == NULL) {
        xil_printf("XV_demosaic_LookupConfig() failed\r\n");
        return XST_FAILURE;
    }
    if (XV_demosaic_CfgInitialize(&demosaic, demosaic_cfg,
                                  demosaic_cfg->BaseAddress) !=
        XST_SUCCESS) {
        xil_printf("XV_demosaic_CfgInitialize() failed\r\n");
        return XST_FAILURE;
    }

    // 配置图像宽高与 OV5640 Bayer 相位 (BGGR = 3)
    XV_demosaic_Set_HwReg_width(&demosaic, VIDEO_COLUMNS);
    XV_demosaic_Set_HwReg_height(&demosaic, VIDEO_ROWS);
    XV_demosaic_Set_HwReg_bayer_phase(&demosaic, 3);

    if (!XV_demosaic_IsReady(&demosaic)) {
        xil_printf("Demosaic core not ready\r\n");
        return XST_FAILURE;
    }
    XV_demosaic_EnableAutoRestart(&demosaic);
    XV_demosaic_Start(&demosaic);

    xil_printf("Demosaic module initialized\r\n");
    return XST_SUCCESS;
}
