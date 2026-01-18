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

unsigned int Timer_400Ms;  // 延时4ms变量

unsigned char Led_Blink_Flag;  // 数码管闪烁标志位

unsigned char Led_Floating_Flag = 0;  // led 0-停止流转 1-开始流转
unsigned char Seg_Set_Mode;           // 0-全灭 1-模式设置 2-间隔设置

unsigned char Floating_Mode_Ctrl;   // Led流转模式控制
unsigned char Floating_Mode_Value;  // Led流转模式暂存

unsigned int Floating_Period_Ctrl[4];   // Led流转间隔控制
unsigned int Floating_Period_Value[4];  // Led流转间隔暂存

unsigned char eeprom_store_period[4];  // eeprom存储数组

unsigned char Time_Done;             // Led定时器，时间到了的标志位
unsigned int Floating_Period_Timer;  // Led延时的定时器

unsigned char Led_Ctrl_Seg;  // 非设置界面下，设置亮度时，使数码管亮的标志位

unsigned char Led_Grade = 1;  // Led亮度等级
unsigned char Led_Level;      // 读取rb2电压值
// pwm输入有关变量
unsigned char count = 0;
unsigned char P0s_125us;

// 刚开始尝试将以下两个变量，放进led处理函数中，但是发生异常
// 不知道是不是在处理函数中定义了太多局部变量
// 将以下两个变量定义为全局变量，可以正常运行
unsigned char i3 = 0;  // led模式3，控制变量
unsigned char i4 = 3;  // led模式4，控制变量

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
// 125us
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
        Led_Ctrl_Seg =
            1;  // 将该标志位置1，在数码管处理函数中判断该位，可以显示亮度等级，在检测到该按键被释放时，将该标志位置0
      }

      // 若是在设置流转模式的模式下，模式减1，同时保证数字逻辑正确
      if (Seg_Set_Mode == 1) {
        Floating_Mode_Value--;
        if (Floating_Mode_Value == 255) {
          Floating_Mode_Value = 0;
        }
      }
      // 若是在设置流转间隔的模式下，模式减100，同时保证数字逻辑正确
      if (Seg_Set_Mode == 2) {
        Floating_Period_Value[Floating_Mode_Value] -= 100;
        if (Floating_Period_Value[Floating_Mode_Value] <= 300) {
          Floating_Period_Value[Floating_Mode_Value] = 400;
        }
      }
      break;
    case 5:  // 按键5被按下
      // 若是在设置流转模式的模式下，模式加1，同时保证数字逻辑正确
      if (Seg_Set_Mode == 1) {
        Floating_Mode_Value++;
        if (Floating_Mode_Value == 4) {
          Floating_Mode_Value = 3;
        }
      }
      // 若是在设置流转间隔的模式下，模式加100，同时保证数字逻辑正确
      if (Seg_Set_Mode == 2) {
        Floating_Period_Value[Floating_Mode_Value] += 100;
        if (Floating_Period_Value[Floating_Mode_Value] >= 1300) {
          Floating_Period_Value[Floating_Mode_Value] = 1200;
        }
      }
      break;
    case 6:  // 按键6被按下
      if (++Seg_Set_Mode ==
          3) {  // 数码管失能，流转模式设置，流转间隔设置，界面循环
        Seg_Set_Mode = 0;
      }
      // 若是从流转间隔设置跳转到数码管失能界面，保存设置好的参数，并保存到eeprom
      if (Seg_Set_Mode == 0) {
        Floating_Mode_Ctrl = Floating_Mode_Value;
        Floating_Period_Ctrl[Floating_Mode_Value] =
            Floating_Period_Value[Floating_Mode_Value];
        for (i = 0; i < 8; i++) {
          ucLed[i] = 0;
        }
        for (i = 0; i < 4; i++) {
          eeprom_store_period[i] = Floating_Period_Ctrl[i] / 100;
        }
        EEPROM_Write(eeprom_store_period, 0, 4);
      }
      break;
    case 7:  // 按键7被按下
             // led使能位
      if (++Led_Floating_Flag == 2) {
        Led_Floating_Flag = 0;
      }
      break;
  }

  switch (Key_Up) {
    // 检测到按键4被释放时，将标志位置0，停止显示亮度等级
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
      case 0:  // 界面0 数码管失能模式，只能按下按键4，才会显示亮度等级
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
      case 1:
        // 若是选择了流转模式设置，显示并闪烁
        Seg_Buf[0] = 11;
        // Seg_Buf[1] = (Floating_Mode_Value + 1);
        Seg_Buf[2] = 11;
        Seg_Buf[4] = Floating_Period_Value[Floating_Mode_Value] / 1000;
        if (Seg_Buf[4] == 0) {
          Seg_Buf[4] = 10;
        }
        Seg_Buf[5] = Floating_Period_Value[Floating_Mode_Value] / 100 % 10;
        Seg_Buf[6] = Floating_Period_Value[Floating_Mode_Value] / 10 % 10;
        Seg_Buf[7] = Floating_Period_Value[Floating_Mode_Value] % 10;
        Seg_Buf[1] = (Led_Blink_Flag == 0) ? (Floating_Mode_Value + 1) : 10;
        break;
      case 2:
        ////若是选择了流转模式设置，显示并闪烁
        Seg_Buf[0] = 11;
        Seg_Buf[1] = Floating_Mode_Value + 1;
        Seg_Buf[2] = 11;
        if ((Floating_Period_Value[Floating_Mode_Value] / 1000) == 0) {
          Seg_Buf[4] = 10;
        } else {
          Seg_Buf[4] = Floating_Period_Value[Floating_Mode_Value] / 1000;
        }

        // Seg_Buf[5] = Floating_Period_Value[Floating_Mode_Value] / 100 % 10;
        // Seg_Buf[6] = Floating_Period_Value[Floating_Mode_Value] / 10 % 10;
        // Seg_Buf[7] = Floating_Period_Value[Floating_Mode_Value] % 10;

        if (Seg_Buf[4] != 10) {
          Seg_Buf[4] = (Led_Blink_Flag == 0)
                           ? Floating_Period_Value[Floating_Mode_Value] / 1000
                           : 10;
        }

        Seg_Buf[5] = (Led_Blink_Flag == 0)
                         ? Floating_Period_Value[Floating_Mode_Value] / 100 % 10
                         : 10;
        Seg_Buf[6] = (Led_Blink_Flag == 0)
                         ? Floating_Period_Value[Floating_Mode_Value] / 10 % 10
                         : 10;
        Seg_Buf[7] = (Led_Blink_Flag == 0)
                         ? Floating_Period_Value[Floating_Mode_Value] % 10
                         : 10;
        break;
    }
  }
}

