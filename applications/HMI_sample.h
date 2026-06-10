/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-03-22     l       the first version
 */
#ifndef APPLICATIONS_HMI_SAMPLE_H_
#define APPLICATIONS_HMI_SAMPLE_H_
#include "rtthread.h"
#include <rtdevice.h>
#include <rtdef.h>


#define FRAME_START    0xAA    //帧头
#define FRAME_END    0xBB    //帧尾

#define FRAME_MAXLEN  30    //整个一帧的最大长度
#define HMI_UART_NAME "uart4"

volatile extern uint8_t hmi_inputok;



static char rx_buffer[FRAME_MAXLEN];       /* 接收缓冲区 */
static uint8_t rx_index = 0;               /* 缓冲区当前索引 */

void hmi_serial_send(char *str);
static void hmi_rx_thread_entry(void *parameter);
void verify_hmi_password(int input_pwd);
static void onenet_cmd_rsp_cb(uint8_t *recv_data, size_t recv_size, uint8_t **resp_data, size_t *resp_size);
int extract_hmi_number(uint8_t *buffer, uint16_t len);
//static rt_err_t uart4rxd_callback(rt_device_t dev, rt_size_t size);



#endif /* APPLICATIONS_HMI_SAMPLE_H_ */
