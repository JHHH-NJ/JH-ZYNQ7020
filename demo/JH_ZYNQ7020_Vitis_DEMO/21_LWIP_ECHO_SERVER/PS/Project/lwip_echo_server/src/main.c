/*
 * lwIP Echo Server 主程序：配置网卡、DHCP/静态 IP 并轮询收发报文
 */
#include "xparameters.h"
#include "xil_printf.h"
#include "lwip/tcp.h"
#include "netif/xadapter.h"
#include "platform.h"
#include "platform_config.h"

#if LWIP_DHCP == 1
#include "lwip/dhcp.h"
extern volatile int dhcp_timoutcntr;
err_t dhcp_start(struct netif *netif);
#endif

void print_app_header(void);
int  start_application(void);
void tcp_fasttmr(void);
void tcp_slowtmr(void);
void lwip_init(void);

extern volatile int TcpFastTmrFlag;
extern volatile int TcpSlowTmrFlag;

static struct netif server_netif;
struct netif *echo_netif;

// 按点分十进制格式打印 IPv4 地址
static void print_ip(const char *msg, ip_addr_t *ip)
{
    xil_printf("%s%d.%d.%d.%d\r\n", msg, ip4_addr1(ip), ip4_addr2(ip),
               ip4_addr3(ip), ip4_addr4(ip));
}

// 打印开发板 IP、子网掩码与网关配置
static void print_ip_settings(ip_addr_t *ip, ip_addr_t *mask, ip_addr_t *gw)
{
    print_ip("Board IP: ", ip);
    print_ip("Netmask : ", mask);
    print_ip("Gateway : ", gw);
}

int main(void)
{
    ip_addr_t ipaddr, netmask, gw;
    unsigned char mac_addr[] = {0x00, 0x0a, 0x35, 0x00, 0x01, 0x02};

    echo_netif = &server_netif;
    init_platform();

#if LWIP_DHCP == 1
    ipaddr.addr = 0;
    netmask.addr = 0;
    gw.addr = 0;
#else
    IP4_ADDR(&ipaddr,  192, 168,   1, 10);
    IP4_ADDR(&netmask, 255, 255, 255,  0);
    IP4_ADDR(&gw,      192, 168,   1,  1);
#endif

    print_app_header();
    lwip_init();

    // 向 lwIP 协议栈挂载 PS 端千兆以太网接口 ENET0
    if (!xemac_add(echo_netif, &ipaddr, &netmask, &gw,
                   mac_addr, PLATFORM_EMAC_BASEADDR)) {
        xil_printf("ERR: Error adding network interface\r\n");
        return -1;
    }

    netif_set_default(echo_netif);
    platform_enable_interrupts();
    netif_set_up(echo_netif);

#if LWIP_DHCP == 1
    // 启动 DHCP 获取动态地址；若超时未响应则回退静态默认地址
    dhcp_start(echo_netif);
    dhcp_timoutcntr = 24;
    while ((echo_netif->ip_addr.addr == 0) && (dhcp_timoutcntr > 0)) {
        xemacif_input(echo_netif);
    }
    if ((dhcp_timoutcntr <= 0) && (echo_netif->ip_addr.addr == 0)) {
        xil_printf("DHCP Timeout, using static IP 192.168.1.10\r\n");
        IP4_ADDR(&(echo_netif->ip_addr),  192, 168,   1, 10);
        IP4_ADDR(&(echo_netif->netmask), 255, 255, 255,  0);
        IP4_ADDR(&(echo_netif->gw),      192, 168,   1,  1);
    }
    ipaddr.addr  = echo_netif->ip_addr.addr;
    netmask.addr = echo_netif->netmask.addr;
    gw.addr      = echo_netif->gw.addr;
#endif

    print_ip_settings(&ipaddr, &netmask, &gw);
    start_application();

    // 主循环：定时刷新 TCP 协议状态并接收网口数据包
    while (1) {
        if (TcpFastTmrFlag) {
            tcp_fasttmr();
            TcpFastTmrFlag = 0;
        }
        if (TcpSlowTmrFlag) {
            tcp_slowtmr();
            TcpSlowTmrFlag = 0;
        }
        xemacif_input(echo_netif);
    }

    cleanup_platform();
    return 0;
}
