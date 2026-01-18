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

unsigned int Seg_Slow_Down;  // 数码管显示减速变量
unsigned char Seg_Pos;       // 数码管显示位选变量
unsigned char Seg_Buf[8] = {10, 10, 10, 10,
                            10, 10, 10, 10};  // 数码管显示数值数组
unsigned char Seg_Point[8] = {0, 0, 0, 0,
                              0, 0, 0, 0};  // 数码管显示是否加小数点数组

unsigned char Seg_Disp_Mode;  // 数码管显示模式 0-数据显示 1-参数设置

// led显示
unsigned char ucLed[8] = {0};  // 0为熄灭，1为点亮

unsigned int Timer_300Ms;  // 延时3ms变量
unsigned int Timer_200Ms;  // 延时2ms变量

unsigned char Led_Blink_Flag;  // 数码管闪烁标志位

unsigned char Led_Floating_Flag = 0;  // led 0-停止流转 1-开始流转
unsigned char Seg_Set_Mode;           // 0-全灭 1-模式设置 2-间隔设置

unsigned char Floating_Mode_Ctrl = 1;     // Led流转模式
unsigned int Floating_Period_Ctrl = 400;  // Led流转间隔

unsigned char Floating_Mode_Value = 1;     // Led流转模式
unsigned int Floating_Period_Value = 400;  // Led流转间隔

unsigned char Time_Done;             // Led定时器，时间到了的标志位
unsigned int Floating_Period_Timer;  // Led延时的定时器

unsigned char Led_Grade = 1;  // Led亮度等级
unsigned char Led_Ctrl_Seg;  // 非设置界面下，设置亮度时，使数码管亮的标志位

unsigned char Led_Enable;

unsigned char Led_Level;
unsigned char count = 0;
unsigned char P0s_125us;

