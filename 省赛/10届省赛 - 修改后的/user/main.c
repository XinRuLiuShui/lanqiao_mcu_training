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

unsigned char Seg_Disp_Mode;  // 数码管显示模式 0-电压测量 1-频率测量

unsigned char Mode = 0;  // 0-默认输出2V 1-与VRB2一致

float DAC_value;  // 要输入的电压值
float DAC_read;   // 读取RB2的电压值

// led显示
unsigned char ucLed[8] = {0};  // 0为熄灭，1为点亮

// led和数码管控制位，默认为启用状态
unsigned char Led_ctrl = 0;
unsigned char Seg_ctrl = 0;

unsigned int Timer_1000Ms;  // 延时1S变量
unsigned int Timer_2Ms;     // 延时2ms变量
unsigned int freq;          // 读取到的频率值

// 定时器0初始化函数
void Timer0Init(void) {
  AUXR &= 0x7F;  // 定时器时钟12T模式
  TMOD &= 0xF0;  // 设置定时器模式
  TMOD |= 0x05;  // 设置为计数模式
  TL0 = 0;       // 设置定时初值
  TH0 = 0;       // 设置定时初值
  TF0 = 0;       // 清除TF0标志
  TR0 = 1;       // 定时器0开始计时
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
  if (Key_Slow_Down)  // 按键减速（消抖）
    return;
  Key_Slow_Down = 1;

  Key_Val = Key_Read();                      // 获取被按下的按键的值
  Key_Down = Key_Val & (Key_Old ^ Key_Val);  // 获取按键的下降沿
  Key_Up = ~Key_Val & (Key_Old ^ Key_Val);   // 获取按键的上升沿
  Key_Old = Key_Val;

  switch (Key_Down) {              // 若有按键按下
    case 4:                        // 按键4被按下
      if (++Seg_Disp_Mode == 2) {  // 电压检测，频率检测，界面循环
        Seg_Disp_Mode = 0;
      }
      break;
    case 5:               // 按键5被按下
      if (++Mode == 2) {  // 输出模式切换，循环切换
        Mode = 0;
      }
      break;
    case 6:                   // 按键6被按下
      if (++Led_ctrl == 2) {  // LED灯使能，熄灭，循环切换
        Led_ctrl = 0;
      }
      break;
    case 7:                   // 按键7被按下
      if (++Seg_ctrl == 2) {  // 数码管使能，熄灭，循环切换
        Seg_ctrl = 0;
      }
      break;
  }
}
void Seg_Proc(void) {
  unsigned char i;
  // switch (Seg_Slow_Down) {
  //   case 400:                           // 计时为400ms时
  //     Seg_Slow_Down += 1;               // 继续加1
  DAC_read = Ad_Read(0x03) / 51.0;  // 读取RB2电压值
  //     break;
  // }

  // 数码管显示数据30毫秒刷新一次
  if (!(Seg_Slow_Down % 30)) {
    Seg_Slow_Down += 1;   // 继续加1
    if (Seg_ctrl == 1) {  // 若数码管不被启用
      for (i = 0; i < 8; i++) {
        Seg_Buf[i] = 10;  // 清空Seg_Buf和Seg_Point
        Seg_Point[i] = 0;
      }
    } else {  // 否则输入检测到的内容
      switch (Seg_Disp_Mode) {
        case 0:  // 界面0显示DAC输出电压
          // 注意
          // unsigned char的数值范围为0-255 1个字节
          // unsigned int的数值范围为0-65535 2个字节
          Seg_Buf[0] = 18;
          Seg_Point[5] = 1;
          Seg_Buf[3] = 10;
          Seg_Buf[4] = 10;
          Seg_Buf[5] = (unsigned char)DAC_read;
          Seg_Buf[6] = (unsigned int)(DAC_read * 10) % 10;
          Seg_Buf[7] = (unsigned int)(DAC_read * 100) % 10;
          break;
        case 1:  // 界面1显示freq频率值
          Seg_Buf[0] = 14;
          Seg_Point[5] = 0;
          Seg_Buf[3] = freq / 10000 % 10;
          Seg_Buf[4] = freq / 1000 % 10;
          Seg_Buf[5] = freq / 100 % 10;
          Seg_Buf[6] = freq / 10 % 10;
          Seg_Buf[7] = freq % 10;

          // 高位若为0，则清空对应Seg_Buf
          if (Seg_Buf[3] == 0) {
            Seg_Buf[3] = 10;
          }
          if (Seg_Buf[3] == 10 && Seg_Buf[4] == 0) {
            Seg_Buf[4] = 10;
          }
          if (Seg_Buf[3] == 10 && Seg_Buf[4] == 10 && Seg_Buf[5] == 0) {
            Seg_Buf[5] = 10;
          }
          if (Seg_Buf[3] == 10 && Seg_Buf[4] == 10 && Seg_Buf[5] == 10 &&
              Seg_Buf[6] == 0) {
            Seg_Buf[6] = 10;
          }
          break;
      }
    }
  }
}

// LED显示函数及其他显示内容
void Led_Proc(void) {
  unsigned char i;
  if (Mode == 0) {
    DAC_value = 2.0;  // 0-默认输出2V
  }
  if (Mode == 1) {
    DAC_value = DAC_read;  // 1-与VRB2一致
  }

  // 尝试将Da_Write函数放在定时器1服务函数中，但是会导致温度的实时显示异常
  // 可能是因为DAC输出需要连续，而定时器1服务函数是每1ms进入1次
  Da_Write(DAC_value * 51);

  if (Led_ctrl != 0) {  // 若数码管不被启用
    for (i = 0; i < 8; i++) {
      ucLed[i] = 0;  // 清空ucLed
    }
  } else {  // 若数码管被启用
    // 根据各种模式控制led
    if (Seg_Disp_Mode == 0) {
      ucLed[0] = 1;
      ucLed[1] = 0;
    }

    if (Seg_Disp_Mode == 1) {
      ucLed[0] = 0;
      ucLed[1] = 1;
    }

    // 根据DAC_read的值启用led3
    if (DAC_read < 1.5) {
      ucLed[2] = 0;
    }
    if (DAC_read >= 1.5 && DAC_read < 2.5) {
      ucLed[2] = 1;
    }
    if (DAC_read >= 2.5 && DAC_read < 3.5) {
      ucLed[2] = 0;
    }
    if (DAC_read >= 3.5) {
      ucLed[2] = 1;
    }

    // 根据freq的值启用led4
    if (freq < 1000) {
      ucLed[3] = 0;
    }
    if (freq >= 1000 && freq < 5000) {
      ucLed[3] = 1;
    }
    if (freq >= 5000 && freq < 10000) {
      ucLed[3] = 0;
    }
    if (freq >= 10000) {
      ucLed[3] = 1;
    }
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

// 定时器1中断服务函数
void Timer1Server(void) interrupt 3 {
  if (++Key_Slow_Down == 10) {
    Key_Slow_Down = 0;
  }

  if (++Seg_Slow_Down == 500)
    Seg_Slow_Down = 0;

  if (++Timer_2Ms == 2) {
    Timer_2Ms = 0;
    if (++Seg_Pos == 8)
      Seg_Pos = 0;
    Seg_Disp(Seg_Pos, Seg_Buf[Seg_Pos], Seg_Point[Seg_Pos]);
    Led_Disp(Seg_Pos, ucLed[Seg_Pos]);
  }

  if (++Timer_1000Ms == 1000) {
    Timer_1000Ms = 0;
    freq = TH0 << 8 | TL0;
    TH0 = TL0 = 0;
  }
}
