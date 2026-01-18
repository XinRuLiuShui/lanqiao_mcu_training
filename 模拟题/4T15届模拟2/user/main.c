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

unsigned char Timer_50Ms; // 延时50ms变量

bit Led_Blink_Flag; // 数码管闪烁标志位

unsigned char Seg_Mode = 0; // 0-模式1 1-模式2
unsigned char Mode;
float Temperature;
unsigned char Light;
float Output_Voltage;

bit Clear_Flag;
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

// 按键处理函数
void Key_Proc(void) {
  unsigned char i;

  if (Key_Slow_Down) // 按键减速（消抖）
    return;
  Key_Slow_Down = 1;

  Key_Val = Key_Read();                     // 获取被按下的按键的值
  Key_Down = Key_Val & (Key_Old ^ Key_Val); // 获取按键的下降沿
  Key_Up = ~Key_Val & (Key_Old ^ Key_Val);  // 获取按键的上升沿
  Key_Old = Key_Val;

  switch (Key_Down) {
  case 4:
    if (Seg_Mode == 0) {
      Mode ^= 1;
    }

    break;

  case 5:
    Seg_Mode ^= 1;

    break;
  }
}
void Seg_Proc(void) {
  unsigned char i;
  switch (Seg_Slow_Down) {
  case 200:
    Temperature = rd_temperature();
    Light = Ad_Read(0x01);
    break;
  }

  if (!(Seg_Slow_Down % 10)) {
    Seg_Slow_Down += 1; // 继续加1
    switch (Seg_Mode) {
    case 0: // 距离界面
      Seg_Point[6] = 0;
      switch (Mode) {
      case 0:
        Seg_Buf[0] = 1;
        Seg_Buf[1] = 10;
        Seg_Buf[2] = 10;
        Seg_Buf[3] = 10;
        Seg_Buf[4] = 10;
        Seg_Buf[5] = Temperature / 10;
        Seg_Buf[6] = (unsigned char)(Temperature) % 10;
        Seg_Point[6] = 1;
        Seg_Buf[7] = (unsigned int)(Temperature * 10) % 10;
        break;

      case 1:
        Seg_Point[6] = 0;
        Seg_Buf[0] = 2;
        Seg_Buf[1] = 10;
        Seg_Buf[2] = 10;
        Seg_Buf[3] = 10;
        Seg_Buf[4] = 10;
        Seg_Buf[5] = Light / 100 ? Light / 100 : 10;
        Seg_Buf[6] = Light / 10 ? Light / 10 % 10 : 10;
        Seg_Buf[7] = Light % 10;
        break;
      }

      break;
    case 1: // 参数界面
      Seg_Buf[0] = 18;
      Seg_Buf[1] = 10;
      Seg_Buf[2] = 10;
      Seg_Buf[3] = 10;
      Seg_Buf[4] = 10;
      Seg_Buf[5] = 10;
      Seg_Buf[6] = Output_Voltage;
      Seg_Point[6] = 1;
      Seg_Buf[7] = (unsigned char)(Output_Voltage * 10) % 10;
      break;
    }
  }
}

// LED显示函数及其他显示内容
void Led_Proc(void) {

  // if (!(Seg_Slow_Down % 20)) {
  //   Temperature = rd_temperature();
  //   Light = Ad_Read(0x01);
  // }

  if (Mode) {
    if (Light <= 10) {
      Output_Voltage = 1;
    } else if (Light >= 240) {
      Output_Voltage = 5;
    } else {
      Output_Voltage = Light * 4 / 230.0 + 1;
    }

  } else {
    if (Temperature <= 10) {
      Output_Voltage = 1;
    } else if (Temperature > 240) {
      Output_Voltage = 5;
    } else {
      Output_Voltage = Temperature * 4 / 30.0 + 1;
    }
  }

  Da_Write((unsigned char)(Output_Voltage * 51.0));

  // 根据要求显示指示灯
  ucLed[0] = (Mode == 0) ? 1 : 0;
  ucLed[1] = (Mode == 1) ? 1 : 0;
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
  if (++Timer_50Ms >= 50) {
    Timer_50Ms = 0;
    Led_Blink_Flag ^= 1;
  }
}

void main(void) {
  unsigned char i;

  System_Init(); // 关闭LED灯和蜂鸣器

  while (rd_temperature() == 85) {
    ;
  }

  Timer1Init(); // 定时器1初始化

  while (1) {

    Key_Proc(); // 按键处理函数
    Seg_Proc(); // 数码管处理函数
    Led_Proc(); // LED显示函数及温度采集
    // Uart_Proc();
  }
}
