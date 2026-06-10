#include <HMI_sample.h>
#include "as608.h"
#include "onenet.h"
#include "cJSON.h"
#include <stdlib.h> // 需要用到 atoi 函数
#include <at.h> // 必须引入 AT 客户端头文件

#include "rc522_door.h"     // 插入这一行

rt_device_t hmi_serial;                    /* 串口设备句柄 */

static struct rt_semaphore hmi_rx_sem;            /* 接收信号量 */
volatile uint8_t hmi_inputok=0;

/* 存储当前的动态密码，0 表示当前无有效密码 */
int current_dynamic_pwd = 0;

#define HMI_RX_BUFSZ 128
static uint8_t rx_onenet_buffer[HMI_RX_BUFSZ];

/**
 * @brief 向串口屏发送指令（USART HMI 标准协议）
 * @param str 指令字符串（不含结束符）
 * @note  发送格式：str + 0xFF 0xFF 0xFF
 */
void hmi_serial_send(char *str)
{
    uint8_t send_buf[128];
        size_t len = strlen(str);
        if (len + 3 > sizeof(send_buf)) {
            rt_kprintf("HMI command too long!\n");
            return;
        }
        rt_memcpy(send_buf, str, len);
        send_buf[len]     = 0xFF;
        send_buf[len + 1] = 0xFF;
        send_buf[len + 2] = 0xFF;
        rt_device_write(hmi_serial, 0, send_buf, len + 3);
}

static rt_err_t uart4rxd_callback(rt_device_t dev, rt_size_t size)
{
    rt_sem_release(&hmi_rx_sem);
    return RT_EOK;
}


static int uart_sample(void)
{
    rt_err_t ret = RT_EOK;
    rt_thread_t tid;

    char str[] = "Uart4 ok!\r\n";

    /* 查找串口设备 */
    hmi_serial = rt_device_find(HMI_UART_NAME);
    if (!hmi_serial)
    {
    rt_kprintf("find %s failed!\n", HMI_UART_NAME);
    return RT_ERROR;
    }



    /* 初始化信号量 */
    rt_sem_init(&hmi_rx_sem, "hmi_rx_sem", 0, RT_IPC_FLAG_FIFO);

    /* 以读写及中断接收方式打开串口设备 */
    rt_device_open(hmi_serial, RT_DEVICE_OFLAG_RDWR | RT_DEVICE_FLAG_INT_RX);
    /* 设置接收回调函数 */
    rt_device_set_rx_indicate(hmi_serial, uart4rxd_callback);
    /* 发送字符串 */
    rt_device_write(hmi_serial, 0, str, (sizeof(str) - 1));

    rt_thread_t thread=rt_thread_create("hmi_serial", hmi_rx_thread_entry, RT_NULL, 1024, 25, 10);





   if(thread!=RT_NULL)
    {
        rt_thread_startup(thread);
    }
    else {
        ret=RT_ERROR;
    }

    return ret;
}

/* 导出到 msh 命令列表中 */
//MSH_CMD_EXPORT(uart_sample, uart device dma sample);
INIT_APP_EXPORT(uart_sample);



/*static int hmi_rx_thread_init(void)
{
    rt_thread_t tid = rt_thread_create("hmi_rx",
                                hmi_rx_thread_entry,
                                       RT_NULL,
                                       1024,
                                       15,
                                       10);
    if (tid) rt_thread_startup(tid);
    return RT_EOK;
}
INIT_APP_EXPORT(hmi_rx_thread_init);*/