// LED显示函数及其他显示内容
void Led_Proc(void) {
  unsigned char i;
  unsigned char i1;
  unsigned char i2;

  Led_Level = Ad_Read(0x03) / 51;  // 读取rb2电压值，根据大小，改变led亮度
  if (Led_Floating_Flag == 1) {  // 当led使能时，才会开始流转
    // 流转模式1
    if (Floating_Mode_Ctrl == 0) {
      ucLed[i1] = 1;
      if (Time_Done == 1) {
        Time_Done = 0;
        ucLed[i1] = 0;
        if (++i1 == 8) {
          i1 = 0;
        }
      }
    }
    // 流转模式2
    if (Floating_Mode_Ctrl == 1) {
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
    // 流转模式3
    if (Floating_Mode_Ctrl == 2) {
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
    // 流转模式4
    if (Floating_Mode_Ctrl == 3) {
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
    // 当led失能时，熄灭所有led
  } else {
    for (i = 0; i < 8; i++) {
      ucLed[i] = 0;
    }
  }
  // 读取到的电压值范围为0-5V
  // 将电压值平分为4个等级，4个等级对应4个亮度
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
  unsigned char i;
  System_Init();  // 关闭LED灯和蜂鸣器
  // 读取eeprom存储的数值
  EEPROM_Read(eeprom_store_period, 0, 4);
  for (i = 0; i < 4; i++) {
    // 检查从 EEPROM 中读取的值是否在 [4, 12] 范围内，若不是，默认为4
    if (eeprom_store_period[i] < 4 || eeprom_store_period[i] > 12) {
      eeprom_store_period[i] = 4;  // 默认值
    }
  }
  // eeprom存储的数值,赋给控制，和暂存数组
  for (i = 0; i < 4; i++) {
    Floating_Period_Ctrl[i] = eeprom_store_period[i] * 100;
    Floating_Period_Value[i] = eeprom_store_period[i] * 100;
  }
  Timer0Init();  // 定时器0初始化
  Timer1Init();  // 定时器1初始化
  while (1) {
    Key_Proc();  // 按键处理函数
    Seg_Proc();  // 数码管处理函数
    Led_Proc();  // LED显示函数及DAC输出
  }
}

void Timer0Server() interrupt 1 {
  // PWM控制LED亮度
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

  // 选择的参数以400ms的间隔闪烁
  if (++Timer_400Ms >= 400) {
    Timer_400Ms = 0;
    Led_Blink_Flag ^= 1;
  }

  // led流转间隔定时
  if (++Floating_Period_Timer >= Floating_Period_Ctrl[Floating_Mode_Ctrl]) {
    Floating_Period_Timer = 0;
    Time_Done = 1;
  }
  if (++count == 13) {
    count = 0;
  }
}
