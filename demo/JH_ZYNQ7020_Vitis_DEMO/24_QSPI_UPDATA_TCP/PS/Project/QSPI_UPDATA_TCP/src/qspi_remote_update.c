/*
 * 基于 TCP 的 QSPI Flash 远程升级服务端模块
 * 监听 TCP 6789 端口接收 BOOT.bin，响应 update / clear 命令完成烧录
 */
#include <stdio.h>
#include <string.h>
#include "lwip/err.h"
#include "lwip/tcp.h"
#include "netif/xadapter.h"
#include "qspi_remote_update.h"
#include "xil_printf.h"

extern struct netif server_netif;

u8 start_update_flag = 0;
u8 rxbuffer[MAX_FLASH_LEN];
u32 total_bytes = 0;
struct tcp_pcb *c_pcb = NULL;

void print_app_header(void)
{
    xil_printf("\r\n-----QSPI remote update ------\r\n");
}

// 同步向串口与 TCP 客户端打印擦写/校验百分比进度
void process_print(u8 percent)
{
    static const char *labels[] = {
        "0%..", "10%..", "20%..", "30%..", "40%..",
        "50%..", "60%..", "70%..", "80%..", "90%..", "100%\r\n"
    };
    if (percent <= 10) {
        sent_msg(labels[percent]);
        xil_printf("%s", labels[percent]);
    }
}

// 将 DDR3 缓冲区中接收到的 BOOT.bin 写入 QSPI Flash 并校验
int transfer_data(void)
{
    char msg[64];
    if (start_update_flag) {
        xil_printf("\r\nStart QSPI Update!\r\n");
        xil_printf("file size of BOOT.bin is %lu Bytes\r\n",
                   (unsigned long)total_bytes);
        sprintf(msg, "file size of BOOT.bin is %lu Bytes\r\n",
                (unsigned long)total_bytes);
        sent_msg(msg);
        if (qspi_update(total_bytes, rxbuffer) != XST_SUCCESS) {
            sent_msg("Update Qspi Error!\r\n");
            xil_printf("Update Qspi Error!\r\n");
        } else {
            total_bytes = 0;
        }
    }
    start_update_flag = 0;
    return 0;
}

// 获取当前全局定时器时间（单位：秒）
float get_time_s(void)
{
    XTime t_cur = 0;
    XTime_GetTime(&t_cur);
    return (t_cur / (float)COUNTS_PER_SECOND);
}

// 向已连接的 TCP 客户端发送提示信息并推进以太网接收处理
void sent_msg(const char *msg)
{
    err_t err;
    size_t len;

    if (c_pcb == NULL || msg == NULL) {
        return;
    }
    len = strlen(msg);
    tcp_nagle_disable(c_pcb);
    xemacif_input(&server_netif);

    if (tcp_sndbuf(c_pcb) > len) {
        err = tcp_write(c_pcb, msg, len, TCP_WRITE_FLAG_COPY);
        if (err != ERR_OK) {
            xil_printf("tcp_server: Error on tcp_write: %d\r\n", err);
        }
        err = tcp_output(c_pcb);
        if (err != ERR_OK) {
            xil_printf("tcp_server: Error on tcp_output: %d\r\n", err);
        }
        xemacif_input(&server_netif);
    } else {
        xil_printf("no space in tcp_sndbuf\r\n");
    }
}

// TCP 接收回调：解析控制命令或将固件分片追加至 rxbuffer
static err_t recv_callback(void *arg, struct tcp_pcb *tpcb,
                           struct pbuf *p, err_t err)
{
    struct pbuf *q;

    if (!p) {
        tcp_close(tpcb);
        tcp_recv(tpcb, NULL);
        if (c_pcb == tpcb) {
            c_pcb = NULL;
        }
        xil_printf("tcp connection closed\r\n");
        return ERR_OK;
    }

    q = p;
    if (q->tot_len == 6 && !(memcmp("update", p->payload, 6))) {
        start_update_flag = 1;
        sent_msg("\r\nStart QSPI Update\r\n");
    } else if (q->tot_len == 5 && !(memcmp("clear", p->payload, 5))) {
        start_update_flag = 0;
        total_bytes = 0;
        sent_msg("Clear received data\r\n");
        xil_printf("Clear received data\r\n");
    } else {
        while (q != NULL) {
            if (total_bytes + q->len <= MAX_FLASH_LEN) {
                memcpy(&rxbuffer[total_bytes], q->payload, q->len);
                total_bytes += q->len;
            }
            q = q->next;
        }
    }

    tcp_recved(tpcb, p->tot_len);
    pbuf_free(p);
    return ERR_OK;
}

err_t accept_callback(void *arg, struct tcp_pcb *newpcb, err_t err)
{
    xil_printf("tcp_server: Connection Accepted\r\n");
    c_pcb = newpcb;
    tcp_recv(c_pcb, recv_callback);
    tcp_arg(c_pcb, NULL);
    return ERR_OK;
}

// 初始化 QSPI Flash 并启动 TCP 6789 远程升级监听服务
int start_application(void)
{
    struct tcp_pcb *pcb;
    err_t err;

    err = qspi_init();
    if (err != XST_SUCCESS) {
        xil_printf("QSPI init Failed\r\n");
        return XST_FAILURE;
    }
    xil_printf("Successfully init QSPI\r\n");

    pcb = tcp_new_ip_type(IPADDR_TYPE_ANY);
    if (!pcb) {
        xil_printf("Error creating PCB. Out of Memory\r\n");
        return -1;
    }

    err = tcp_bind(pcb, IP_ANY_TYPE, SER_PORT);
    if (err != ERR_OK) {
        xil_printf("Unable to bind to port %d: err = %d\r\n",
                   SER_PORT, err);
        return -2;
    }

    tcp_arg(pcb, NULL);
    pcb = tcp_listen(pcb);
    if (!pcb) {
        xil_printf("Out of memory while tcp_listen\r\n");
        return -3;
    }

    tcp_accept(pcb, accept_callback);
    xil_printf("TCP server started @ port %d\r\n", SER_PORT);
    return 0;
}