/*static void hmi_rx_thread_entry(void *parameter)
{
    char ch;

     --- 原有指纹变量 (一字未改) ---
    char buffer[FRAME_MAXLEN];
    uint8_t offset=0;
    uint8_t lenofname=0;

     --- 新增密码变量 ---
    char pwd_buf[64];
    uint8_t pwd_idx = 0;

    while (1)
    {
        while (rt_device_read(hmi_serial, -1, &ch, 1) != 1)
        {
            rt_sem_take(&hmi_rx_sem, RT_WAITING_FOREVER);
        }

         =======================================================
         [新增] 密码接收通道 (独立运行，绝对不干扰下方指纹代码)
         =======================================================
        if (pwd_idx < sizeof(pwd_buf) - 1)
        {
            pwd_buf[pwd_idx++] = ch;
           // rt_kprintf("[System001] Verifying HMI Input PWD: %s\n", pwd_buf);
        }

         判定 HMI 串口屏标准的三个 0xFF 结尾
        if (pwd_idx >= 3 &&
            (uint8_t)pwd_buf[pwd_idx - 1] == 0xFF &&
            (uint8_t)pwd_buf[pwd_idx - 2] == 0xFF &&
            (uint8_t)pwd_buf[pwd_idx - 3] == 0xFF)
        {
            int user_pwd = extract_hmi_number((uint8_t *)pwd_buf, pwd_idx);
          //  rt_kprintf("[System002] Verifying HMI Input PWD: %d\n", user_pwd);
            if (user_pwd >= 0)
            {
                verify_hmi_password(user_pwd); // 调用密码验证开门
            }
             处理完毕后清空密码缓冲区
            pwd_idx = 0;
            rt_memset(pwd_buf, 0, sizeof(pwd_buf));
        }
        else if (pwd_idx >= sizeof(pwd_buf) - 1)
        {
             防止收到长段指纹数据时密码缓冲区溢出
            pwd_idx = 0;
            rt_memset(pwd_buf, 0, sizeof(pwd_buf));
        }
         =======================================================


         =======================================================
         [原有] 指纹接收通道 (以下所有代码与你原来的一模一样！)
         =======================================================
         如果上一帧已处理完毕，则开始接收新帧
        if (hmi_inputok == 0)
        {
             根据当前偏移量判断帧头位置
            switch (offset)
            {
            case 0:      等待第一个帧头
                if (ch == FRAME_START)
                {
                    buffer[offset++] = ch;
                }
                break;

            case 1:      等待第二个帧头
                if (ch == FRAME_START)
                {
                    buffer[offset++] = ch;
                }
                else
                {
                    offset = 0;    帧头错误，重新开始
                }
                break;

            default:     数据区或帧尾，直接存入
                buffer[offset++] = ch;
                break;
            }

             检查是否收到帧结束标志
            if (ch == FRAME_END)
            {
                 计算名称长度（总长度 - 帧头2字节 - 状态1字节 - ID2字节 - 结束符1字节 = 名称长度）
                lenofname = offset - 8;
                FRstate = buffer[2];
                FRid = (rt_uint16_t)buffer[4] * 256 + buffer[3];

                if (lenofname > 0)
                {
                    memcpy(name, &buffer[7], lenofname);
                }
                name[lenofname] = '\0';    确保字符串结尾

                 清空缓冲区，准备下一帧
                offset = 0;
                memset(buffer, 0, FRAME_MAXLEN);

                 打印解析结果（调试用）
                rt_kprintf("FRstate=%d, FRid=%d, name=%s\n", FRstate, FRid, name);

                 若帧状态为2（例如删除指纹成功），发送事件
                if (FRstate == 2)
                {
                    rt_event_send(evt_fp_p, evt_deletefr_set);
                    rt_kprintf("rt_event_send evt_deletefr_set.\r\n");
                }

                 标记当前帧已处理完毕，外部可以开始新帧
                hmi_inputok = 1;
            }

             防止缓冲区溢出，如果超出最大长度则重置
            if (offset >= FRAME_MAXLEN)
            {
                offset = 0;
                memset(buffer, 0, FRAME_MAXLEN);
            }
        }

         小延时，让出CPU给其他任务
        rt_thread_mdelay(2);
    }
}*/
static void hmi_rx_thread_entry(void *parameter)
{
    char ch;
    char buffer[FRAME_MAXLEN];
    uint8_t offset = 0;
    uint8_t lenofname = 0;

    while (1)
    {
        while (rt_device_read(hmi_serial, -1, &ch, 1) != 1)
        {
            rt_sem_take(&hmi_rx_sem, RT_WAITING_FOREVER);
        }

        if (hmi_inputok == 0)
        {
            switch (offset)
            {
            case 0:
                /* 【修改点】：等待指纹(0xAA)、数字密码(0-9)、或 WiFi配置的开头字母('W') */
                if (ch == FRAME_START || ch == CARD_FRAME_START || (ch >= '0' && ch <= '9') || ch == 'W')
                {
                    buffer[offset++] = ch;
                }
                break;

            case 1:
                if (buffer[0] == FRAME_START)
                {
                    if (ch == FRAME_START) {
                        buffer[offset++] = ch;
                    } else {
                        offset = 0;
                    }
                }
                else if (buffer[0] == CARD_FRAME_START)
                {
                    if (ch == CARD_FRAME_END)
                    {
                        /* 无命令字节的裸帧: CC DD → 直接触发 */
                        rc522_door_trigger();
                        offset = 0;
                        memset(buffer, 0, FRAME_MAXLEN);
                    }
                    else
                    {
                        /* 可能是命令字节 'S'/'E'，存入，帧尾在 default 处理 */
                        buffer[offset++] = ch;
                    }
                }
                else
                {
                    buffer[offset++] = ch;
                }
                break;

            default:
                buffer[offset++] = ch;

                /* ================== 分支 A：指纹逻辑 ================== */
                if (buffer[0] == FRAME_START && ch == FRAME_END)
                {
                    if (offset >= 8)
                    {
                        lenofname = offset - 8;
                        FRstate = buffer[2];
                        FRid = (rt_uint16_t)buffer[4] * 256 + buffer[3];

                        if (lenofname >= sizeof(name))
                        {
                            lenofname = sizeof(name) - 1;
                        }

                        if (lenofname > 0)
                        {
                            memcpy(name, &buffer[7], lenofname);
                        }
                        name[lenofname] = '\0';

                        rt_kprintf("FRstate=%d, FRid=%d, name=%s\n", FRstate, FRid, name);

                        if (FRstate == 2) rt_event_send(evt_fp_p, evt_deletefr_set);
                        hmi_inputok = 1;
                    }
                    else
                    {
                        rt_kprintf("[HMI] Invalid fingerprint frame len=%d\n", offset);
                    }

                    offset = 0;
                    memset(buffer, 0, FRAME_MAXLEN);
                }
                /* ================== 分支 D：刷卡帧 ================== */
                else if (buffer[0] == CARD_FRAME_START && ch == CARD_FRAME_END)
                {
                    uint8_t cmd = (offset >= 3) ? buffer[1] : 0;

                    if (cmd == CARD_CMD_SCAN || cmd == 0)
                        rc522_door_trigger();
                    else if (cmd == CARD_CMD_STOP)
                        rc522_door_stop();

                    rt_kprintf("[HMI] Card frame: cmd='%c'\n", cmd ? cmd : ' ');

                    offset = 0;
                    memset(buffer, 0, FRAME_MAXLEN);
                }
                /* ==== 结束符检测：判断末尾是否连续收到 3 个 0xFF ==== */
                else if (offset >= 3 &&
                         (uint8_t)buffer[offset - 1] == 0xFF &&
                         (uint8_t)buffer[offset - 2] == 0xFF &&
                         (uint8_t)buffer[offset - 3] == 0xFF)
                {
                    /* ================== 分支 B：动态密码逻辑 ================== */
                    if (buffer[0] >= '0' && buffer[0] <= '9')
                    {
                        int user_pwd = extract_hmi_number((uint8_t *)buffer, offset);
                        if (user_pwd >= 0) verify_hmi_password(user_pwd);
                    }
                    /* ================== 分支 C：WiFi 配网逻辑 ================== */
                    else if (buffer[0] == 'W')
                    {
                        /* 将第一个 0xFF 替换为字符串结束符 '\0'，彻底抛弃后面的乱码 */
                        buffer[offset - 3] = '\0';

                        /* 调用我们刚才写的 WiFi 解析函数 */
                        process_wifi_config((char *)buffer);
                    }

                    /* 处理完毕，清空缓冲区 */
                    offset = 0;
                    memset(buffer, 0, FRAME_MAXLEN);
                }
                break;
            }

            if (offset >= FRAME_MAXLEN)
            {
                offset = 0;
                memset(buffer, 0, FRAME_MAXLEN);
            }
        }
        rt_thread_mdelay(2);
    }
}





