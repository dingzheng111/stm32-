/*
 * Copyright (c) 2006-2026, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-03-13     RT-Thread    first version
 */

#include <rtthread.h>

#define DBG_TAG "main"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>




#include <stdio.h>
#include <onenet.h>  // 原为 conenet.h，根据函数名推测应为 onenet.h
#include "as608.h"

#include <arpa/inet.h>
#include <netdev.h>
#include <time.h>
#include <ntp.h>
#include <netdev.h>
#include <HMI_sample.h>
#include "sensor_rohm_bh1750.h"
#define ONENET_TOPIC_DP "$sys/"ONENET_INFO_PROID"/"ONENET_INFO_DEVID"/thing/property/post"
extern uint8_t temp, humi;


void send_time_to_him(void)
{
    char him_buf[50]={0};
    char end_cmd[4]={0x00};

    time_t now=time(RT_NULL);
    struct tm *p=localtime(&now);


    sprintf(him_buf,"homepage.time.txt=\"%04d-%02d-%02d %02d:%02d:%02d\"",
                p->tm_year+1900,
                p->tm_mon+1,
                p->tm_mday,
                p->tm_hour,
                p->tm_min,
                p->tm_sec);
    hmi_serial_send(him_buf);
    hmi_serial_send(end_cmd);
}



void process_and_upload_light(void)
{
    /* 1. 获取当前真实光照度 */
    float light_val = get_light_intensity();

    /* 检查是否读取成功 (>=0 代表有效数据) */
    if (light_val >= 0)
    {
        /* 2. 在串口终端打印当前获取到的数值 */
        rt_kprintf("[App] Current Light: %d.%d lux, ready to upload...\n",
                   (int)light_val,
                   (int)(light_val * 10) % 10);

        /* 3. 上传到云平台
         * 参数1: "light" 是你在 OneNET 平台上创建的数据流(DataStream)名称
         * 参数2: light_val 是要上传的具体数值
         */
        if (onenet_mqtt_upload_digit("light", light_val) < 0)
        {
            rt_kprintf("[App] Error: Upload to OneNET failed!\n");
        }
        else
        {
            rt_kprintf("[App] Success: Upload to OneNET complete!\n");
        }
    }
    else
    {
        /* 读取失败时的提示，避免把错误数据发给云端 */
        rt_kprintf("[App] Error: Failed to read light sensor, skip upload.\n");
    }
}



int main(void)
{
    int count = 1;
    int t=25;
    int h=60;
    char cmd_buf[32];
    //float l=bh1750_read_light();

    //as608_test_sample();
    ntp_sync_to_rtc("203.107.6.88");
    rt_thread_mdelay(100);
    rt_kprintf("net is ok001\r\n");

    onenet_mqtt_init();


    rt_thread_mdelay(15000); // 延时 15 秒！千万别急

    rt_kprintf("net is ok002\r\n");
    while (count++)
    {



        rt_snprintf(cmd_buf, sizeof(cmd_buf), "monitoringpage.t0.txt=\"%d \u2103\"",t); // \u2103 是 ℃ 的万国码
        send_hmi_cmd(cmd_buf);

         rt_snprintf(cmd_buf, sizeof(cmd_buf), "monitoringpage.t3.txt=\"%d %%\"", h); // 注意：打印 % 号需要写两个 %%
         send_hmi_cmd(cmd_buf);

        rt_thread_mdelay(1000);

        //LOG_D("Hello RT-Thread!");
        rt_thread_mdelay(1000);
        send_time_to_him();
        rt_thread_mdelay(1000);
        //process_and_upload_light();
        rt_thread_mdelay(1000);

    }

    return RT_EOK;
}
