#include "Init.h"
#include "Key.h"
#include "Led.h"
#include "Seg.h"
#include "Uart.h"
#include "ds1302.h"
#include "iic.h"
#include "intrins.h"
#include "onewire.h"
#include <STC15F2K60S2.h>
#include <stdio.h>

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

unsigned int Timer_500Ms;   // 延时500ms变量
unsigned int Timer_1000Ms;  // 延时500ms变量
unsigned char Timer_100Ms;  // 延时100ms变量
unsigned char Timer1_100Ms; // 延时100ms变量
unsigned int Frequency;
unsigned int Frequency_Old;
unsigned int Frequency_Max;
unsigned char Frequency_Max_Time[3];

unsigned char Seg_Blink_Flag; // 数码管闪烁标志位

unsigned char Time_Ctrl[3] = {8, 30, 0}; // 实时时间控制

unsigned char Seg_Mode =
    0; // 0-频率界面 1-参数界面（超限参数 校准值） 2-时间界面 3-回显界面
unsigned char Seg_Mode_1; // 0-超限参数设置界面 1-校准值参数设置界面
unsigned char Seg_Mode_2; // 0-最大频率回显界面 1-最大频率发生时间回显界面

unsigned char chao_xian_Value = 2;
unsigned char chao_xian_Ctrl = 2;

signed char jiao_zhun_Value;
signed char jiao_zhun_Ctrl;

bit Frequency_Error_Flag;
bit Frequency_High_Flag;
bit Led1_Blink_Flag;
bit Led2_Blink_Flag;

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

  switch (Key_Down) { // 若有按键按下
  case 4:             // 按键4被按下
    Seg_Mode++;
    if (Seg_Mode == 4) {
      Seg_Mode = 0;
    }
    if (Seg_Mode == 1) {
      Seg_Mode_1 = 0;
    }
    if (Seg_Mode == 3) {
      Seg_Mode_2 = 0;
    }
    if (Seg_Mode == 2) {
      chao_xian_Ctrl = chao_xian_Value;
      jiao_zhun_Ctrl = jiao_zhun_Value;
    }
    break;
  case 5: // 按键5被按下
    if (Seg_Mode == 1) {
      Seg_Mode_1++;
      if (Seg_Mode_1 == 2) {
        Seg_Mode_1 = 0;
      }
      if (Seg_Mode_1 == 1) {
        chao_xian_Ctrl = chao_xian_Value;
      }
    }
    if (Seg_Mode == 3) {
      Seg_Mode_2++;
      if (Seg_Mode_2 == 2) {
        Seg_Mode_2 = 0;
      }
    }
    break;
  case 8: // 按键6被按下
    if (Seg_Mode == 1) {
      if (Seg_Mode_1 == 0) {
        chao_xian_Value++;
        if (chao_xian_Value >= 10) {
          chao_xian_Value = 9;
        }
      }
      if (Seg_Mode_1 == 1) {
        jiao_zhun_Value++;
        if (jiao_zhun_Value >= 10) {
          jiao_zhun_Value = 9;
        }
      }
    }
    break;
  case 9:
    if (Seg_Mode == 1) {
      if (Seg_Mode_1 == 0) {
        chao_xian_Value--;
        if (chao_xian_Value == 1) {
          chao_xian_Value = 2;
        }
      }
      if (Seg_Mode_1 == 1) {
        jiao_zhun_Value--;
        if (jiao_zhun_Value <= -10) {
          jiao_zhun_Value = -9;
        }
      }
    }
    break;
  }
}
void Seg_Proc(void) {
  unsigned char i;
  switch (Seg_Slow_Down) {
  case 400:             // 计时为400ms时
    Seg_Slow_Down += 1; // 继续加1
    // Temperature = rd_temperature(); // 每400ms读一次温度值
    break;
  }

  if (!(Seg_Slow_Down % 30)) {
    Seg_Slow_Down += 1; // 继续加1
    switch (Seg_Mode) {
    case 0:
      Seg_Buf[0] = 14; // F
      Seg_Buf[1] = 10; //
      Seg_Buf[2] = 10;
      if (Frequency_Error_Flag == 0) {
        Seg_Buf[3] = (Frequency / 10000) ? Frequency / 10000 : 10;
        Seg_Buf[4] = (Frequency / 1000) ? Frequency / 1000 % 10 : 10;
        Seg_Buf[5] = (Frequency / 100) ? Frequency / 100 % 10 : 10;
        Seg_Buf[6] = (Frequency / 10) ? Frequency / 10 % 10 : 10;
        Seg_Buf[7] = Frequency % 10;
      }
      if (Frequency_Error_Flag == 1) {
        Seg_Buf[3] = 10;
        Seg_Buf[4] = 10;
        Seg_Buf[5] = 10;
        Seg_Buf[6] = 19;
        Seg_Buf[7] = 19;
      }

      break;
    case 1:
      if (Seg_Mode_1 == 0) {
        Seg_Buf[0] = 15; // P
        Seg_Buf[1] = 1;
        Seg_Buf[2] = 10;
        Seg_Buf[3] = 10;
        Seg_Buf[4] = chao_xian_Value;
        Seg_Buf[5] = 0;
        Seg_Buf[6] = 0;
        Seg_Buf[7] = 0;
      }
      if (Seg_Mode_1 == 1) {
        Seg_Buf[0] = 15; // P
        Seg_Buf[1] = 2;
        Seg_Buf[2] = 10;
        Seg_Buf[3] = 10;

        if (jiao_zhun_Value >= 0) {
          Seg_Buf[4] = 10;
          Seg_Buf[5] = jiao_zhun_Value ? jiao_zhun_Value : 10;
          Seg_Buf[6] = jiao_zhun_Value ? 0 : 10;
          Seg_Buf[7] = 0;
        }
        if (jiao_zhun_Value < 0) {
          unsigned char Value = -jiao_zhun_Value;
          Seg_Buf[4] = 11;
          Seg_Buf[5] = Value;
          Seg_Buf[6] = 0;
          Seg_Buf[7] = 0;
        }
      }

      break;
    case 2:
      Seg_Buf[0] = Time_Ctrl[0] / 10;
      Seg_Buf[1] = Time_Ctrl[0] % 10;
      Seg_Buf[2] = 11;
      Seg_Buf[3] = Time_Ctrl[1] / 10;
      Seg_Buf[4] = Time_Ctrl[1] % 10;
      Seg_Buf[5] = 11;
      Seg_Buf[6] = Time_Ctrl[2] / 10;
      Seg_Buf[7] = Time_Ctrl[2] % 10;
      break;
    case 3:

      if (Seg_Mode_2 == 0) {
        Seg_Buf[0] = 13; // H
        Seg_Buf[1] = 14; // F
        Seg_Buf[2] = 10;

        Seg_Buf[3] = (Frequency_Max / 10000) ? Frequency_Max / 10000 : 10;
        Seg_Buf[4] = (Frequency_Max / 1000) ? Frequency_Max / 1000 % 10 : 10;
        Seg_Buf[5] = (Frequency_Max / 100) ? Frequency_Max / 100 % 10 : 10;
        Seg_Buf[6] = (Frequency_Max / 10) ? Frequency_Max / 10 % 10 : 10;
        Seg_Buf[7] = Frequency_Max % 10;
      }
      if (Seg_Mode_2 == 1) {
        Seg_Buf[0] = 13; // H
        Seg_Buf[1] = 17; // R

        Seg_Buf[2] = Frequency_Max_Time[0] / 10;
        Seg_Buf[3] = Frequency_Max_Time[0] % 10;
        Seg_Buf[4] = Frequency_Max_Time[1] / 10;
        Seg_Buf[5] = Frequency_Max_Time[1] % 10;
        Seg_Buf[6] = Frequency_Max_Time[2] / 10;
        Seg_Buf[7] = Frequency_Max_Time[2] % 10;
      }
      break;
    }
  }
}

