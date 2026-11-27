//
// Created by a1191 on 2026/11/13.
//
#pragma once

#include <stdint.h>

#ifndef INC_10_WATCH_FLASH_STORE_H
#define INC_10_WATCH_FLASH_STORE_H

#define W25Q64_MESSAGE_MAX_SIZE   (256-8)  //单槽为256B，需要减去帧头的8B

#define W25Q64_DATETIME_REGION_ADDR  0x001000  // 扇区1，避开扇区0的测试数据
#define W25Q64_MESSAGE_REGION_ADDR  0x002000  // 扇区3

//SIZE 均以 字节 为单位
#define W25Q64_LOG_FRAME_HDR_SIZE    8      // magic2+seq2+region2+len1+ck1(Byte)
#define W25Q64_LOG_SLOT_MAGIC  0x5AA5 // 协议头magic，与擦除后的0xFFFF进行对比
#define W25Q64_LOG_SLOT_MAX_SIZE    256    // 单槽上限 = 一页
#define W25Q64_LOG_SECTOR_SIZE 4096



enum W25Q64_Region_List{
    W25Q64_REGION_DATETIME  = 0x0001, // 日期时间：状态型数据，读"最后一条"
    W25Q64_REGION_MSG_INBOX = 0x0002, // 收件箱：流型数据，Foreach遍历/Reset清空
};

//小数据用拷贝，用指针要管理内存，很麻烦，风险高
typedef struct {
    uint16_t region;    // 目标分区 ID：
    uint16_t len;       // 内容有效长度
    uint8_t  data[W25Q64_MESSAGE_MAX_SIZE]; // 消息内容本体
} StorageReq_t;


//用于控制读取方式，比如读取多少条数据，读取特定数据等;返回0则停止调用
typedef uint8_t(*W25Q64_Log_Foreach_Read_cb)(uint8_t* payload,uint16_t payload_len,void* arg);

uint8_t W25Q64_Log_Init_AllRegion(void);
uint8_t W25Q64_Log_Append(uint16_t region,const uint8_t* payload,uint16_t payload_len);
uint8_t W25Q64_Log_Read_LastSlot(uint16_t region,uint8_t* payload,uint16_t payload_max_len,uint16_t* read_len);
uint8_t W25Q64_Log_Foreach_Read(uint16_t region,W25Q64_Log_Foreach_Read_cb cb,void* arg);
uint8_t W25Q64_Log_Reset_Region(uint16_t region);
void W25Q64_Saved_Current_DateTime(void);
void W25Q64_RestoreDateTime(void);
#endif //INC_10_WATCH_FLASH_STORE_H