#include <STC15F2K60S2.h>
#include <stdio.h>
#include "Init.h"
#include "Key.h"
#include "Led.h"
#include "Seg.h"
#include "Uart.h"
#include "ds1302.h"
#include "iic.h"
#include "intrins.h"
#include "onewire.h"

unsigned char Key_Slow_Down;                       // 按键减速变量
unsigned char Key_Val, Key_Old, Key_Down, Key_Up;  // 获取按键读取
unsigned char Key_Flag;                            // 按键9计时标志位
unsigned int Key_Time;                             // 按键9按下的时间

unsigned int Seg_Slow_Down;  // 数码管显示减速变量
unsigned char Seg_Pos;       // 数码管显示位选变量
unsigned char Seg_Buf[8] = {10, 10, 10, 10,
                            10, 10, 10, 10};  // 数码管显示数值数组
unsigned char Seg_Point[8] = {0, 0, 0, 0,
                              0, 0, 0, 0};  // 数码管显示是否加小数点数组
unsigned char Seg_Disp_Mode;  // 数码管显示模式 0-显示时间 1-回显模式
                              // 2-温度参数设置模式 3-触发模式

unsigned char Mode = 0;  // 0-模式1 1-模式2
float DAC_value;

// 温度
float temperature;                   // 保存读取的温度值
unsigned char Temperature_Val = 25;  // 保存设置的温度参数,初始值为25
unsigned char Temperature_Ctrl = 25;  // 真正温度参数控制值

// 延时变量
unsigned int Uart_3000Ms;  // 延时3S变量

// 串口发送数组
unsigned char str[5];

// led显示
unsigned char ucLed[8] = {0};

// 定时器1初始化函数
void Timer1Init(void) {
  AUXR &= 0xBF;
  TMOD &= 0x0f;
  TL1 = 0x18;
  TH1 = 0xFC;
  TF1 = 0;
  TR1 = 1;
  ET1 = 1;
  EA = 1;
}

// 按键处理函数
void Key_Proc(void) {
  if (Key_Slow_Down)  // 按键减速（消抖）
    return;
  Key_Slow_Down = 1;

  Key_Val = Key_Read();                      // 获取被按下的按键的值
  Key_Down = Key_Val & (Key_Old ^ Key_Val);  // 获取按键的下降沿
  Key_Up = ~Key_Val & (Key_Old ^ Key_Val);   // 获取按键的上升沿
  Key_Old = Key_Val;

  switch (Key_Down) {              // 若有按键按下
    case 4:                        // 按键4被按下
      if (++Seg_Disp_Mode == 3) {  // 界面循环
        Seg_Disp_Mode = 0;
      }

      if (Seg_Disp_Mode ==
          2) {  // 从界面1切换到界面2时，温度参数赋给真正温度参数
        Temperature_Ctrl = Temperature_Val;
      }
      break;
    case 5:               // 按键5被按下
      if (++Mode == 2) {  // 模式1和2，循环切换
        Mode = 0;
      }
      break;
    case 8:  // 按键8被按下
      if (Seg_Disp_Mode == 1) {
        // 若处于模式1，温度参数减1，减至255置为0
        if (--Temperature_Val == 255) {
          Temperature_Val = 0;
        }
      }
      break;
    case 9:  // 按键9被按下
      if (Seg_Disp_Mode == 1) {
        // 若处于模式1，温度参数加1，加至100置为99
        if (++Temperature_Val == 100) {
          Temperature_Val = 99;
        }
      }
      break;
  }
}
void Seg_Proc(void) {
  switch (Seg_Slow_Down) {
    case 400:                          // 计时为400ms时
      Seg_Slow_Down += 1;              // 继续加1
      temperature = rd_temperature();  // 读取温度值
      break;
  }
  // 数码管显示数据30毫秒刷新一次
  if (!(Seg_Slow_Down % 30)) {
    Seg_Slow_Down += 1;  // 继续加1
    switch (Seg_Disp_Mode) {
      case 0:  // 界面1显示实时温度
        Seg_Buf[0] = 11;
        Seg_Buf[4] = (unsigned char)temperature / 10;
        Seg_Buf[5] = (unsigned char)temperature % 10;
        Seg_Point[5] = 1;
        Seg_Buf[6] = (unsigned int)(temperature * 10) % 10;
        Seg_Buf[7] = (unsigned int)(temperature * 100) % 10;
        break;
      case 1:  ////界面2显示温度参数
        Seg_Buf[0] = 15;
        Seg_Point[5] = 0;
        Seg_Buf[4] = 10;
        Seg_Buf[5] = 10;
        Seg_Buf[6] = Temperature_Val / 10;
        Seg_Buf[7] = Temperature_Val % 10;
        break;
      case 2:  // 界面3显示DAC输出电压
        // 注意
        // unsigned char的数值范围为0-255 1个字节
        // unsigned int的数值范围为0-65535 2个字节
        Seg_Buf[0] = 17;
        Seg_Point[5] = 1;
        Seg_Buf[5] = (unsigned char)DAC_value;
        Seg_Buf[6] = (unsigned int)(DAC_value * 10) % 10;
        Seg_Buf[7] = (unsigned int)(DAC_value * 100) % 10;
        break;
    }
  }
}

