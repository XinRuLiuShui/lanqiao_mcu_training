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

unsigned char Time_Ctrl[3] = {23, 59, 50}; // 实时时间控制

//*******************************************
unsigned char Time_Period_Ctrl = 1;  // 收集温度间隔真正控制
unsigned char Time_Period_Value = 1; // 收集温度间隔暂存

unsigned char Seg_Mode = 0;                    // 0-时间间隔参数设置 1-时钟界面 2-展示10个温度数值界面
unsigned char Time_Period[4] = {1, 5, 30, 60}; // 选择收集温度间隔的数组
unsigned char Temperatures[10];                // 用来储存收集的10个温度数值
unsigned char Temperature_Index = 0;           // 收集10个温度数值时的指针
unsigned char Got_10_Temperatures_Flag;        // 已经收集到10个温度数值的标志值
unsigned int Get_Temperature_Timer;            // 控制收集温度间隔的定时器
unsigned char Start_Get_Temperature_Flag;      // 开始收集温度数值的标志位
unsigned char Get_Temperature_Timer_Done;      // 一个间隔结束的标志位
unsigned char Start_Display_Index = 0;         // 在展示10个温度数值时的指针
unsigned char Period_Index = 0;                // 用来选择收集温度间隔的指针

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
    if (Seg_Mode == 0)
    {
      // 若在参数选择界面，选择参数指针加1
      // 并保证参数合理
      Period_Index++;
      if (Period_Index == 4)
      {
        Period_Index = 0;
      }
      Time_Period_Value = Time_Period[Period_Index];
    }
    break;
  case 5: // 按键5被按下
    if (Seg_Mode == 0)
    {
      // 当在参数选择界面，按下按键5，表示进入模式1
      // 将选择参数指针复位
      Period_Index = 0;
      // 将收集温度间隔暂存，赋给收集温度间隔真正控制
      Time_Period_Ctrl = Time_Period_Value;
      // 将Start_Get_Temperature_Flag置1，表示开始收集温度信息
      Start_Get_Temperature_Flag = 1;
      // 切换到模式1，进入实时时钟显示
      Seg_Mode = 1;
    }
    break;
  case 6: // 按键6被按下
    if (Seg_Mode == 2)
    {
      // 在模式2下（展示10个温度数值界面），按键6才有效
      // 将Got_10_Temperatures_Flag置0，停止led1闪烁
      Got_10_Temperatures_Flag = 0;
      // 展示10个温度数值的指针加1
      // 并保证数值合理
      Start_Display_Index++;
      if (Start_Display_Index >= 10)
      {
        Start_Display_Index = 9;
      }
    }
    break;
  case 7:
    // 在模式2下（展示10个温度数值界面），按键7才有效
    if (Seg_Mode == 2)
    {
      // 在模式2下按下按键7时，表示返回模式0
      // 此时返回模式0
      Seg_Mode = 0;
      // 并将展示指针复位
      Start_Display_Index = 0;
      // 间隔参数默认为1
      Time_Period_Value = 1;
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
    // Temperature = rd_temperature(); // 每400ms读一次温度值
    break;
  }

  // 数码管显示数据30毫秒刷新一次
  if (!(Seg_Slow_Down % 30))
  {
    Seg_Slow_Down += 1; // 继续加1
    switch (Seg_Mode)
    {
    case 0: // 收集温度间隔参数设置模式
      for (i = 0; i < 8; i++)
      {
        Seg_Buf[i] = 10;
      }
      // 显示温度间隔选项
      Seg_Buf[5] = 11;
      Seg_Buf[6] = Time_Period_Value / 10;
      Seg_Buf[7] = Time_Period_Value % 10;
      break;
    case 1:
      // 显示实时时钟
      Seg_Buf[0] = Time_Ctrl[0] / 10;
      Seg_Buf[1] = Time_Ctrl[0] % 10;
      Seg_Buf[2] = (Led_Blink_Flag) ? 11 : 10;
      Seg_Buf[3] = Time_Ctrl[1] / 10;
      Seg_Buf[4] = Time_Ctrl[1] % 10;
      Seg_Buf[5] = (Led_Blink_Flag) ? 11 : 10;
      Seg_Buf[6] = Time_Ctrl[2] / 10;
      Seg_Buf[7] = Time_Ctrl[2] % 10;
      break;
    case 2:
      // 显示10个收集的温度信息
      Seg_Buf[0] = 11;
      Seg_Buf[1] = Start_Display_Index / 10;
      Seg_Buf[2] = Start_Display_Index % 10;
      Seg_Buf[3] = 10;
      Seg_Buf[4] = 10;
      Seg_Buf[5] = 11;
      Seg_Buf[6] = (unsigned char)(Temperatures[Start_Display_Index]) / 10;
      Seg_Buf[7] = (unsigned char)(Temperatures[Start_Display_Index]) % 10;
      break;
    }
  }
}

// LED显示函数及其他显示内容
void Led_Proc(void)
{
  unsigned char i;
  // 当间隔时间到了，采集温度信息，以Get_Temperature_Timer_Done作为标志位
  if (Get_Temperature_Timer_Done == 1)
  {
    // 将Get_Temperature_Timer_Done置0
    Get_Temperature_Timer_Done = 0;
    Temperatures[Temperature_Index] = (unsigned char)(rd_temperature());
    Temperature_Index++;
    // 当Temperature_Index到达10时，说明已经收集到了10个温度信息，将Got_10_Temperatures_Flag置1
    if (Temperature_Index == 10)
    {
      Got_10_Temperatures_Flag = 1;
      // 将Start_Get_Temperature_Flag置0，停止收集温度信息
      Start_Get_Temperature_Flag = 0;
      // 将收集信息数组的指针复位
      Temperature_Index = 0;
      // 进入展示10个温度信息界面
      Seg_Mode = 2;
    }
  }
  // 当收集到了10个温度信息时，led1闪烁，否则熄灭
  if (Got_10_Temperatures_Flag)
  {
    ucLed[0] = (Led_Blink_Flag) ? 1 : 0;
  }
  else
  {
    ucLed[0] = 0;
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
  while (rd_temperature() == 85)
    ;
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

  // 当允许采集温度温度，且还没收集到10个温度信息时，控制收集温度间隔的定时器工作
  if (Start_Get_Temperature_Flag == 1 && Got_10_Temperatures_Flag == 0)
  {
    Get_Temperature_Timer++;
    if (Get_Temperature_Timer >= Time_Period_Ctrl * 1000)
    {
      // 当间隔时间到达时，Get_Temperature_Timer_Done置1，表明时间到了，可以采集温度信息了
      Get_Temperature_Timer = 0;
      Get_Temperature_Timer_Done = 1;
    }
  }
}
