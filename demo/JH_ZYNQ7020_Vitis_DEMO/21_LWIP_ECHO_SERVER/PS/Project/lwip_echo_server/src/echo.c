/*
 * lwIP TCP Echo Server 应用逻辑：监听 7 号端口并原样回传收到的数据
 */
#include <string.h>
#include "lwip/err.h"
#include "lwip/tcp.h"
#include "xil_printf.h"

#define ECHO_SERVER_PORT 7U

// 打印应用启动横幅提示
void print_app_header(void)
{
    xil_printf("\r\n----- lwIP TCP Echo Server ------\r\n");
    xil_printf("TCP packets sent to port %u will be echoed back\r\n",
               ECHO_SERVER_PORT);
}

// TCP 接收回调函数：更新窗口并原样回发收到的数据包
static err_t recv_callback(void *arg, struct tcp_pcb *tpcb,
                           struct pbuf *p, err_t err)
{
    (void)arg;
    (void)err;

    if (!p) {
        tcp_close(tpcb);
        tcp_recv(tpcb, NULL);
        return ERR_OK;
    }

    tcp_recved(tpcb, p->len);
    if (tcp_sndbuf(tpcb) >= p->len) {
        tcp_write(tpcb, p->payload, p->len, 1);
    } else {
        xil_printf("ERR: no space in tcp_sndbuf\r\n");
    }

    pbuf_free(p);
    return ERR_OK;
}

// TCP 连接建立回调：为新连接绑定接收回调并分配连接编号
static err_t accept_callback(void *arg, struct tcp_pcb *newpcb, err_t err)
{
    static int conn_id = 1;
    (void)arg;
    (void)err;

    tcp_recv(newpcb, recv_callback);
    tcp_arg(newpcb, (void *)(UINTPTR)conn_id);
    conn_id++;
    return ERR_OK;
}

// 初始化并启动 TCP Echo Server，绑定监听端口 7
int start_application(void)
{
    struct tcp_pcb *pcb;
    err_t err;

    pcb = tcp_new_ip_type(IPADDR_TYPE_ANY);
    if (!pcb) {
        xil_printf("ERR: tcp_new_ip_type out of memory\r\n");
        return -1;
    }

    err = tcp_bind(pcb, IP_ANY_TYPE, ECHO_SERVER_PORT);
    if (err != ERR_OK) {
        xil_printf("ERR: tcp_bind port %u failed (%d)\r\n",
                   ECHO_SERVER_PORT, err);
        return -2;
    }

    tcp_arg(pcb, NULL);
    pcb = tcp_listen(pcb);
    if (!pcb) {
        xil_printf("ERR: tcp_listen out of memory\r\n");
        return -3;
    }

    tcp_accept(pcb, accept_callback);
    xil_printf("TCP echo server started @ port %u\r\n", ECHO_SERVER_PORT);
    return 0;
}
