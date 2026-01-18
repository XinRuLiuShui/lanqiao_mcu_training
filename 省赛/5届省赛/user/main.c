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

unsigned int Timer_500Ms; // 延时4ms变量

unsigned char Led_Blink_Flag; // 数码管闪烁标志位

//*******************************************

unsigned char Time_Ctrl[3] = {8, 30, 0}; // 实时时间控制

//*******************************************

unsigned char Seg_Mode = 0; // 0-时钟，湿度信息界面（自动工作状态） 1-湿度阈值参数设置 2-手动工作状态
//*******************************************
unsigned char Threshold_Ctrl = 50;  // 湿度阈值真正控制
unsigned char Threshold_Value = 50; // 湿度阈值暂存
unsigned char Beep_Enable;          // 蜂鸣器 0-关闭 1-开启
// unsigned char Auto_Irrigation_Enable; // 灌溉 0-关闭 1-开启
unsigned char Manual_Irrigation_Enable; // 手动工作状态下，灌溉使能标志位
unsigned char Humidity;                 // 储存湿度信息
unsigned char EEPROM_STORE[1];          // EEPROM储存数组

void Timer0Init(void) // 0.1毫秒@12.000MHz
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
    if (Seg_Mode == 1)
    {
      // 若在湿度阈值参数设置界面，阈值加1
      // 并保证参数合理
      Threshold_Value++;
      if (Threshold_Value >= 99)
      {
        Threshold_Value = 99;
      }
    }

    if (Seg_Mode == 2)
    {
      // 若在手动工作状态下，灌溉失能
      Manual_Irrigation_Enable = 0;
    }

    break;
  case 5: // 按键5被按下
    if (Seg_Mode == 1)
    {
      // 若在湿度阈值参数设置界面，阈值减1
      // 并保证参数合理
      Threshold_Value--;
      if (Threshold_Value == 255)
      {
        Threshold_Value = 0;
      }
    }

    if (Seg_Mode == 2)
    {
      // 若在手动工作状态下，灌溉使能
      Manual_Irrigation_Enable = 1;
    }
    break;
  case 6: // 按键6被按下
    if (Seg_Mode == 0)
    {
      // 若在自动工作状态下，按下按键6，切换到湿度阈值参数设置界面，并返回，防止错误
      Seg_Mode = 1;
      return;
    }
    if (Seg_Mode == 1)
    {
      // 若在湿度阈值参数设置界面下，按下按键6，切换回模式0，并保存阈值，保存到EEPROM
      Seg_Mode = 0;
      Threshold_Ctrl = Threshold_Value;
      // 保存阈值到eeprom
      EEPROM_STORE[0] = Threshold_Ctrl;
      EEPROM_Write(EEPROM_STORE, 0, 1);
    }

    if (Seg_Mode == 2)
    {
      // 若在手动工作状态下，按下按键6，蜂鸣器失能或使能（切换到手动工作状态下，蜂鸣器默认为使能状态）
      Beep_Enable ^= 1;
    }
    break;
  case 7:

    if (Seg_Mode == 0)
    {
      // 在自动工作状态下，按下按键7，切换到手动工作状态，并返回，防止错误
      Seg_Mode = 2;
      Beep_Enable = 1; // 在手动工作状态下默认打开蜂鸣器
      return;
    }
    if (Seg_Mode == 2)
    {
      // 在手动工作状态下，按下按键7，切换到自动工作状态，并返回，防止错误
      Seg_Mode = 0;
    }
    break;
  }
}
void Seg_Proc(void)
{
  unsigned char i;
  // switch (Seg_Slow_Down)
  // {
  // case 400:             // 计时为400ms时
  // Seg_Slow_Down += 1; // 继续加1
  // Humidity = (Ad_Read(0x03) / 51.0) * 19.5;
  Humidity = Ad_Read(0x03) / 2.56;
  // Humidity = Ad_Read(0x03) / 51.2;
  // Temperature = rd_temperature(); // 每400ms读一次温度值
  //   break;
  // }

  // Ad_Read(0x03)返回的范围为0-255
  // 因为湿度显示的范围为0-99，不能显示100，所以是除以2.56，
  // 若是0-100，则是除以2.55

  // 数码管显示数据30毫秒刷新一次
  if (!(Seg_Slow_Down % 30))
  {
    Seg_Slow_Down += 1; // 继续加1
    switch (Seg_Mode)
    {
    case 0:
      // 在自动工作状态下
      // 清空数码管
      for (i = 0; i < 8; i++)
      {
        Seg_Buf[i] = 10;
      }
      // 显示时钟，湿度信息
      Seg_Buf[0] = Time_Ctrl[0] / 10;
      Seg_Buf[1] = Time_Ctrl[0] % 10;
      Seg_Buf[2] = 11;
      Seg_Buf[3] = Time_Ctrl[1] / 10;
      Seg_Buf[4] = Time_Ctrl[1] % 10;
      Seg_Buf[5] = 10;
      Seg_Buf[6] = Humidity / 10;
      Seg_Buf[7] = Humidity % 10;
      break;
    case 1:
      // 显示湿度阈值
      Seg_Buf[0] = 11;
      Seg_Buf[1] = 11;
      Seg_Buf[2] = 10;
      Seg_Buf[3] = 10;
      Seg_Buf[4] = 10;
      Seg_Buf[5] = 10;
      Seg_Buf[6] = Threshold_Value / 10;
      Seg_Buf[7] = Threshold_Value % 10;
      break;
    case 2:
      // 在手动工作状态下，也显示实时时钟，湿度信息
      Seg_Buf[0] = Time_Ctrl[0] / 10;
      Seg_Buf[1] = Time_Ctrl[0] % 10;
      Seg_Buf[2] = 11;
      Seg_Buf[3] = Time_Ctrl[1] / 10;
      Seg_Buf[4] = Time_Ctrl[1] % 10;
      Seg_Buf[5] = 10;
      Seg_Buf[6] = Humidity / 10;
      Seg_Buf[7] = Humidity % 10;
      break;
    }
  }
}

