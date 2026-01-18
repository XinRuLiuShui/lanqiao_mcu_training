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

// unsigned int Timer_500Ms; // 延时4ms变量

// unsigned char Led_Blink_Flag; // 数码管闪烁标志位

// unsigned char Time_Ctrl[3] = {8, 30, 0}; // 实时时间控制

unsigned char Seg_Mode = 0; // 0-温度信息界面 1-校准值设置界面 2-温度参数设置界面

float Temperature;                  // 温度采集值
signed char Calibration_Value = 0;  // 校准值暂存
signed char Calibration_Ctrl = 0;   // 校准值控制
signed char Temperature_Value = 26; // 温度参数暂存
signed char Temperature_Ctrl = 26;  // 温度参数控制
unsigned char Trigger_Ctrl;         // 触发方式，0-上触发 1-下触发
void Timer0Init(void)               // 0.1毫秒@12.000MHz
{
  AUXR &= 0x7F; // 定时器时钟12T模式
  TMOD &= 0xF0; // 设置定时器模式
  TL0 = 0x83;   // 设置定时初值
  TH0 = 0xFF;   // 设置定时初值
  TF0 = 0;      // 清除TF0标志
  TR0 = 1;      // 定时器0开始计时
  ET0 = 1;
  EA = 1;
}

