#include <rtthread.h>
#include <webclient.h>
#include <cJSON.h>
#include <stdlib.h>
#include <HMI_sample.h>
#include "weather.h"
#include <rtdbg.h>

// 获取天气并解析
static void get_weather_data(void)
{
    const char *url = "http://116.62.81.138/v3/weather/now.json?key=Smm3vbGJqH8JqSRwr&location=fujianfuzhou&language=en";
    //https://api.seniverse.com/v3/weather/now.json?key=ShwR6bsPz0Sbl8lxG&location=fujianfuzhou&language=zh-Hans&unit=c
    char *response = RT_NULL;
    size_t resp_len = 0;
    char hmi_buf[64] = {0};
    // 获取天气
    if (webclient_request(url, RT_NULL, RT_NULL, 0, (void **)&response, &resp_len) < 0)
    {
        if (response) web_free(response);
        return;
    }
   //解析
    cJSON *root = cJSON_Parse(response);
    if (root)
    {
        cJSON *results = cJSON_GetObjectItem(root, "results");
        if (results)
        {
            cJSON *now = cJSON_GetObjectItem(cJSON_GetArrayItem(results, 0), "now");
            if (now)
            {
                char *w_code = cJSON_GetObjectItem(now, "code")->valuestring;
                char *w_temp = cJSON_GetObjectItem(now, "temperature")->valuestring;

                // 获取对应的十六进制编码
                const char *hex_str = get_weather_hex_by_code(atoi(w_code));

                // 发送天气到串口屏
                sprintf(hmi_buf, "homepage.t2.txt=\"%s  %s\xb0\"", hex_str,w_temp);
                hmi_serial_send(hmi_buf);

                rt_thread_mdelay(5);

                sprintf(hmi_buf, "homepage.p0.pic=%d", hex_str);
                hmi_serial_send(hmi_buf);

                rt_kprintf("homepage.t2.txt=\"%s %s\xb0\"\xff\xff\xff", hex_str,w_temp);
            }
        }
        cJSON_Delete(root);
    }
    if (response) web_free(response);
}

// 天气后台服务线程
static void weather_thread_entry(void *parameter)
{
    while (1)
    {
        get_weather_data();
        rt_thread_mdelay(1800000); // 30 分钟刷新一次
    }
}
static int weather_thread_start(void)
{
    rt_err_t ret = RT_EOK;
    rt_thread_t tid = rt_thread_create("weather_thread", weather_thread_entry, RT_NULL, 2048, 20, 10);
    if (tid) rt_thread_startup(tid);
    rt_kprintf("weather_thread startup\n");
    get_weather_data();
    return ret;
}
INIT_APP_EXPORT(weather_thread_start);

//根据天气代码生成中文文字GB2312编码
const char* get_weather_hex_by_code(int code)
{
    switch (code)
    {
        case 0: case 1: case 2: case 3:
            return "\xc7\xe7"; // 晴
        case 4:
            return "\xb6\xe0\xd4\xc6"; // 多云
        case 5: case 6:
            return "\xc7\xe7\xbc\xe4\xb6\xe0\xd4\xc6"; // 晴间多云
        case 7: case 8:
            return "\xb4\xf3\xb2\xbf\xb6\xe0\xd4\xc6"; // 大部多云
        case 9:
            return "\xd2\xf5"; // 阴
        case 10:
            return "\xd5\xf3\xd3\xea"; // 阵雨
        case 11:
            return "\xc0\xd7\xd5\xf3\xd3\xea"; // 雷阵雨
        case 12:
            return "\xC0\xD7\xD5\xF3\xD3\xEA\xB0\xE9\xD3\xD0\xB1\xF9\xB1\xA2"; // 雷阵雨伴有冰雹
        case 13:
            return "\xd0\xa1\xd3\xea"; // 小雨
        case 14:
            return "\xd6\xd0\xd3\xea"; // 中雨
        case 15:
            return "\xb4\xf3\xd3\xea"; // 大雨
        case 16:
            return "\xb1\xa9\xd3\xea"; // 暴雨
        case 17:
            return "\xb4\xf3\xb1\xa9\xd3\xea"; // 大暴雨
        case 18:
            return "\xcc\xd8\xb4\xf3\xb1\xa9\xd3\xea"; // 特大暴雨
        case 19:
            return "\xb6\xb3\xd3\xea"; // 冻雨
        case 20:
            return "\xd3\xea\xbc\xd0\xd1\xa9"; // 雨夹雪
        case 21:
            return "\xd5\xf3\xd1\xa9"; // 阵雪
        case 22:
            return "\xd0\xa1\xd1\xa9"; // 小雪
        case 23:
            return "\xd6\xd0\xd1\xa9"; // 中雪
        case 24:
            return "\xb4\xf3\xd1\xa9"; // 大雪
        case 25:
            return "\xb1\xa9\xd1\xa9"; // 暴雪
        case 26:
            return "\xb8\xa1\xb3\xbe"; // 浮尘
        case 27:
            return "\xd1\xef\xc9\xb3"; // 扬沙
        case 28:
            return "\xc9\xb3\xb3\xbe\xb1\xa9"; // 沙尘暴
        case 29:
            return "\xc7\xbf\xc9\xb3\xb3\xbe\xb1\xa9"; // 强沙尘暴
        case 30:
            return "\xce\xed"; // 雾
        case 31:
            return "\xf6\xb2"; // 霾
        case 32:
            return "\xb7\xe7"; // 风
        case 33:
            return "\xb4\xf3\xb7\xe7"; // 大风
        case 34:
            return "\xec\xab\xb7\xe7"; // 飓风
        case 35:
            return "\xc8\xc8\xb4\xf8\xb7\xe7\xb1\xa9"; // 热带风暴
        case 36:
            return "\xc1\xfa\xbe\xed\xb7\xe7"; // 龙卷风
        case 37:
            return "\xc0\xe4"; // 冷
        case 38:
            return "\xc8\xc8"; // 热
        case 99:
        default:
            return "\xce\xb4\xd6\xaa"; // 未知
    }
}