// LED显示函数及其他显示内容
void Led_Proc(void)
{
  unsigned char i;

  if (Seg_Mode == 0)
  {
    // 若在自动工作状态下，且湿度低于阈值，打开继电器，并点亮led1指示
    if (Humidity < Threshold_Ctrl)
    {
      ucLed[0] = 1;
      Relay(1);
    }
    else
    {
      // 若湿度高于阈值，关闭继电器，并熄灭led1
      ucLed[0] = 0;
      Relay(0);
    }
  }
  else if (Seg_Mode == 2)
  {
    // 若在手动工作状态下，根据Manual_Irrigation_Enable标志位，打开继电器
    Relay(Manual_Irrigation_Enable);
  }

  if (Seg_Mode == 2)
  {
    if (Humidity < Threshold_Ctrl)
    {
      // 若在手动工作状态下，湿度低于阈值，且蜂鸣器使能状态下，蜂鸣器响
      if (Beep_Enable == 1)
      {
        Beep(1);
      }
      else
      {
        // 蜂鸣器失能状态下，蜂鸣器不响
        Beep(0);
      }
    }
    else
    {
      // 若湿度高于阈值，蜂鸣器不响
      Beep(0);
    }

    // 根据Manual_Irrigation_Enable标志位，使用led1指示
    if (Manual_Irrigation_Enable)
    {
      ucLed[1] = 1;
    }
    else
    {
      ucLed[1] = 0;
    }
  }
}

void main(void)
{
  unsigned char i;
  System_Init();      // 关闭LED灯和蜂鸣器
  Set_Rtc(Time_Ctrl); // 初始化时间
  // Timer0Init();  // 定时器0初始化
  Timer1Init(); // 定时器1初始化
  // 防止温度上电为85
  // while (rd_temperature() == 85)
  //   ;
  EEPROM_Read(EEPROM_STORE, 0, 1); // 读取EEPROM储存的阈值
  // 若是第一次上电，防止EEPROM读出的阈值不合理
  if (EEPROM_STORE[0] >= 0 && EEPROM_STORE[0] <= 99)
  {
    Threshold_Ctrl = EEPROM_STORE[0];
    Threshold_Value = EEPROM_STORE[0];
  }

  while (1)
  {
    Read_Rtc(Time_Ctrl); // 读取时间
    Key_Proc();          // 按键处理函数
    Seg_Proc();          // 数码管处理函数
    Led_Proc();          // LED显示函数及温度采集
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
  if (++Timer_500Ms >= 500)
  {
    Timer_500Ms = 0;
    Led_Blink_Flag ^= 1;
  }
}