// LED显示函数及其他显示内容
void Led_Proc(void) {
  ucLed[0] = (Mode == 0);
  ucLed[1] = (Seg_Disp_Mode == 0);
  ucLed[2] = (Seg_Disp_Mode == 1);
  ucLed[3] = (Seg_Disp_Mode == 2);

  if (Mode == 0) {
    // 注意Temperature_Ctrl才是真正的温度控制参数
    if (temperature < Temperature_Ctrl) {
      DAC_value = 0;
    } else {
      DAC_value = 5;
    }
  }
  if (Mode == 1) {
    if (temperature <= 20) {
      DAC_value = 1;
    }
    if (temperature >= 40) {
      DAC_value = 4;
    }
    if (temperature > 20 && temperature < 40) {
      DAC_value = temperature * 3 / 20.0 - 2;
    }
  }
  // 尝试将Da_Write函数放在定时器1服务函数中，但是会导致温度的实时显示异常
  // 可能是因为DAC输出需要连续，而定时器1服务函数是每1ms进入1次
  Da_Write(DAC_value * 51);
}

void main(void) {
  System_Init();                  // 关闭LED灯和蜂鸣器
  while (rd_temperature() == 85)  // 防止数码管上显示温度为85度
    ;
  temperature = rd_temperature();
  Timer1Init();  // 定时器1初始化
  UartInit();    // 串口初始化
  while (1) {
    Key_Proc();  // 按键处理函数
    Seg_Proc();  // 数码管处理函数
    Led_Proc();  // LED显示函数及DAC输出
  }
}

// 定时器1中断服务函数
void Timer1Server(void) interrupt 3 {
  if (++Key_Slow_Down == 10) {
    Key_Slow_Down = 0;
  }

  if (++Seg_Slow_Down == 500)
    Seg_Slow_Down = 0;

  if (++Seg_Pos == 8)
    Seg_Pos = 0;

  Seg_Disp(Seg_Pos, Seg_Buf[Seg_Pos], Seg_Point[Seg_Pos]);
  Led_Disp(Seg_Pos, ucLed[Seg_Pos]);
  // if (++Uart_3000Ms >= 3000) {
  //   Uart_3000Ms = 0;
  //   str[0] = ((unsigned char)temperature / 10 + '0');
  //   str[1] = ((unsigned char)temperature % 10 + '0');
  //   str[2] = '.';
  //   str[3] = ((unsigned int)(temperature * 10) % 10 + '0');
  //   str[4] = 0;
  //   Uart_Send_String("temperature is ");
  //   Uart_Send_String(str);
  //   Uart_Send_String("\r\n");
  //   Da_Write(DAC_value * 51);
  // }

  // 串口输出DAC输出信息，进行调试
  if (++Uart_3000Ms >= 3000) {
    Uart_3000Ms = 0;
    str[0] = ((unsigned char)DAC_value + '0');
    str[1] = ((unsigned int)(DAC_value * 10) % 10 + '0');
    str[2] = ((unsigned int)(DAC_value * 100) % 10 + '0');
    Uart_Send_String("DAC_value is ");
    Uart_Send_String(str);
    Uart_Send_String("\r\n");
  }
}