// LED显示函数及其他显示内容
void Led_Proc(void) {
  unsigned char i;
  if (Frequency > (chao_xian_Ctrl * 1000)) {
    Frequency_High_Flag = 1;
  } else {
    Frequency_High_Flag = 0;
  }
  ucLed[0] = Led1_Blink_Flag ? 1 : 0;
  if (Frequency_Error_Flag == 0) {
    ucLed[1] = Led2_Blink_Flag ? 1 : 0;
  } else if (Frequency_Error_Flag == 1) {
    ucLed[1] = Frequency_Error_Flag ? 1 : 0;
  }
}

void main(void) {
  unsigned char i;
  System_Init();      // 关闭LED灯和蜂鸣器
  Set_Rtc(Time_Ctrl); // 初始化时间
                      // 防止温度上电为85
                      // while (rd_temperature() == 85)
                      //   ;
  Timer0Init();       // 定时器0初始化
  Timer1Init();       // 定时器1初始化
  while (1) {
    Read_Rtc(Time_Ctrl); // 读取时间
    Key_Proc();          // 按键处理函数
    Seg_Proc();          // 数码管处理函数
    Led_Proc();          // LED显示函数及温度采集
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
  if (++Timer_500Ms >= 500) {
    Timer_500Ms = 0;
    Seg_Blink_Flag ^= 1;
  }

  if (++Timer_1000Ms >= 1000) {
    Frequency_Old = Frequency;
    Timer_1000Ms = 0;
    TR0 = 0;

    Frequency = TH0 << 8 | TL0;
    if (jiao_zhun_Ctrl < 0) {
      unsigned char Value = -jiao_zhun_Ctrl;
      if (Frequency < Value * 100) {
        Frequency_Error_Flag = 1;
        Frequency = Frequency_Old;
        TH0 = TL0 = 0;
        TR0 = 1;
        return;
      } else {
        Frequency_Error_Flag = 0;
      }
    } else {
      Frequency_Error_Flag = 0;
    }
    Frequency += jiao_zhun_Ctrl * 100;

    TH0 = TL0 = 0;
    TR0 = 1;
    if (Frequency > Frequency_Max) {
      Frequency_Max = Frequency;
      Frequency_Max_Time[0] = Time_Ctrl[0];
      Frequency_Max_Time[1] = Time_Ctrl[1];
      Frequency_Max_Time[2] = Time_Ctrl[2];
    }
  }

  if (Seg_Mode == 0) {
    Timer_100Ms++;
    if (Timer_100Ms >= 100) {
      Timer_100Ms = 0;
      Led1_Blink_Flag ^= 1;
    }
  } else {
    Timer_100Ms = 0;
    Led1_Blink_Flag = 0;
  }

  if (Frequency_High_Flag == 1) {
    Timer1_100Ms++;
    if (Timer1_100Ms >= 100) {
      Timer1_100Ms = 0;
      Led2_Blink_Flag ^= 1;
    }
  } else {
    Timer1_100Ms = 0;
    Led2_Blink_Flag = 0;
  }
}
