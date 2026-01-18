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

unsigned char Seg_Mode = 0; // 0-测距界面 1-参数界面
unsigned char Time_Ctrl[3] = {23, 9, 59};
unsigned char Time_Store[2];
unsigned char Input_Data[4] = {10, 10, 10, 10};
unsigned char Data_Index;
bit Input_Disabled_Flag;
unsigned int Data;
unsigned char Data_Hex[2];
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

  if (Seg_Mode == 1) {
    switch (Key_Down) {
    case 6:
    case 10:
    case 14:
    case 18:

      if (Input_Disabled_Flag == 0) {
        if (((Key_Down - 6) / 4) == 0 && Data_Index == 0) {
          return;
        }
        if (Data_Index < 4) {
          if (Data_Index == 0) {
            Time_Store[0] = Time_Ctrl[0];
            Time_Store[1] = Time_Ctrl[1];
            EEPROM_Write(&Time_Store[0], 0, 1);
            EEPROM_Write(&Time_Store[1], 1, 1);
          }

          Input_Data[Data_Index] = (Key_Down - 6) / 4;
          Data_Index++;
          if (Data_Index >= 4) {
            Input_Disabled_Flag = 1;
          }
        }
      }

      break;

    case 9:
    case 13:
    case 17:

      if (Input_Disabled_Flag == 0) {
        if (Data_Index < 4) {
          if (Data_Index == 0) {
            Time_Store[0] = Time_Ctrl[0];
            Time_Store[1] = Time_Ctrl[1];
            EEPROM_Write(&Time_Store[0], 0, 1);
            EEPROM_Write(&Time_Store[1], 1, 1);
          }
          Input_Data[Data_Index] = (Key_Down - 9) / 4 + 4;
          Data_Index++;
          if (Data_Index >= 4) {
            Input_Disabled_Flag = 1;
          }
        }
      }

      break;

    case 8:
    case 12:
    case 16:

      if (Input_Disabled_Flag == 0) {
        if (Data_Index < 4) {
          if (Data_Index == 0) {
            Time_Store[0] = Time_Ctrl[0];
            Time_Store[1] = Time_Ctrl[1];
            EEPROM_Write(&Time_Store[0], 0, 1);
            EEPROM_Write(&Time_Store[1], 1, 1);
          }
          Input_Data[Data_Index] = (Key_Down - 8) / 4 + 7;
          Data_Index++;
          if (Data_Index >= 4) {
            Input_Disabled_Flag = 1;
          }
        }
      }

      break;

    case 5:
      Input_Data[0] = Input_Data[1] = Input_Data[2] = Input_Data[3] = 10;
      Data_Index = 0;
      Input_Disabled_Flag = 0;
      break;
    }
  }

  if (Input_Disabled_Flag) {
    Data = Input_Data[3] * 1000 + Input_Data[2] * 100 + Input_Data[1] * 10 +
           Input_Data[0] * 1;
    Data_Hex[0] = (Data >> 8) & 0xff;
    Data_Hex[1] = (Data) & 0xff;
    EEPROM_Write(&Data_Hex[0], 2, 1);
    EEPROM_Write(&Data_Hex[1], 3, 1);
  }

  switch (Key_Down) { // 若有按键按下
  case 4:
    if (Seg_Mode == 1) {
      if (Input_Disabled_Flag == 0) {
        return;
      } else if (Input_Disabled_Flag == 1) {
        Seg_Mode++;
      }

    } else {
      Seg_Mode++;
      if (Seg_Mode >= 3) {
        Seg_Mode = 0;
      }
    }

    break;
  }
}
void Seg_Proc(void) {
  unsigned char i;
  unsigned int Value;
  if (!(Seg_Slow_Down % 10)) {
    Seg_Slow_Down += 1; // 继续加1
    switch (Seg_Mode) {
    case 0: // 距离界面
      Seg_Buf[0] = Time_Ctrl[0] / 10;
      Seg_Buf[1] = Time_Ctrl[0] % 10;
      Seg_Buf[2] = 11;
      Seg_Buf[3] = Time_Ctrl[1] / 10;
      Seg_Buf[4] = Time_Ctrl[1] % 10;

      Seg_Buf[5] = 11;
      Seg_Buf[6] = Time_Ctrl[2] / 10;
      Seg_Buf[7] = Time_Ctrl[2] % 10;
      break;
    case 1: // 参数界面
      Seg_Buf[0] = 12;
      Seg_Buf[1] = 10;
      Seg_Buf[2] = 10;
      Seg_Buf[3] = 10;
      if (Data_Index == 0) {
        Seg_Buf[4] = 10;
        Seg_Buf[5] = 10;
        Seg_Buf[6] = 10;
        Seg_Buf[7] = 10;
      }
      if (Data_Index == 1) {
        Seg_Buf[4] = 10;
        Seg_Buf[5] = 10;
        Seg_Buf[6] = 10;
        Seg_Buf[7] = Input_Data[0];
      }
      if (Data_Index == 2) {
        Seg_Buf[4] = 10;
        Seg_Buf[5] = 10;
        Seg_Buf[6] = Input_Data[0];
        Seg_Buf[7] = Input_Data[1];
      }
      if (Data_Index == 3) {
        Seg_Buf[4] = 10;
        Seg_Buf[5] = Input_Data[0];
        Seg_Buf[6] = Input_Data[1];
        Seg_Buf[7] = Input_Data[2];
      }
      if (Data_Index == 4) {
        Seg_Buf[4] = Input_Data[0];
        Seg_Buf[5] = Input_Data[1];
        Seg_Buf[6] = Input_Data[2];
        Seg_Buf[7] = Input_Data[3];
      }

      break;
    case 2:
      Seg_Buf[0] = 16;
      Seg_Buf[1] = 10;
      Seg_Buf[2] = 10;
      Seg_Buf[3] = Time_Store[0] / 10;
      Seg_Buf[4] = Time_Store[0] % 10;
      Seg_Buf[5] = 11;
      Seg_Buf[6] = Time_Store[1] / 10;
      Seg_Buf[7] = Time_Store[1] % 10;

      // Value = Data_Hex[0] << 8 | Data_Hex[1];
      // Seg_Buf[3] = Data_Hex[0] / 16;
      // Seg_Buf[4] = Data_Hex[0] % 16;
      // Seg_Buf[5] = 11;
      // Seg_Buf[6] = Data_Hex[1] / 16;
      // Seg_Buf[7] = Data_Hex[1] % 16;
      // Seg_Buf[3] = Value / 1000;
      // Seg_Buf[4] = Value / 100 % 10;
      // Seg_Buf[5] = Value / 10 % 10;
      // Seg_Buf[6] = Value % 10;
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
  // 防止温度上电为85
  // Timer0Init(); // 定时器0初始化
  Timer1Init(); // 定时器1初始化
  // UartInit();
  // Timer2Init();
  Set_Rtc(&Time_Ctrl);
  while (1) {
    Read_Rtc(&Time_Ctrl);
    Key_Proc(); // 按键处理函数
    Seg_Proc(); // 数码管处理函数
    Led_Proc(); // LED显示函数及温度采集
    // Uart_Proc();
  }
}