// 定时器1初始化函数
// 1ms
void Timer1Init(void)
{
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
void Key_Proc(void)
{
  unsigned char i;

  if (Key_Slow_Down) // 按键减速（消抖）
    return;
  Key_Slow_Down = 1;

  Key_Val = Key_Read();                     // 获取被按下的按键的值
  Key_Down = Key_Val & (Key_Old ^ Key_Val); // 获取按键的下降沿
  Key_Up = ~Key_Val & (Key_Old ^ Key_Val);  // 获取按键的上升沿
  Key_Old = Key_Val;

  switch (Key_Down)
  {       // 若有按键按下
  case 4: // 按键4被按下
          // 温度信息界面，校准值设置界面，温度参数设置界面，三个界面循环，并保证界限合理
    Seg_Mode++;
    if (Seg_Mode == 3)
    {
      Seg_Mode = 0;
    }
    // 当从校准值设置界面，跳转到温度参数设置界面时，将校准暂存值，赋给校准真正控制值
    if (Seg_Mode == 2)
    {
      Calibration_Ctrl = Calibration_Value;
    }
    // 当从温度参数设置界面，跳转到温度信息界面时，将温度参数暂存值，赋给温度真正控制值
    if (Seg_Mode == 0)
    {
      Temperature_Ctrl = Temperature_Value;
    }
    break;
  case 5: // 按键5被按下
          // 上触发，下触发切换（默认为上触发）
    Trigger_Ctrl ^= 1;
    break;
  case 8: // 按键8被按下
          // 当在校准值设置界面时，校准暂存值减1，并保证界限符合要求
    if (Seg_Mode == 1)
    {
      Calibration_Value--;
      if (Calibration_Value == -100)
      {
        Calibration_Value = -99;
      }
    }
    // 当在温度参数设置界面时，温度参数暂存值减1,并保证界限符合要求
    if (Seg_Mode == 2)
    {
      Temperature_Value--;
      if (Temperature_Value == -100)
      {
        Temperature_Value = -99;
      }
    }
    break;
  case 9:
    // 当在校准值设置界面时，校准暂存值加1，并保证界限符合要求
    if (Seg_Mode == 1)
    {
      Calibration_Value++;
      if (Calibration_Value == 100)
      {
        Calibration_Value = 99;
      }
    }
    // 当在温度参数设置界面时，温度参数暂存值加1,并保证界限符合要求
    if (Seg_Mode == 2)
    {
      Temperature_Value++;
      if (Temperature_Value == 100)
      {
        Temperature_Value = 99;
      }
    }
    break;
  }
}
void Seg_Proc(void)
{
  unsigned char i;
  switch (Seg_Slow_Down)
  {
  case 400:             // 计时为400ms时
    Seg_Slow_Down += 1; // 继续加1
    // 读取温度并加上校准值
    Temperature = rd_temperature() + Calibration_Ctrl; // 每400ms读一次温度值
    break;
  }

  if (!(Seg_Slow_Down % 30))
  {
    Seg_Slow_Down += 1; // 继续加1
    switch (Seg_Mode)
    {
      // 温度信息界面
    case 0:
      // Temperature += Calibration_Ctrl;
      /*尝试加校准值加在这里，但是会导致数码管异常
      还是在读取温度值的时候，加上校准值比较好*/

      /*此处有个漏洞，温度值有可能是负值，
      而且没有考虑高位为0时，高位要熄灭的情况*/
      Seg_Buf[0] = 12; // C
      Seg_Buf[5] = (unsigned char)Temperature / 10;
      Seg_Buf[6] = (unsigned char)Temperature % 10;
      Seg_Point[6] = 1; // 个数小数点
      Seg_Buf[7] = (unsigned int)(Temperature * 10) % 10;
      break;
      // 校准值设置界面
    case 1:
      Seg_Point[6] = 0; // 清除个数小数点
      Seg_Buf[0] = 16;  // U
      // 当校准值为负数时
      if (Calibration_Value < 0)
      {
        unsigned char store = -Calibration_Value;          // 取正值
        Seg_Buf[5] = (store / 10) ? 11 : 10;               // 若十位不为0，倒数第三个数码管显示负号，否则熄灭
        Seg_Buf[6] = (Seg_Buf[5] == 10) ? 11 : store / 10; // 若倒数第三个数码管熄灭了，倒数第二个数码管显示负号，否则显示十位
        Seg_Buf[7] = store % 10;                           // 显示个数
      }
      else
      {
        // 为正数
        Seg_Buf[5] = 10;                                                    // 将倒数第三个数码管清除
        Seg_Buf[6] = (Calibration_Value / 10) ? Calibration_Ctrl / 10 : 10; // 若十位不为0，显示十位，否则熄灭
        Seg_Buf[7] = Calibration_Value % 10;                                // 显示个位
      }
      break;
      // 温度参数设置界面
    case 2:
      Seg_Buf[0] = 13; // H
      // 若温度参数暂存为负数
      if (Temperature_Value < 0)
      {
        unsigned char store = -Temperature_Value;          // 取正值
        Seg_Buf[5] = (store / 10) ? 11 : 10;               // 若十位不为0，倒数第三个数码管显示负号，否则熄灭
        Seg_Buf[6] = (Seg_Buf[5] == 10) ? 11 : store / 10; // 若倒数第三个数码管熄灭了，倒数第二个数码管显示负号，否则显示十位
        Seg_Buf[7] = store % 10;                           // 显示个位
      }
      else
      {
        // 为正数
        Seg_Buf[5] = 10;                                                     // 将倒数第三个数码管清除
        Seg_Buf[6] = (Temperature_Value / 10) ? Temperature_Value / 10 : 10; // 若十位不为0，显示十位，否则熄灭
        Seg_Buf[7] = Temperature_Value % 10;                                 // 显示个位
      }
      break;
    }
  }
}

// LED显示函数及其他显示内容
void Led_Proc(void)
{
  unsigned char i;
  // 根据要求显示led灯
  ucLed[0] = (Seg_Mode == 0) ? 1 : 0;
  ucLed[1] = (Seg_Mode == 1) ? 1 : 0;
  ucLed[2] = (Seg_Mode == 2) ? 1 : 0;
  ucLed[3] = (Trigger_Ctrl == 0) ? 1 : 0;
  ucLed[4] = (Trigger_Ctrl == 1) ? 1 : 0;

  if (Trigger_Ctrl)
  {
    ucLed[7] = (Temperature < Temperature_Ctrl) ? 1 : 0;
  }
  else
  {
    ucLed[7] = (Temperature > Temperature_Ctrl) ? 1 : 0;
  }
}

void main(void)
{
  // unsigned char i;
  System_Init(); // 关闭LED灯和蜂鸣器
  // Set_Rtc(Time_Ctrl); // 初始化时间
  // Timer0Init();  // 定时器0初始化

  // 防止温度上电为85
  while (rd_temperature() == 85)
    ;
  Temperature = rd_temperature() + Calibration_Ctrl;
  Timer1Init(); // 定时器1初始化
  while (1)
  {
    // Read_Rtc(Time_Ctrl); // 读取时间
    Key_Proc(); // 按键处理函数
    Seg_Proc(); // 数码管处理函数
    Led_Proc(); // LED显示函数及温度采集
  }
}

// 定时器1中断服务函数
void Timer1Server(void) interrupt 3
{
  if (++Key_Slow_Down == 10)
  {
    Key_Slow_Down = 0;
  }

  if (++Seg_Slow_Down == 500)
    Seg_Slow_Down = 0;

  if (++Seg_Pos == 8)
    Seg_Pos = 0;

  Seg_Disp(Seg_Pos, Seg_Buf[Seg_Pos], Seg_Point[Seg_Pos]);
  Led_Disp(Seg_Pos, ucLed[Seg_Pos]);

  // 以500ms的间隔闪烁
  // if (++Timer_500Ms >= 500)
  // {
  //   Timer_500Ms = 0;
  //   Led_Blink_Flag ^= 1;
  // }
}