/**
 * @brief 从串口接收缓冲区中提取纯数字组合成的整数密码
 * @param buffer 串口接收到的原始数据缓冲区
 * @param len    接收到的数据总长度
 * @return 提取出的整数密码。如果没有找到有效数字，返回 -1
 */
int extract_hmi_number(uint8_t *buffer, uint16_t len)
{
    char num_str[16] = {0}; // 用于临时存放提取出来的字符格式数字
    int index = 0;

    /* 遍历缓冲区，挑出所有的 ASCII 数字字符 (0-9) */
    for (int i = 0; i < len; i++)
    {
        if (buffer[i] >= '0' && buffer[i] <= '9')
        {
            num_str[index++] = buffer[i];

            /* 防止密码超长导致数组越界，最多允许提取 10 位数 */
            if (index >= 10) break;
        }
    }

    /* 如果提取到了有效数字，将其转换为整数返回 */
    if (index > 0)
    {
        return atoi(num_str); // atoi 把字符串 "1234" 变成整数 1234
    }

    return -1; // 缓冲区里全是乱码或 0xFF，没有包含数字
}


/* ================== 动态密码门禁系统扩展 ================== */



/**
 * @brief 向 HMI 串口屏发送指令 (复用现有的 hmi_serial)
 */
void send_hmi_cmd(const char *cmd)
{
    if (hmi_serial == RT_NULL) return;

    rt_device_write(hmi_serial, 0, cmd, rt_strlen(cmd));
    uint8_t end_buf[3] = {0xFF, 0xFF, 0xFF};
    rt_device_write(hmi_serial, 0, end_buf, 3);
}



