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

unsigned char Seg_Mode = 0; // 0-测距界面 1-参数界面 2-记录界面
unsigned char Mode;         // 0-按键模式 1-旋钮模式
float Voltage;

unsigned char Up_Limited_Value = 60;
unsigned char Up_Limited_Ctrl = 60;
unsigned char Down_Limited_Value = 10;
unsigned char Down_Limited_Ctrl = 10;
unsigned char Distance;
bit Alarm_Flag;
bit Alarm_Flag_Old;
unsigned char Alarm_Time;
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
    if (++Seg_Mode == 3) {
      Seg_Mode = 0;
    }
    if (Seg_Mode == 2) {
      Up_Limited_Ctrl = Up_Limited_Value;
      Down_Limited_Ctrl = Down_Limited_Value;
    }
    break;

  case 5:
    if (Seg_Mode == 1) {
      Mode ^= 1;
    }
  case 9: // 上限调整
    if (Seg_Mode == 1) {
      switch (Mode) {
      case 0:
        Up_Limited_Value += 10;
        if (Up_Limited_Value == 100) {
          Up_Limited_Value = 50;
        }

        break;

      case 1: // 旋钮模式
        if (Voltage >= 0 && Voltage < 1) {
          Up_Limited_Value = 50;
        } else if (Voltage >= 1 && Voltage < 2) {
          Up_Limited_Value = 60;
        } else if (Voltage >= 2 && Voltage < 3) {
          Up_Limited_Value = 70;
        } else if (Voltage >= 3 && Voltage < 4) {
          Up_Limited_Value = 80;
        } else if (Voltage >= 4 && Voltage <= 5) {
          Up_Limited_Value = 90;
        }
        break;
      }
    }

    break;

  case 8: // 下限调整
    if (Seg_Mode == 1) {
      switch (Mode) {
      case 0:
        Down_Limited_Value += 10;
        if (Down_Limited_Value == 50) {
          Down_Limited_Value = 0;
        }

        break;

      case 1: // 旋钮模式
        if (Voltage >= 0 && Voltage < 1) {
          Down_Limited_Value = 0;
        } else if (Voltage >= 1 && Voltage < 2) {
          Down_Limited_Value = 10;
        } else if (Voltage >= 2 && Voltage < 3) {
          Down_Limited_Value = 20;
        } else if (Voltage >= 3 && Voltage < 4) {
          Down_Limited_Value = 30;
        } else if (Voltage >= 4 && Voltage <= 5) {
          Down_Limited_Value = 40;
        }
        break;
      }
    }

    break;
  }
}
void Seg_Proc(void) {
  unsigned char i;
  switch (Seg_Slow_Down) {
  case 200:
    // Temperature = rd_temperature();
    //  Light = Ad_Read(0x01);
    Voltage = Ad_Read(0x03) / 51.0;
    Distance = Ut_Wave_Data();
    Alarm_Flag_Old = Alarm_Flag;
    if (Distance >= Down_Limited_Ctrl && Distance <= Up_Limited_Ctrl) {
      Alarm_Flag = 0;
    } else {
      Alarm_Flag = 1;
    }
    if (Alarm_Flag == 1 && Alarm_Flag_Old == 0) {
      Alarm_Time++;
      if (Alarm_Time >= 10) {
        Alarm_Time = 11;
      }
    }

    break;
  }

  if (!(Seg_Slow_Down % 10)) {
    Seg_Slow_Down += 1; // 继续加1
    switch (Seg_Mode) {
    case 0: // 距离界面
      Seg_Buf[0] = 17;
      Seg_Buf[1] = 10;
      Seg_Buf[2] = 10;
      Seg_Buf[3] = 10;
      Seg_Buf[4] = 10;
      Seg_Buf[5] = Distance / 100 ? Distance / 100 : 10;
      Seg_Buf[6] = Distance / 10 ? Distance / 10 % 10 : 10;
      Seg_Buf[7] = Distance % 10;
      break;

    case 1:
      Seg_Buf[0] = 15;
      Seg_Buf[1] = Mode + 1;
      Seg_Buf[2] = 10;
      Seg_Buf[3] = Down_Limited_Value / 10;
      Seg_Buf[4] = Down_Limited_Value % 10;
      Seg_Buf[5] = 11;
      Seg_Buf[6] = Up_Limited_Value / 10;
      Seg_Buf[7] = Up_Limited_Value % 10;
      break;

    case 2: // 参数界面
      Seg_Buf[0] = 16;
      Seg_Buf[1] = 10;
      Seg_Buf[2] = 10;
      Seg_Buf[3] = 10;
      Seg_Buf[4] = 10;
      Seg_Buf[5] = 10;
      Seg_Buf[6] = 10;
      Seg_Buf[7] = Alarm_Time;
      break;
    }
  }
}

// LED显示函数及其他显示内容
void Led_Proc(void) {

  // 根据要求显示指示灯
  ucLed[0] = (Seg_Mode == 0) ? 1 : 0;
  ucLed[1] = (Seg_Mode == 1) ? 1 : 0;
  ucLed[2] = (Seg_Mode == 2) ? 1 : 0;

  if (Distance >= Down_Limited_Ctrl && Distance <= Up_Limited_Ctrl) {
    ucLed[7] = 1;
  } else {
    ucLed[7] = Led_Blink_Flag ? 1 : 0;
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
  if (++Timer_50Ms >= 50) {
    Timer_50Ms = 0;
    Led_Blink_Flag ^= 1;
  }
}

void main(void) {
  unsigned char i;
  System_Init(); // 关闭LED灯和蜂鸣器
  Timer1Init();  // 定时器1初始化
  while (1) {
    Key_Proc(); // 按键处理函数
    Seg_Proc(); // 数码管处理函数
    Led_Proc(); // LED显示函数及温度采集
  }
}