void Timer0Init(void)  // 0.1毫秒@12.000MHz
{
  AUXR &= 0x7F;  // 定时器时钟12T模式
  TMOD &= 0xF0;  // 设置定时器模式
  TL0 = 0x83;    // 设置定时初值
  TH0 = 0xFF;    // 设置定时初值
  TF0 = 0;       // 清除TF0标志
  TR0 = 1;       // 定时器0开始计时
  ET0 = 1;
  EA = 1;
}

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
  unsigned char i;
  if (Key_Slow_Down)  // 按键减速（消抖）
    return;
  Key_Slow_Down = 1;

  Key_Val = Key_Read();                      // 获取被按下的按键的值
  Key_Down = Key_Val & (Key_Old ^ Key_Val);  // 获取按键的下降沿
  Key_Up = ~Key_Val & (Key_Old ^ Key_Val);   // 获取按键的上升沿
  Key_Old = Key_Val;

  switch (Key_Down) {  // 若有按键按下
    case 4:            // 按键4被按下
      if (Seg_Set_Mode == 0) {
        Led_Ctrl_Seg = 1;
        // Led_Grade++;
        // if (Led_Grade == 5) {
        //   Led_Grade = 1;
        // }
        // Led_Floating_Flag = 1;
      }

      if (Seg_Set_Mode == 1) {
        Floating_Mode_Value--;
        if (Floating_Mode_Value == 0) {
          Floating_Mode_Value = 1;
        }
      }

      if (Seg_Set_Mode == 2) {
        Floating_Period_Value -= 100;
        if (Floating_Period_Value <= 300) {
          Floating_Period_Value = 400;
        }
      }
      break;
    case 5:  // 按键5被按下

      if (Seg_Set_Mode == 1) {
        Floating_Mode_Value++;
        if (Floating_Mode_Value == 5) {
          Floating_Mode_Value = 4;
        }
      }

      if (Seg_Set_Mode == 2) {
        Floating_Period_Value += 100;
        if (Floating_Period_Value >= 1300) {
          Floating_Period_Value = 1200;
        }
      }
      break;
    case 6:                       // 按键6被按下
      if (++Seg_Set_Mode == 3) {  // 温度显示，参数设置，界面循环
        Seg_Set_Mode = 0;
      }
      if (Seg_Set_Mode == 0) {
        Floating_Mode_Ctrl = Floating_Mode_Value;
        Floating_Period_Ctrl = Floating_Period_Value;
        // Led_Floating_Flag=1;
        for (i = 0; i < 8; i++) {
          ucLed[i] = 0;
        }
      }

      break;
    case 7:  // 按键7被按下
      if (++Led_Floating_Flag == 2) {
        Led_Floating_Flag = 0;
      }
      break;
  }

  switch (Key_Up) {
    case 4:
      Led_Ctrl_Seg = 0;
      break;
  }
}
void Seg_Proc(void) {
  unsigned char i;
  switch (Seg_Slow_Down) {
    case 400:              // 计时为400ms时
      Seg_Slow_Down += 1;  // 继续加1
      break;
  }

  // 数码管显示数据30毫秒刷新一次
  if (!(Seg_Slow_Down % 30)) {
    Seg_Slow_Down += 1;  // 继续加1
    switch (Seg_Set_Mode) {
      case 0:  // 界面0显示温度信息
        // 注意
        // unsigned char的数值范围为0-255 1个字节
        // unsigned int的数值范围为0-65535 2个字节
        if (Led_Ctrl_Seg == 1) {
          for (i = 0; i < 8; i++) {
            Seg_Buf[i] = 10;
          }
          Seg_Buf[6] = 11;
          Seg_Buf[7] = Led_Grade;
        } else {
          for (i = 0; i < 8; i++) {
            Seg_Buf[i] = 10;
          }
        }
        break;
      case 1:  // 界面1显示参数值
        Seg_Buf[0] = 11;
        Seg_Buf[1] = Floating_Mode_Value;
        Seg_Buf[2] = 11;
        Seg_Buf[4] = Floating_Period_Value / 1000;
        if (Seg_Buf[4] == 0) {
          Seg_Buf[4] = 10;
        }
        Seg_Buf[5] = Floating_Period_Value / 100 % 10;
        Seg_Buf[6] = Floating_Period_Value / 10 % 10;
        Seg_Buf[7] = Floating_Period_Value % 10;
        Seg_Buf[1] = (Led_Blink_Flag == 0) ? Floating_Mode_Value : 10;
        break;
      case 2:  // 界面1显示参数值
        Seg_Buf[0] = 11;
        Seg_Buf[1] = Floating_Mode_Value;
        Seg_Buf[2] = 11;
        Seg_Buf[4] = Floating_Period_Value / 1000;
        Seg_Buf[5] = Floating_Period_Value / 100 % 10;
        Seg_Buf[6] = Floating_Period_Value / 10 % 10;
        Seg_Buf[7] = Floating_Period_Value % 10;

        Seg_Buf[4] = (Led_Blink_Flag == 0) ? Floating_Period_Value / 1000 : 10;
        if (Seg_Buf[4] == 0) {
          Seg_Buf[4] = 10;
        }
        Seg_Buf[5] =
            (Led_Blink_Flag == 0) ? Floating_Period_Value / 100 % 10 : 10;
        Seg_Buf[6] =
            (Led_Blink_Flag == 0) ? Floating_Period_Value / 10 % 10 : 10;
        Seg_Buf[7] = (Led_Blink_Flag == 0) ? Floating_Period_Value % 10 : 10;
        break;
    }
  }
}

