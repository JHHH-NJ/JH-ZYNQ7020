#ifndef __TFTP_SERVER_COMMON_H_
#define __TFTP_SERVER_COMMON_H_

#include <string.h>
#include "ff.h"
#include "lwip/ip.h"

#define TFTP_PORT                 69
#define TFTP_MAX_MSG_LEN          600
#define TFTP_DATA_PACKET_MSG_LEN  512
#define TFTP_PACKET_HDR_LEN       4
#define TFTP_DATA_PACKET_LEN      (TFTP_DATA_PACKET_MSG_LEN + \
                                   TFTP_PACKET_HDR_LEN)
#define TFTP_MAX_ACK_LEN          4
#define TFTP_MAX_ERR_MSG_LEN      32

// TFTP 报文字段偏移（字节）
#define OPCODE_OFFSET             0
#define FIL_NAME_OFFSET           2
#define ERRCODE_OFFSET            2
#define BLOCK_OFFSET              2
#define DATA_OFFSET               4

// TFTP 报文编码与解析宏（网络字节序转换）
#define tftp_get_opcode(buf) \
        ntohs(*((u16_t *)((u8_t *)(buf) + OPCODE_OFFSET)))

#define tftp_set_opcode(buf, opcode) \
        *((u16_t *)((u8_t *)(buf) + OPCODE_OFFSET)) = htons(opcode)

#define tftp_get_block_value(buf) \
        ntohs(*((u16_t *)((u8_t *)(buf) + BLOCK_OFFSET)))

#define tftp_set_block_value(buf, value) \
        *((u16_t *)((u8_t *)(buf) + BLOCK_OFFSET)) = htons(value)

#define tftp_set_errcode(buf, err) \
        *((u16_t *)((u8_t *)(buf) + ERRCODE_OFFSET)) = htons(err)

#define tftp_set_errmsg(buf, errmsg) \
        strcpy((char *)((u8_t *)(buf) + DATA_OFFSET), errmsg)

#define tftp_set_data(pkt, buf, len) \
        memcpy((u8_t *)(pkt) + DATA_OFFSET, buf, len)

// RFC 1350 定义的五种 TFTP 报文操作码
typedef enum {
    TFTP_RRQ   = 1,
    TFTP_WRQ   = 2,
    TFTP_DATA  = 3,
    TFTP_ACK   = 4,
    TFTP_ERROR = 5
} tftp_opcode;

// RFC 1350 标准差错码
typedef enum {
    TFTP_ERR_NOTDEFINED,
    TFTP_ERR_FILE_NOT_FOUND,
    TFTP_ERR_ACCESS_VIOLATION,
    TFTP_ERR_DISKFULL,
    TFTP_ERR_ILLEGALOP,
    TFTP_ERR_UNKNOWN_TRANSFER_ID,
    TFTP_ERR_FILE_ALREADY_EXISTS,
    TFTP_ERR_NO_SUCH_USER
} tftp_errorcode;

// 单次 TFTP 传输会话上下文
typedef struct {
    FIL   fil;
    char  data[TFTP_MAX_MSG_LEN];
    UINT  data_len;
    u16_t block;
} tftp_connection_args;

void print_app_header(void);
void start_application(void);

#endif