/**
 * @brief 验证从 HMI 屏幕接收到的密码
 */
void verify_hmi_password(int input_pwd)
{
    rt_kprintf("[System] Verifying HMI Input PWD: %d\n", input_pwd);

    if (current_dynamic_pwd == 0)
    {
        rt_kprintf("[System] Rejected: No active dynamic password!:%d\n",current_dynamic_pwd);
        send_hmi_cmd("t1.txt=\"No Active PWD!\"");
        return;
    }

    if (input_pwd == current_dynamic_pwd)
    {
        rt_kprintf("[System] Password Correct! Door Unlocked.\n");
        /* 密码正确，通知屏幕跳转到主页 (假设页面ID为1) */
        send_hmi_cmd("page monitoringpage");


        /* 密码用后即焚 */
        current_dynamic_pwd = 0;
    }
    else
    {
        rt_kprintf("[System] Password Incorrect!\n");
        send_hmi_cmd("t1.txt=\"Wrong PWD!\"");
    }
}


/**
 * @brief 随机生成 6 位动态密码并上传至 OneNET 云平台
 */
void generate_and_upload_password(void)
{
    /* 1. 设置随机数种子，保证每次生成的随机数序列不同 */
    srand((unsigned int)rt_tick_get());

    /* 2. 生成 100000 ~ 999999 之间的随机 6 位数密码 */
    // rand() 通常生成 0 ~ 32767 之间的整数，有些平台的 RAND_MAX 会更大。
    // 为了确保在所有平台上都能生成足够大的数字，我们用两个 rand() 拼接/乘法来扩大范围，
    // 或者利用随机数生成一个足够大的基数。

    // 这里推荐一种更稳妥的跨平台 6 位随机数生成法：
    int new_pwd = (rand() % 900) * 1000 + (rand() % 1000); // 结果范围 0 ~ 899999
    new_pwd += 100000; // 提升基数，结果范围：100000 ~ 999999

    /* 更新全局密码变量 */
    current_dynamic_pwd = new_pwd;
    rt_kprintf("\n[System] ------------------------------------\n");
    rt_kprintf("[System] Generated New 6-Digit PWD: %d\n", current_dynamic_pwd);

    /* 3. 将新密码作为“属性”上传到 OneNET 新版云平台 */
    if (onenet_mqtt_upload_digit("door_pwd", current_dynamic_pwd) == RT_EOK)
    {
        rt_kprintf("[Cloud] Upload 6-Digit PWD to OneNET Success!\n");

        /* 4. 通知 HMI 屏幕：新密码已生成 */
        send_hmi_cmd("t1.txt=\"New 6-Digit PWD Generated\"");
    }
    else
    {
        rt_kprintf("[Cloud] Error: Upload PWD Failed!\n");
    }
    rt_kprintf("[System] ------------------------------------\n\n");
}

