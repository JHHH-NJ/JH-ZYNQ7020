/*
 * lwIP TCP Perf Server 主程序：配置网卡与 IP 后持续处理网络收发任务
 */
#include "xparameters.h"
#include "xil_printf.h"
#include "lwip/init.h"
#include "lwip/inet.h"
#include "lwip/priv/tcp_priv.h"
#include "netif/xadapter.h"
#include "platform.h"
#include "platform_config.h"
#include "tcp_perf_server.h"

#if LWIP_DHCP == 1
#include "lwip/dhcp.h"
extern volatile int dhcp_timoutcntr;
#endif

#define DEFAULT_IP_ADDRESS "192.168.1.10"
#define DEFAULT_IP_MASK    "255.255.255.0"
#define DEFAULT_GW_ADDRESS "192.168.1.1"

extern volatile int TcpFastTmrFlag;
extern volatile int TcpSlowTmrFlag;

void platform_enable_interrupts(void);

struct netif server_netif;

// 按点分十进制格式打印 IPv4 地址
static void print_ip(const char *msg, ip_addr_t *ip)
{
    xil_printf("%s%d.%d.%d.%d\r\n", msg, ip4_addr1(ip), ip4_addr2(ip),
               ip4_addr3(ip), ip4_addr4(ip));
}

// 打印开发板当前 IP、子网掩码与默认网关
static void print_ip_settings(ip_addr_t *ip, ip_addr_t *mask, ip_addr_t *gw)
{
    print_ip("Board IP: ", ip);
    print_ip("Netmask : ", mask);
    print_ip("Gateway : ", gw);
}

// 将静态默认 IP 参数写入协议栈地址结构
static void assign_default_ip(ip_addr_t *ip, ip_addr_t *mask, ip_addr_t *gw)
{
    xil_printf("Configuring default IP %s\r\n", DEFAULT_IP_ADDRESS);
    inet_aton(DEFAULT_IP_ADDRESS, ip);
    inet_aton(DEFAULT_IP_MASK, mask);
    inet_aton(DEFAULT_GW_ADDRESS, gw);
}

int main(void)
{
    struct netif *netif = &server_netif;
    unsigned char mac_addr[] = {0x00, 0x0a, 0x35, 0x00, 0x01, 0x02};

    init_platform();
    xil_printf("\r\n\r\n");
    xil_printf("-----lwIP RAW Mode TCP Server Application-----\r\n");

    lwip_init();

    // 向 lwIP 协议栈挂载 PS 端千兆以太网接口 ENET0
    if (!xemac_add(netif, NULL, NULL, NULL, mac_addr,
                   PLATFORM_EMAC_BASEADDR)) {
        xil_printf("Error adding N/W interface\r\n");
        return -1;
    }

    netif_set_default(netif);
    platform_enable_interrupts();
    netif_set_up(netif);

#if LWIP_DHCP == 1
    // 启动 DHCP 获取动态地址；若超时未响应则回退静态默认地址
    dhcp_start(netif);
    dhcp_timoutcntr = 24;
    while ((netif->ip_addr.addr == 0) && (dhcp_timoutcntr > 0)) {
        xemacif_input(netif);
    }
    if ((dhcp_timoutcntr <= 0) && (netif->ip_addr.addr == 0)) {
        xil_printf("ERROR: DHCP request timed out\r\n");
        assign_default_ip(&netif->ip_addr, &netif->netmask, &netif->gw);
    }
#else
    assign_default_ip(&netif->ip_addr, &netif->netmask, &netif->gw);
#endif

    print_ip_settings(&netif->ip_addr, &netif->netmask, &netif->gw);
    xil_printf("\r\n");

    print_app_header();
    start_application();
    xil_printf("\r\n");

    // 轮询维护 TCP 协议栈定时器并处理网口接收队列
    while (1) {
        if (TcpFastTmrFlag) {
            tcp_fasttmr();
            TcpFastTmrFlag = 0;
        }
        if (TcpSlowTmrFlag) {
            tcp_slowtmr();
            TcpSlowTmrFlag = 0;
        }
        xemacif_input(netif);
    }

    cleanup_platform();
    return 0;
}
