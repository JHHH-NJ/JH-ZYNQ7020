/*
 * 基于 TCP 的 QSPI Flash 远程升级实验主程序
 * 初始化 lwIP 协议栈与以太网口，在 6789 端口接收固件并执行 Flash 烧录
 */
#include <stdio.h>
#include "xparameters.h"
#include "netif/xadapter.h"
#include "platform.h"
#include "platform_config.h"
#include "lwipopts.h"
#include "xil_printf.h"
#include "sleep.h"
#include "lwip/priv/tcp_priv.h"
#include "lwip/init.h"
#include "lwip/inet.h"

#if LWIP_DHCP == 1
#include "lwip/dhcp.h"
extern volatile int dhcp_timoutcntr;
#endif

#define DEFAULT_IP_ADDRESS  "192.168.1.10"
#define DEFAULT_IP_MASK     "255.255.255.0"
#define DEFAULT_GW_ADDRESS  "192.168.1.1"

extern volatile int TcpFastTmrFlag;
extern volatile int TcpSlowTmrFlag;

void platform_enable_interrupts(void);
int start_application(void);
void print_app_header(void);
int transfer_data(void);

struct netif server_netif;

static void print_ip(char *msg, ip_addr_t *ip)
{
    print(msg);
    xil_printf("%d.%d.%d.%d\r\n", ip4_addr1(ip), ip4_addr2(ip),
               ip4_addr3(ip), ip4_addr4(ip));
}

static void print_ip_settings(ip_addr_t *ip, ip_addr_t *mask, ip_addr_t *gw)
{
    print_ip("Board IP:       ", ip);
    print_ip("Netmask :       ", mask);
    print_ip("Gateway :       ", gw);
}

static void assign_default_ip(ip_addr_t *ip, ip_addr_t *mask, ip_addr_t *gw)
{
    int err;

    xil_printf("Configuring default IP %s \r\n", DEFAULT_IP_ADDRESS);
    err = inet_aton(DEFAULT_IP_ADDRESS, ip);
    if (!err) {
        xil_printf("Invalid default IP address: %d\r\n", err);
    }
    err = inet_aton(DEFAULT_IP_MASK, mask);
    if (!err) {
        xil_printf("Invalid default IP MASK: %d\r\n", err);
    }
    err = inet_aton(DEFAULT_GW_ADDRESS, gw);
    if (!err) {
        xil_printf("Invalid default gateway address: %d\r\n", err);
    }
}

int main(void)
{
    struct netif *netif;
    unsigned char mac_ethernet_address[] = {
        0x00, 0x0a, 0x35, 0x00, 0x01, 0x02
    };

    netif = &server_netif;
    init_platform();
    print_app_header();

    lwip_init();
    if (!xemac_add(netif, NULL, NULL, NULL, mac_ethernet_address,
                   PLATFORM_EMAC_BASEADDR)) {
        xil_printf("Error adding N/W interface\r\n");
        return -1;
    }

    netif_set_default(netif);
    platform_enable_interrupts();
    netif_set_up(netif);

#if (LWIP_DHCP == 1)
    dhcp_start(netif);
    dhcp_timoutcntr = 2;
    while (((netif->ip_addr.addr) == 0) && (dhcp_timoutcntr > 0)) {
        xemacif_input(netif);
    }
    if (dhcp_timoutcntr <= 0 && (netif->ip_addr.addr) == 0) {
        xil_printf("ERROR: DHCP request timed out\r\n");
        assign_default_ip(&(netif->ip_addr),
                          &(netif->netmask), &(netif->gw));
    }
#else
    assign_default_ip(&(netif->ip_addr), &(netif->netmask), &(netif->gw));
#endif
    print_ip_settings(&(netif->ip_addr), &(netif->netmask), &(netif->gw));

    start_application();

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
        transfer_data();
    }

    cleanup_platform();
    return 0;
}
