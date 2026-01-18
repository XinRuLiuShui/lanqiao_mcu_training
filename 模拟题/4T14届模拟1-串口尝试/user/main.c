#include "Init.h"
#include "Key.h"
#include "Led.h"
#include "Seg.h"
#include "Uart.h"
#include "ds1302.h"
#include "iic.h"
#include "intrins.h"
#include "onewire.h"
#include "ultrasound.h"
#include <STC15F2K60S2.h>
#include <stdio.h>
#include <string.h>
unsigned char Key_Slow_Down;                      // 按键减速变量
unsigned char Key_Val, Key_Old, Key_Down, Key_Up; // 获取按键读取

unsigned int Seg_Slow_Down; // 数码管显示减速变量
unsigned char Seg_Pos;      // 数码管显示位选变量
unsigned char Seg_Buf[8] = {10, 10, 10, 10,
                            10, 10, 10, 10}; // 数码管显示数值数组
unsigned char Seg_Point[8] = {0, 0, 0, 0,
                              0, 0, 0, 0}; // 数码管显示是否加小数点数组

// led显示
unsigned char ucLed[8] = {0}; // 0为熄灭，1为点亮

unsigned char Timer_100Ms; // 延时50ms变量

bit Led_Blink_Flag; // 数码管闪烁标志位

unsigned char Seg_Mode = 0; // 0-测距界面 1-参数界面
float Temperature;

unsigned char can_shu_mode;   // 0-距离参数 1-温度参数
unsigned char gong_chan_mode; // 0-校准值 1-传输速度 2-DAC下限

unsigned char Distance_Value = 30;
unsigned char Distance_Ctrl = 30;

unsigned char Distance;

bit send_flag;
// 串口发送数组
unsigned char str[5];

void Timer0Init(void) // 0.1毫秒@12.000MHz
{
  AUXR &= 0x7F; // 定时器时钟12T模式
  TMOD &= 0xF0; // 设置定时器模式
  TMOD |= 0x05;
  TL0 = 0x0; // 设置定时初值
  TH0 = 0x0; // 设置定时初值
  TF0 = 0;   // 清除TF0标志
  TR0 = 1;   // 定时器0开始计时
}

// 定时器1初始化函数
// 1ms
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

void Timer2Init(void) // 100微秒@12.000MHz
{
  AUXR &= 0xFB; // 定时器时钟12T模式
  T2L = 0x9C;   // 设置定时初值
  T2H = 0xFF;   // 设置定时初值
  AUXR |= 0x10; // 定时器2开始计时
  IE2 |= (1 << 2);
}

// 按键处理函数
void Key_Proc(void) {
  unsigned char i;

  // Distance = Ut_Wave_Data();
  if (Key_Slow_Down) // 按键减速（消抖）
    return;
  Key_Slow_Down = 1;

  Key_Val = Key_Read();                     // 获取被按下的按键的值
  Key_Down = Key_Val & (Key_Old ^ Key_Val); // 获取按键的下降沿
  Key_Up = ~Key_Val & (Key_Old ^ Key_Val);  // 获取按键的上升沿
  Key_Old = Key_Val;

  switch (Key_Down) { // 若有按键按下
  case 4:             // 按键4被按下
    Seg_Mode++;
    if (Seg_Mode == 2) {
      Seg_Mode = 0;
    }
    if (Seg_Mode == 0) {
      Distance_Ctrl = Distance_Value;
    }

    break;

  case 8:
    if (Seg_Mode == 0) {
      Distance_Ctrl = Distance;
      Distance_Value = Distance;
    }

    break;
  case 9: // 按键5被按下
    send_flag = 1;
    break;
  case 12:
    if (Seg_Mode == 1) {
      Distance_Value += 10;
    }
    break;
  case 16:
    if (Seg_Mode == 1) {
      if (Distance_Value <= 10) {
        Distance_Value = 0;
      } else {
        Distance_Value -= 10;
      }
    }
    break;
  }
}
void Seg_Proc(void) {
  unsigned char i;

  switch (Seg_Slow_Down) {
  case 200: // 计时为400ms时
    Distance = Ut_Wave_Data();

    if (send_flag) {
      send_flag = 0;
      // if (Distance >= 100) {
      //   str[0] = ((Distance / 100 + '0'));
      //   str[1] = ((Distance / 10 % 10 + '0'));
      //   str[2] = ((Distance % 10 + '0'));
      // } else if (Distance >= 10) {
      //   str[0] = ((Distance / 10 + '0'));
      //   str[1] = ((Distance % 10 + '0'));
      //   str[2] = '\0';
      // } else {
      //   str[0] = ((Distance % 10 + '0'));
      //   str[1] = '\0';
      // }

      printf("Distance:%bucm\r\n", Distance);
      // str[1] = ((unsigned int)(Distance * 10) % 10 + '0');
      // str[2] = ((unsigned int)(Distance * 100) % 10 + '0');

      // Uart_Send_String("Distance:");
      // Uart_Send_String(str);
      // Uart_Send_String("cm");
      // Uart_Send_String("\r\n");
    }
    Temperature = rd_temperature();
    Seg_Slow_Down += 1; // 继续加1
    break;
  }

  if (!(Seg_Slow_Down % 10)) {
    Seg_Slow_Down += 1; // 继续加1
    switch (Seg_Mode) {
    case 0:

      Seg_Buf[0] = 18;
      Seg_Buf[1] = 1;
      Seg_Buf[2] = 10;
      Seg_Buf[3] = 10;
      Seg_Buf[4] = 10;
      Seg_Buf[5] = (Distance / 100) ? Distance / 100 : 10;
      Seg_Buf[6] = (Distance / 10) ? Distance / 10 % 10 : 10;
      Seg_Buf[7] = Distance % 10;

      break;
    case 1:
      Seg_Buf[0] = 18;
      Seg_Buf[1] = 2;
      Seg_Buf[2] = 10;
      Seg_Buf[3] = 10;
      Seg_Buf[4] = 10;
      Seg_Buf[5] = (Distance_Value / 100) ? Distance_Value / 100 : 10;
      Seg_Buf[6] = (Distance_Value / 10) ? Distance_Value / 10 % 10 : 10;
      Seg_Buf[7] = Distance_Value % 10;
      break;
    }
  }
}

// LED显示函数及其他显示内容
void Led_Proc(void) {
  unsigned char i;
  ucLed[0] = (Seg_Mode == 0) ? 1 : 0;
  ucLed[1] = (Seg_Mode == 1) ? 1 : 0;
  if (Distance > Distance_Ctrl) {
    ucLed[2] = Led_Blink_Flag ? 1 : 0;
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

  // 以500ms的间隔闪烁
  if (++Timer_100Ms >= 100) {
    Timer_100Ms = 0;
    Led_Blink_Flag ^= 1;
  }
}

void Uart1_Isr(void) interrupt 4 {}
void main(void) {
  unsigned char i;
  System_Init(); // 关闭LED灯和蜂鸣器
  // 防止温度上电为85
  while (rd_temperature() == 85)
    ;
  Timer0Init(); // 定时器0初始化
  Timer1Init(); // 定时器1初始化
  UartInit();
  // Timer2Init();
  while (1) {
    Key_Proc(); // 按键处理函数
    Seg_Proc(); // 数码管处理函数
    Led_Proc(); // LED显示函数及温度采集
  }
}
