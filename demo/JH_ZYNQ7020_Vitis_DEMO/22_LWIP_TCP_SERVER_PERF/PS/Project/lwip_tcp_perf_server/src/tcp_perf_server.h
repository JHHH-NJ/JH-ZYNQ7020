#ifndef __TCP_PERF_SERVER_H_
#define __TCP_PERF_SERVER_H_

#include "lwipopts.h"
#include "lwip/ip_addr.h"
#include "lwip/err.h"
#include "lwip/tcp.h"
#include "lwip/inet.h"
#include "xil_printf.h"
#include "platform.h"

// 周期汇报间隔（秒）与服务端监听端口
#define INTERIM_REPORT_INTERVAL 5U
#define TCP_CONN_PORT           5001U

enum {
    KCONV_UNIT,
    KCONV_KILO,
    KCONV_MEGA,
    KCONV_GIGA
};

enum measure_t {
    BYTES,
    SPEED
};

enum report_type {
    INTER_REPORT,
    TCP_DONE_SERVER,
    TCP_ABORTED_REMOTE
};

struct interim_report {
    u64_t start_time;
    u64_t last_report_time;
    u32_t total_bytes;
    u32_t report_interval_time;
};

struct perf_stats {
    u8_t  client_id;
    u64_t start_time;
    u64_t end_time;
    u64_t total_bytes;
    struct interim_report i_report;
};

void print_app_header(void);
void start_application(void);

#endif
