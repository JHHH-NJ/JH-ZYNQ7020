/*
 * lwIP TCP 性能测试服务端：监听 5001 端口对接 iperf 客户端统计接收吞吐率
 */
#include <stdio.h>
#include "tcp_perf_server.h"

extern struct netif server_netif;
static struct tcp_pcb *c_pcb = NULL;
static struct perf_stats server;
static const char kLabel[] = {' ', 'K', 'M', 'G'};

// 打印 TCP 服务器监听端口及主机端 iperf 测试命令示例
void print_app_header(void)
{
    xil_printf("TCP server listening on port %u\r\n", TCP_CONN_PORT);
    xil_printf("On Host: Run $iperf -c %s -i %u -t 30 -w 2M\r\n",
               inet_ntoa(server_netif.ip_addr), INTERIM_REPORT_INTERVAL);
}

// 打印当前已建立的客户端连接信息及统计表头
static void print_tcp_conn_stats(void)
{
    xil_printf("[%3d] local %s port %d connected with ",
               server.client_id, inet_ntoa(c_pcb->local_ip),
               c_pcb->local_port);
    xil_printf("%s port %d\r\n", inet_ntoa(c_pcb->remote_ip),
               c_pcb->remote_port);
    xil_printf("[ ID] Interval\t\tTransfer   Bandwidth\r\n");
}

// 将字节数或速率自动缩放到 [B/K/M/G] 单位并格式化为固定宽度字符串
static void stats_buffer(char *out_str, double data, enum measure_t type)
{
    int conv = KCONV_UNIT;
    const char *fmt;
    double unit = (type == SPEED) ? 1000.0 : 1024.0;

    while (data >= unit && conv <= KCONV_GIGA) {
        data /= unit;
        conv++;
    }

    if (data < 9.995) {
        fmt = "%4.2f %c";
    } else if (data < 99.95) {
        fmt = "%4.1f %c";
    } else {
        fmt = "%4.0f %c";
    }
    sprintf(out_str, fmt, data, kLabel[conv]);
}

// 计算并打印指定时间段内的累计传输字节数与带宽（bits/sec）
static void tcp_conn_report(u64_t diff_ms, enum report_type rpt_type)
{
    u64_t total_len;
    double duration, bandwidth = 0.0;
    char data_buf[16], perf_buf[16], time_buf[64];

    if (rpt_type == INTER_REPORT) {
        total_len = server.i_report.total_bytes;
    } else {
        server.i_report.last_report_time = 0;
        total_len = server.total_bytes;
    }

    duration = diff_ms / 1000.0;
    if (duration > 0.0) {
        bandwidth = (total_len / duration) * 8.0;
    }

    stats_buffer(data_buf, (double)total_len, BYTES);
    stats_buffer(perf_buf, bandwidth, SPEED);
    sprintf(time_buf, "%4.1f-%4.1f sec",
            (double)server.i_report.last_report_time,
            (double)(server.i_report.last_report_time + duration));
    xil_printf("[%3d] %s  %sBytes  %sbits/sec\r\n",
               server.client_id, time_buf, data_buf, perf_buf);

    if (rpt_type == INTER_REPORT) {
        server.i_report.last_report_time += duration;
    }
}

// 关闭 TCP 会话控制块；若正常关闭失败则强制中止以释放内存
static void tcp_server_close(struct tcp_pcb *pcb)
{
    err_t err;

    if (pcb != NULL) {
        tcp_recv(pcb, NULL);
        tcp_err(pcb, NULL);
        err = tcp_close(pcb);
        if (err != ERR_OK) {
            tcp_abort(pcb);
        }
    }
}

// 连接异常中止回调：清理控制块并打印当前已统计数据
static void tcp_server_err(void *arg, err_t err)
{
    u64_t now = get_time_ms();
    u64_t diff_ms = now - server.start_time;
    (void)arg;
    (void)err;

    tcp_server_close(c_pcb);
    c_pcb = NULL;
    tcp_conn_report(diff_ms, TCP_ABORTED_REMOTE);
    xil_printf("TCP connection aborted\r\n");
}

// TCP 数据接收回调：累计吞吐量、触发周期统计并即时释放接收缓冲
static err_t tcp_recv_perf_traffic(void *arg, struct tcp_pcb *tpcb,
                                   struct pbuf *p, err_t err)
{
    u64_t now;
    u64_t diff_ms;
    (void)arg;
    (void)err;

    // 收到 NULL 表示对端已发起 FIN 断连，打印整段测试汇总结果
    if (p == NULL) {
        now = get_time_ms();
        diff_ms = now - server.start_time;
        tcp_server_close(tpcb);
        c_pcb = NULL;
        tcp_conn_report(diff_ms, TCP_DONE_SERVER);
        xil_printf("TCP test passed Successfully\r\n");
        return ERR_OK;
    }

    server.total_bytes += p->tot_len;

    if (server.i_report.report_interval_time) {
        now = get_time_ms();
        server.i_report.total_bytes += p->tot_len;
        if (server.i_report.start_time) {
            diff_ms = now - server.i_report.start_time;
            if (diff_ms >= server.i_report.report_interval_time) {
                tcp_conn_report(diff_ms, INTER_REPORT);
                server.i_report.start_time = now;
                server.i_report.total_bytes = 0;
            }
        } else {
            server.i_report.start_time = now;
        }
    }

    // 通告协议栈已处理完该段长度数据，右移接收窗口并立即回收 pbuf
    tcp_recved(tpcb, p->tot_len);
    pbuf_free(p);
    return ERR_OK;
}

// 新客户端接入回调：重置本次性能统计并绑定数据接收与错误回调
static err_t tcp_server_accept(void *arg, struct tcp_pcb *newpcb, err_t err)
{
    (void)arg;
    if ((err != ERR_OK) || (newpcb == NULL)) {
        return ERR_VAL;
    }

    c_pcb = newpcb;
    server.start_time = get_time_ms();
    server.end_time = 0;
    server.client_id++;
    server.total_bytes = 0;

    server.i_report.report_interval_time = INTERIM_REPORT_INTERVAL * 1000U;
    server.i_report.last_report_time = 0;
    server.i_report.start_time = 0;
    server.i_report.total_bytes = 0;

    print_tcp_conn_stats();

    tcp_arg(c_pcb, NULL);
    tcp_recv(c_pcb, tcp_recv_perf_traffic);
    tcp_err(c_pcb, tcp_server_err);
    return ERR_OK;
}

// 创建、绑定并监听 5001 端口，启动 TCP 性能测试服务端
void start_application(void)
{
    struct tcp_pcb *pcb;
    struct tcp_pcb *lpcb;
    err_t err;

    pcb = tcp_new_ip_type(IPADDR_TYPE_ANY);
    if (!pcb) {
        xil_printf("TCP server: Error creating PCB. Out of Memory\r\n");
        return;
    }

    err = tcp_bind(pcb, IP_ADDR_ANY, TCP_CONN_PORT);
    if (err != ERR_OK) {
        xil_printf("TCP server: Unable to bind to port %u: err = %d\r\n",
                   TCP_CONN_PORT, err);
        tcp_close(pcb);
        return;
    }

    // 设置监听积压队列为 1，一次仅服务一个测试客户端
    lpcb = tcp_listen_with_backlog(pcb, 1);
    if (!lpcb) {
        xil_printf("TCP server: Out of memory while tcp_listen\r\n");
        tcp_close(pcb);
        return;
    }

    tcp_arg(lpcb, NULL);
    tcp_accept(lpcb, tcp_server_accept);
}