// void delay(void) {
//   while (Time_Done == 0)
//     ;
//   Time_Done = 0;
// }
// LED显示函数及其他显示内容
void Led_Proc(void) {
  // 根据要求，控制LED灯的亮与暗
  // 以及DAC的输出
  unsigned char i;
  unsigned char i1;
  unsigned char i2;
  unsigned char i3;
  unsigned char i4;
  // if (Seg_Set_Mode == 1) {
  //   Led_Floating_Flag = 0;
  // }
  // if (Seg_Set_Mode == 2) {
  //   Led_Floating_Flag = 0;
  // }
  Led_Level = Ad_Read(0x03) / 51;
  if (Led_Floating_Flag == 1) {
    if (Floating_Mode_Ctrl == 1) {
      ucLed[i1] = 1;
      if (Time_Done == 1) {
        Time_Done = 0;
        ucLed[i1] = 0;
        if (++i1 == 8) {
          i1 = 0;
        }
      }
    }
    if (Floating_Mode_Ctrl == 2) {
      // for (i = 0; i < 8; i++) {
      //   ucLed[7 - i] = 1;
      //   delay();
      //   ucLed[7 - i] = 0;
      // }
      ucLed[7 - i2] = 1;
      if (Time_Done == 1) {
        Time_Done = 0;
        ucLed[7 - i2] = 0;
        i2++;
        if (i2 == 8) {
          i2 = 0;
        }
      }
    }
    if (Floating_Mode_Ctrl == 3) {
      // for (i = 0; i < 8; i++) {
      //   ucLed[i] = 1;
      //   ucLed[7 - i] = 1;
      //   delay();
      //   ucLed[7 - i] = 0;
      //   ucLed[i] = 0;
      // }
      ucLed[i3] = 1;
      ucLed[7 - i3] = 1;
      if (Time_Done == 1) {
        Time_Done = 0;
        ucLed[i3] = 0;
        ucLed[7 - i3] = 0;
        i3++;
        if (i3 == 4) {
          i3 = 0;
        }
      }
    }
    if (Floating_Mode_Ctrl == 4) {
      // for (i = 3; i >= 0; i--) {
      //   ucLed[i] = 1;
      //   ucLed[7 - i] = 1;
      //   delay();
      //   ucLed[7 - i] = 0;
      //   ucLed[i] = 0;
      // }

      ucLed[i4] = 1;
      ucLed[7 - i4] = 1;
      if (Time_Done == 1) {
        Time_Done = 0;
        ucLed[i4] = 0;
        ucLed[7 - i4] = 0;
        i4--;
        if (i4 == 255) {
          i4 = 3;
        }
      }
    }
  } else {
    for (i = 0; i < 8; i++) {
      ucLed[i] = 0;
    }
    // i1 = 0;
    // i2 = 0;
    // i3 = 0;
    // i4 = 3;
  }
  if (Led_Level < 1.25) {
    Led_Grade = 1;
  }
  if (Led_Level >= 1.25 && Led_Level < 2.5) {
    Led_Grade = 2;
  }
  if (Led_Level >= 2.5 && Led_Level < 3.75) {
    Led_Grade = 3;
  }
  if (Led_Level >= 3.75) {
    Led_Grade = 4;
  }
}

void main(void) {
  System_Init();  // 关闭LED灯和蜂鸣器
  Timer0Init();
  Timer1Init();  // 定时器1初始化
  while (1) {
    Key_Proc();  // 按键处理函数
    Seg_Proc();  // 数码管处理函数
    Led_Proc();  // LED显示函数及DAC输出
  }
}

void Timer0Server() interrupt 1 {
  if (++P0s_125us == 8) {
    P0s_125us = 0;
  }
  if (count <= ((Led_Grade - 1) * 4)) {
    Led_Disp(P0s_125us, ucLed[P0s_125us]);
  } else {
    Led_Disp(P0s_125us, 0);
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
  // Led_Disp(Seg_Pos, ucLed[Seg_Pos]);

  // 选择的参数以300ms的间隔闪烁
  if (++Timer_300Ms >= 300) {
    Timer_300Ms = 0;
    Led_Blink_Flag ^= 1;
  }

  if (++Floating_Period_Timer >= Floating_Period_Ctrl) {
    Floating_Period_Timer = 0;
    Time_Done = 1;
  }
  if (++count == 13) {
    count = 0;
  }
}
