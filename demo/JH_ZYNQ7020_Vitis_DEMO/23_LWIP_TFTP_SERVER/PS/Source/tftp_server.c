/*
 * 基于 lwIP RAW UDP API 与 FatFs 的 TFTP 服务器核心实现
 * 监听 UDP 69 端口，为每次 RRQ/WRQ 动态分配独立端口完成文件读写
 */
#include <stdio.h>
#include <string.h>
#include "lwip/inet.h"
#include "lwip/udp.h"
#include "xil_printf.h"
#include "tftp_server_common.h"

#define FILES_TO_CREATE 3
#define TFTP_TEST_FIL_DATA \
    "----- This is a test file for TFTP server application -----"

extern struct netif server_netif;

static const char *const tftp_errorcode_string[] = {
    "not defined",
    "file not found",
    "access violation",
    "disk full",
    "illegal operation",
    "unknown transfer id",
    "file already exists",
    "no such user"
};

void print_app_header(void)
{
    xil_printf("\r\n%14s %6d $ tftp -i %s PUT/GET <source-file>\r\n",
               "TFTP server", TFTP_PORT,
               inet_ntoa(server_netif.ip_addr));
}

// 封装 UDP 数据报并通过指定控制块发送至远端主机
static err_t tftp_send_packet(struct udp_pcb *pcb, const ip_addr_t *addr,
                              u16_t port, const char *buf, int buflen)
{
    err_t err;
    struct pbuf *p = pbuf_alloc(PBUF_TRANSPORT, (u16_t)buflen, PBUF_POOL);
    if (!p) {
        xil_printf("Error allocating pbuf\r\n");
        return ERR_MEM;
    }

    memcpy(p->payload, buf, (size_t)buflen);
    err = udp_sendto(pcb, p, addr, port);
    if (err != ERR_OK) {
        xil_printf("UDP send error: %d\r\n", err);
    }

    pbuf_free(p);
    return err;
}

// 发送 ERROR 差错报文
static err_t tftp_send_error_packet(struct udp_pcb *pcb,
                                    const ip_addr_t *addr,
                                    u16_t port, tftp_errorcode err)
{
    char buf[TFTP_MAX_ERR_MSG_LEN] = {0};
    int len;

    tftp_set_opcode(buf, TFTP_ERROR);
    tftp_set_errcode(buf, err);
    tftp_set_errmsg(buf, tftp_errorcode_string[err]);

    len = TFTP_PACKET_HDR_LEN +
          (int)strlen(tftp_errorcode_string[err]) + 1;
    return tftp_send_packet(pcb, addr, port, buf, len);
}

// 发送 DATA 数据块报文（4 字节首部 + 0~512 字节数据）
static err_t tftp_send_data_packet(struct udp_pcb *pcb,
                                   const ip_addr_t *to, u16_t to_port,
                                   u16_t block, const char *buf, int buflen)
{
    char packet[TFTP_MAX_MSG_LEN] = {0};

    tftp_set_opcode(packet, TFTP_DATA);
    tftp_set_block_value(packet, block);
    tftp_set_data(packet, buf, (size_t)buflen);

    return tftp_send_packet(pcb, to, to_port, packet,
                            buflen + TFTP_PACKET_HDR_LEN);
}

// 发送 ACK 确认报文（固定 4 字节）
static err_t tftp_send_ack_packet(struct udp_pcb *pcb,
                                  const ip_addr_t *to, u16_t to_port,
                                  u16_t block)
{
    char packet[TFTP_MAX_ACK_LEN] = {0};

    tftp_set_opcode(packet, TFTP_ACK);
    tftp_set_block_value(packet, block);

    return tftp_send_packet(pcb, to, to_port, packet, TFTP_MAX_ACK_LEN);
}

// 结束传输会话：关闭文件、释放会话内存并销毁临时 UDP 控制块
static void tftp_cleanup(struct udp_pcb *pcb, tftp_connection_args *args)
{
    f_close(&args->fil);
    mem_free(args);
    udp_remove(pcb);
}

// 从 SD 卡读取下一 512 字节数据块并发送给客户端
static void tftp_send_next_block(struct udp_pcb *pcb,
                                 tftp_connection_args *args,
                                 const ip_addr_t *ip, u16_t port)
{
    FRESULT res;

    res = f_read(&args->fil, args->data, TFTP_DATA_PACKET_MSG_LEN,
                 &args->data_len);
    if (res != FR_OK) {
        xil_printf("closing connection, f_read err: %d\r\n", res);
        tftp_cleanup(pcb, args);
        return;
    }

    tftp_send_data_packet(pcb, ip, port, args->block, args->data,
                          (int)args->data_len);
}

