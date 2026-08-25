/*
 * 立创开发板软硬件资料与相关扩展板软硬件资料官网全部开源
 * 开发板官网：www.lckfb.com
 * 技术支持常驻论坛，任何技术问题欢迎随时交流学习
 * 立创论坛：https://oshwhub.com/forum
 * 关注bilibili账号：【立创开发板】，掌握我们的最新动态！
 * 不靠卖板赚钱，以培养中国工程师为己任
 * Change Logs:
 * Date           Author       Notes
 * 2024-06-14     LCKFB-LP    first version
 */
#include "board.h"
#include "stdio.h"
#include "bsp_uart.h"
#include "bsp_sht20.h"

int32_t main(void)
{
	board_init();		// 开发板初始化
	uart1_init(115200);	// 串口1波特率115200
	
    //引脚初始化
    SHT20_GPIO_INIT();
    
    //等待传感器上电初始化完成
    delay_ms(20);
	
	while(1)
	{
        //采集温度
        printf("温度 = %.2f\r\n", SHT20_Read(0xf3) );
        //采集湿度
        printf("湿度 = %.2f\r\n", SHT20_Read(0xf5) );
                
        printf("\r\n");
        delay_ms(500);
	}
}

