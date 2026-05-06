/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-04-15     l       the first version
 */
#include <asr.h>

#define UART5_DEVICE_NAME    "uart5"     // 确保与驱动中注册的名称一致
#define LED_PIN_NUM          GET_PIN(A, 8) // 示例：LED连接在PC13

static rt_device_t serial;
static struct rt_semaphore rx_sem;
static char rx_buffer[64];

// 串口接收数据回调函数
static rt_err_t uart_rx_indicate(rt_device_t dev, rt_size_t size)
{
    rt_sem_release(&rx_sem);
    return RT_EOK;
}

static void uart5_rx_thread_entry(void *parameter)
{
    rt_size_t rx_len = 0;
    char ch;

    while (1)
    {
        /* 阻塞读取一个字符 */
        while (rt_device_read(serial, -1, &ch, 1) != 1)
        {
            rt_sem_take(&rx_sem, RT_WAITING_FOREVER);
        }

        /* 将字符存入缓冲区，注意边界检查 */
        if (rx_len < sizeof(rx_buffer) - 1)
        {
            rx_buffer[rx_len++] = ch;
        }

        /* 检测是否接收到换行符 '\n' (假设命令以换行结束) */
        if (ch == '\n')
        {
            rx_buffer[rx_len] = '\0'; // 添加结束符

            /* 去除可能的结尾 '\r' */
            if (rx_len > 0 && rx_buffer[rx_len - 2] == '\r')
            {
                rx_buffer[rx_len - 2] = '\0';
            }

            /* 处理完整命令 */
            if (rt_strstr(rx_buffer, "on") != RT_NULL)
            {

                rt_pin_write(LED_PIN_NUM, PIN_LOW);;  // 点亮LED
                rt_kprintf("UART5: LED ON\n");
            }
            else if (rt_strstr(rx_buffer, "off") != RT_NULL)
            {
                rt_pin_write(LED_PIN_NUM, PIN_HIGH);
                rt_kprintf("UART5: LED OFF\n");
                rt_pin_write(LED_PIN_NUM, PIN_HIGH);; // 熄灭LED
            }
            else
            {
                rt_kprintf("UART5 unknown command: %s\n", rx_buffer);
            }

            /* 重置缓冲区索引，准备接收下一条命令 */
            rx_len = 0;
        }
    }
}

static int uart5_sample(void)
{

    rt_err_t ret = RT_EOK;
    rt_thread_t thread = RT_NULL;

    // 1. 初始化LED引脚 (可选)
    rt_pin_mode(LED_PIN_NUM, PIN_MODE_OUTPUT);
    rt_pin_write(LED_PIN_NUM, PIN_HIGH);

    // 2. 查找并打开UART5设备
    serial = rt_device_find(UART5_DEVICE_NAME);
    if (!serial) {
        rt_kprintf("find %s failed!\n", UART5_DEVICE_NAME);
        return -RT_ERROR;
    }



    rt_sem_init(&rx_sem, "rx_sem", 0, RT_IPC_FLAG_FIFO);
    // 以中断接收模式打开
    ret = rt_device_open(serial, RT_DEVICE_OFLAG_RDWR | RT_DEVICE_FLAG_INT_RX);
    if (ret != RT_EOK) {
        rt_kprintf("open %s failed!\n", UART5_DEVICE_NAME);
        return -RT_ERROR;
    }

    // 设置接收回调函数
    rt_device_set_rx_indicate(serial, uart_rx_indicate);

    // 3. 创建数据处理线程
    thread = rt_thread_create("uart5_rx",
                              uart5_rx_thread_entry,
                              RT_NULL,
                              1024, 15, 5);
    if (thread != RT_NULL) {
        rt_thread_startup(thread);
    } else {
        rt_kprintf("create uart5_rx thread failed!\n");
    }

    return RT_EOK;
}
// 导出命令，可在msh中运行
//MSH_CMD_EXPORT(uart5_sample, uart5 device sample);
INIT_APP_EXPORT(uart5_sample);