// RRQ 读请求会话回调：校验客户端 ACK 块号并推进下一数据块发送
static void tftp_server_read_req_recv_cb(void *_args, struct udp_pcb *upcb,
                                         struct pbuf *p,
                                         const ip_addr_t *addr, u16_t port)
{
    tftp_connection_args *args = (tftp_connection_args *)_args;

    if ((p->len >= TFTP_MAX_ACK_LEN) &&
        (tftp_get_opcode(p->payload) == TFTP_ACK) &&
        (args->block == tftp_get_block_value(p->payload))) {
        args->block++;
    } else {
        xil_printf("TFTP_RRQ: Incorrect ack received, resend\r\n");
        tftp_send_data_packet(upcb, addr, port, args->block, args->data,
                              (int)args->data_len);
        pbuf_free(p);
        return;
    }

    pbuf_free(p);

    // 上一已确认数据块长度不足 512 字节时，表明文件传输结束
    if (args->data_len < TFTP_DATA_PACKET_MSG_LEN) {
        xil_printf("TFTP_RRQ: Transfer completed\r\n\r\n");
        tftp_cleanup(upcb, args);
        return;
    }

    tftp_send_next_block(upcb, args, addr, port);
}

// 处理读请求：打开目标文件，注册读回调并发送块号为 1 的首个 DATA 包
static int tftp_process_read(struct udp_pcb *pcb, const ip_addr_t *ip,
                             u16_t port, const char *fname)
{
    tftp_connection_args *conn;
    FIL r_fil;
    FRESULT res;

    res = f_open(&r_fil, fname, FA_READ);
    if (res != FR_OK) {
        xil_printf("Unable to open file: %s (err=%d)\r\n", fname, res);
        tftp_send_error_packet(pcb, ip, port, TFTP_ERR_FILE_NOT_FOUND);
        udp_remove(pcb);
        return -1;
    }

    conn = mem_malloc(sizeof(*conn));
    if (!conn) {
        xil_printf("Unable to allocate memory for tftp conn\r\n");
        tftp_send_error_packet(pcb, ip, port, TFTP_ERR_DISKFULL);
        udp_remove(pcb);
        f_close(&r_fil);
        return -1;
    }

    memcpy(&conn->fil, &r_fil, sizeof(r_fil));
    conn->block = 1;

    udp_recv(pcb, tftp_server_read_req_recv_cb, conn);
    tftp_send_next_block(pcb, conn, ip, port);
    return 0;
}

// WRQ 写请求会话回调：校验 DATA 块号写入 SD 卡并回传对应 ACK
static void tftp_server_write_req_recv_cb(void *_args, struct udp_pcb *upcb,
                                          struct pbuf *p,
                                          const ip_addr_t *addr, u16_t port)
{
    ip_addr_t ip = *addr;
    tftp_connection_args *args = (tftp_connection_args *)_args;
    u16_t pkt_len = p->len;

    if (p->len != p->tot_len) {
        xil_printf("TFTP_WRQ: Chained pbufs not supported\r\n");
        pbuf_free(p);
        return;
    }

    if ((p->len >= TFTP_PACKET_HDR_LEN) &&
        (tftp_get_opcode(p->payload) == TFTP_DATA) &&
        (tftp_get_block_value(p->payload) == (u16_t)(args->block + 1U))) {
        UINT written = 0;
        UINT data_bytes = (UINT)(p->len - TFTP_PACKET_HDR_LEN);
        FRESULT res = FR_OK;

        if (data_bytes > 0U) {
            res = f_write(&args->fil,
                          (u8_t *)p->payload + TFTP_PACKET_HDR_LEN,
                          data_bytes, &written);
        }
        if ((res != FR_OK) || (written != data_bytes)) {
            xil_printf("TFTP_WRQ: Write to file error\r\n");
            tftp_send_error_packet(upcb, &ip, port, TFTP_ERR_DISKFULL);
            pbuf_free(p);
            tftp_cleanup(upcb, args);
            return;
        }
        args->block++;
    }

    tftp_send_ack_packet(upcb, &ip, port, args->block);
    pbuf_free(p);

    // 报文总长小于 516 字节（即载荷不足 512 字节）表示最后一个数据块
    if (pkt_len < TFTP_DATA_PACKET_LEN) {
        xil_printf("TFTP_WRQ: Transfer completed\r\n\r\n");
        tftp_cleanup(upcb, args);
    }
}