/* ================= 测试辅助 ================= */
/* 导出一个控制台命令，方便你在电脑上输入命令随时测试生成 */
MSH_CMD_EXPORT_ALIAS(generate_and_upload_password, gen_pwd, Generate a random pwd and upload to OneNET);





/* =============== 提取并连接 WiFi 的辅助函数 =============== */
void process_wifi_config(char *str)
{
    /* 验证前缀是否正确 */
    if (rt_strncmp(str, "WIFI:", 5) == 0)
    {
        char *ssid_start = str + 5;
        char *comma_pos = strchr(ssid_start, ',');

        if (comma_pos != RT_NULL)
        {
            *comma_pos = '\0';             // 将逗号替换为结束符，分割出账号
            char *pwd_start = comma_pos + 1; // 逗号后面紧跟着的就是密码

            if (ssid_start[0] == '\0' || pwd_start[0] == '\0')
            {
                rt_kprintf("[System] WiFi Config format error (empty ssid/pwd).\n");
                send_hmi_cmd("wifipage.t2.txt=\"Invalid WiFi Param\"");
                return;
            }

            if (rt_strlen(ssid_start) > 32 || rt_strlen(pwd_start) > 64)
            {
                rt_kprintf("[System] WiFi Config too long (ssid/pwd).\n");
                send_hmi_cmd("wifipage.t2.txt=\"WiFi Param Too Long\"");
                return;
            }

            rt_kprintf("[System] Get HMI WiFi Config - SSID: %s, PWD: %s\n", ssid_start, pwd_start);

            /* ========================================================== */
            /* 使用 RT-Thread 的 AT 框架直接发送 WiFi 连接指令              */
            /* ========================================================== */

            /* 获取系统中第一个初始化的 AT 客户端 (通常就是你的 ESP8266) */
            at_client_t client = at_client_get_first();
            if (client == RT_NULL)
            {
                rt_kprintf("[System] Error: AT client not found!\n");
                return;
            }

            /* 1. 强制将 ESP8266 设置为 Station 模式 (AT+CWMODE=1)
             * 此处不需要等待特定的返回结果，传入 RT_NULL 即可
             */
            at_obj_exec_cmd(client, RT_NULL, "AT+CWMODE=1");
            rt_thread_mdelay(500); // 稍微等模块反应一下

            /* 2. 创建一个 AT 响应接收容器
             * 参数：最大接收字节128，期望的响应行数0，超时时间 15 秒（连 WiFi 需要较长时间）
             */
            at_response_t resp = at_create_resp(128, 0, rt_tick_from_millisecond(15000));
            if (resp != RT_NULL)
            {
                rt_kprintf("[System] Sending AT+CWJAP command to connect...\n");

                /* 3. 发送核心连接指令：AT+CWJAP="账号","密码"
                 * at_obj_exec_cmd 函数会自动阻塞等待，直到模块返回 OK 或者超时
                 */
                if (at_obj_exec_cmd(client, resp, "AT+CWJAP=\"%s\",\"%s\"", ssid_start, pwd_start) == RT_EOK)
                {
                    rt_kprintf("[System] WiFi Connected Successfully!\n");

                    /* 如果你有串口屏发送函数，可以解开这句注释提示用户 */
                    send_hmi_cmd("wifipage.t2.txt=\"WiFi Connected!\"");
                }
                else
                {
                    rt_kprintf("[System] WiFi Connection Failed or Timeout!\n");
                    send_hmi_cmd("wifipage.t2.txt=\"WiFi Failed!\"");
                }

                /* 4. 务必释放响应容器内存，防止内存泄漏 */
                at_delete_resp(resp);
            }
        }
        else
        {
            rt_kprintf("[System] WiFi Config format error (missing comma).\n");
        }
    }
}