// 处理写请求：在 SD 卡创建文件，注册写回调并回复块号为 0 的 ACK
static int tftp_process_write(struct udp_pcb *pcb, const ip_addr_t *ip,
                              u16_t port, const char *fname)
{
    tftp_connection_args *conn;
    FIL w_fil;
    FRESULT res;

    res = f_open(&w_fil, fname, FA_CREATE_ALWAYS | FA_WRITE);
    if (res != FR_OK) {
        xil_printf("Unable to open file %s for writing (%d)\r\n",
                   fname, res);
        tftp_send_error_packet(pcb, ip, port, TFTP_ERR_DISKFULL);
        udp_remove(pcb);
        return -1;
    }

    conn = mem_malloc(sizeof(*conn));
    if (!conn) {
        xil_printf("Unable to allocate memory for tftp conn\r\n");
        tftp_send_error_packet(pcb, ip, port, TFTP_ERR_DISKFULL);
        udp_remove(pcb);
        f_close(&w_fil);
        return -1;
    }

    memcpy(&conn->fil, &w_fil, sizeof(w_fil));
    conn->block = 0;

    udp_recv(pcb, tftp_server_write_req_recv_cb, conn);
    tftp_send_ack_packet(pcb, ip, port, conn->block);
    return 0;
}

// UDP 69 端口主接收回调：解析 RRQ/WRQ 并分配临时数据端口处理会话
static void tftp_server_recv_cb(void *arg, struct udp_pcb *upcb,
                                struct pbuf *p, const ip_addr_t *ip,
                                u16_t port)
{
    tftp_opcode op;
    char fname[256];
    struct udp_pcb *pcb;
    err_t err;

    (void)arg;
    (void)upcb;

    if (p->len <= FIL_NAME_OFFSET) {
        pbuf_free(p);
        return;
    }

    op = (tftp_opcode)tftp_get_opcode(p->payload);
    pcb = udp_new();
    if (!pcb) {
        xil_printf("Error creating PCB. Out of Memory\r\n");
        pbuf_free(p);
        return;
    }

    // 绑定端口 0 让 lwIP 自动分配空闲的临时端口进行后续数据交互
    err = udp_bind(pcb, IP_ADDR_ANY, 0);
    if (err != ERR_OK) {
        xil_printf("Unable to bind ephemeral port; err %d\r\n", err);
        udp_remove(pcb);
        pbuf_free(p);
        return;
    }

    switch (op) {
    case TFTP_RRQ:
        strncpy(fname, (const char *)p->payload + FIL_NAME_OFFSET,
                sizeof(fname) - 1U);
        fname[sizeof(fname) - 1U] = '\0';
        xil_printf("TFTP RRQ (read request): %s\r\n", fname);
        tftp_process_read(pcb, ip, port, fname);
        break;
    case TFTP_WRQ:
        strncpy(fname, (const char *)p->payload + FIL_NAME_OFFSET,
                sizeof(fname) - 1U);
        fname[sizeof(fname) - 1U] = '\0';
        xil_printf("TFTP WRQ (write request): %s\r\n", fname);
        tftp_process_write(pcb, ip, port, fname);
        break;
    default:
        tftp_send_error_packet(pcb, ip, port, TFTP_ERR_ILLEGALOP);
        xil_printf("TFTP unknown request op: %d\r\n\r\n", op);
        udp_remove(pcb);
        break;
    }

    pbuf_free(p);
}

// 在 SD 卡根目录预创建 sample1.txt ~ sample3.txt 供客户端 GET 测试
static int tftp_create_test_file(void)
{
    FIL fp;
    FRESULT res;
    UINT ret_len = 0;
    UINT data_len = (UINT)strlen(TFTP_TEST_FIL_DATA);
    u8_t file_count = 1;
    char fname[20];

    do {
        sprintf(fname, "sample%d.txt", file_count++);

        res = f_open(&fp, fname, FA_CREATE_NEW | FA_WRITE);
        if (res == FR_EXIST) {
            continue;
        }
        if (res != FR_OK) {
            xil_printf("Unable to open file %s for writing (%d)\r\n",
                       fname, res);
            return -1;
        }

        res = f_write(&fp, TFTP_TEST_FIL_DATA, data_len, &ret_len);
        if ((res != FR_OK) || (ret_len != data_len)) {
            xil_printf("File write error\r\n");
            f_close(&fp);
            return -1;
        }
        f_close(&fp);
    } while (file_count <= FILES_TO_CREATE);

    return 0;
}

// 创建测试文件并启动 UDP 69 端口 TFTP 监听服务
void start_application(void)
{
    struct udp_pcb *pcb;
    err_t err;

    if (tftp_create_test_file() != 0) {
        xil_printf("Unable to create test file\r\n");
        return;
    }

    pcb = udp_new();
    if (!pcb) {
        xil_printf("Error creating PCB. Out of Memory\r\n");
        return;
    }

    err = udp_bind(pcb, IP_ADDR_ANY, TFTP_PORT);
    if (err != ERR_OK) {
        xil_printf("Unable to bind to port %d; err %d\r\n",
                   TFTP_PORT, err);
        udp_remove(pcb);
        return;
    }

    udp_recv(pcb, tftp_server_recv_cb, NULL);
}
