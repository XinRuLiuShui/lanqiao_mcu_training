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

unsigned int Timer_50Ms; // 延时50ms变量

unsigned char Led_Blink_Flag; // 数码管闪烁标志位

unsigned char Time_Ctrl[3] = {23, 59, 50}; // 实时时间控制

unsigned char Seg_Mode = 0; // 0-温度信息界面 1-实时时钟显示 2-温度参数设置

float Temperature;                    // 储存温度采集值
unsigned char Temperature_Value = 23; // 温度信息暂存
unsigned char Temperature_Ctrl = 23;  // 温度信息控制
unsigned char Control_Mode;           // 0-湿度控制模式 1-时间控制模式
unsigned char Second_Display_Flag;    // 分，秒显示标志位
unsigned char xihe_Flag;              // 继电器吸合标志位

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
  { // 若有按键按下
  case 12:
    Seg_Mode++;
    // 若按键12被按下，三个界面切换，并保证界限合理
    if (Seg_Mode == 3)
    {
      Seg_Mode = 0;
    }
    // 若是从温度参数界面，切换到温度信息界面，将温度暂存值赋给真正温度控制值
    if (Seg_Mode == 0)
    {
      Temperature_Ctrl = Temperature_Value;
    }

    break;

  case 13: // 按键13被按下
           // 温度控制模式，时间控制模式切换，并保证界限合理
    Control_Mode++;
    if (Control_Mode == 2)
    {
      Control_Mode = 0;
    }

    // 若是从温度控制模式切换到时间控制模式，关闭继电器 （防止温度控制模式中在继电器吸合时，切换到时间控制模式时继电器仍然保持吸合）
    if (Control_Mode == 1)
    {
      Relay(0);
      xihe_Flag = 0;
    }
    break;
  case 16: // 按键16被按下
    if (Seg_Mode == 2)
    {
      // 在温度参数界面设置模式下，参数暂存加1，并保证界限合理
      Temperature_Value++;
      if (Temperature_Value == 100)
      {
        Temperature_Value = 99;
      }
    }

    break;
  case 17: // 按键17被按下
    if (Seg_Mode == 2)
    {
      // 在温度参数界面设置模式下，参数暂减加1，并保证界限合理
      Temperature_Value--;
      if (Temperature_Value == 9)
      {
        Temperature_Value = 10;
      }
    }

    // 若是在模式1（实时时钟）显示模式下，17按键被按下，分，秒显示标志位置1
    if (Seg_Mode == 1)
    {
      Second_Display_Flag = 1;
    }
    break;
  }
  switch (Key_Up)
  {
  case 17:
    if (Seg_Mode == 1)
    {
      ////若是在模式1（实时时钟）显示模式下，17按键被松开，分，秒显示标志位置0
      Second_Display_Flag = 0;
    }
    break;
  }
}
void Seg_Proc(void)
{
  unsigned char i;
  switch (Seg_Slow_Down)
  {
  case 400:                         // 计时为400ms时
    Seg_Slow_Down += 1;             // 继续加1
    Temperature = rd_temperature(); // 每400ms读一次温度值
    break;
  }

  if (!(Seg_Slow_Down % 30))
  {
    Seg_Slow_Down += 1; // 继续加1
    switch (Seg_Mode)
    {
      // 实时温度信息显示
    case 0:
      Seg_Buf[0] = 18;
      Seg_Buf[1] = 1;
      Seg_Buf[2] = 10;
      Seg_Buf[3] = 10;
      Seg_Buf[4] = 10;
      Seg_Buf[5] = (unsigned char)(Temperature) / 10;
      Seg_Buf[6] = (unsigned char)(Temperature) % 10;
      Seg_Point[6] = 1;
      Seg_Buf[7] = (unsigned int)(Temperature * 10) % 10;
      break;
    case 1:
      // 实时时钟显示
      Seg_Point[6] = 0;
      Seg_Buf[0] = 18;
      Seg_Buf[1] = 2;
      Seg_Buf[2] = 10;
      Seg_Buf[3] = Time_Ctrl[0] / 10;
      Seg_Buf[4] = Time_Ctrl[0] % 10;
      Seg_Buf[5] = 11;
      Seg_Buf[6] = Time_Ctrl[1] / 10;
      Seg_Buf[7] = Time_Ctrl[1] % 10;
      // 若分，秒标志位为1，显示分，秒信息
      if (Second_Display_Flag)
      {
        Seg_Buf[3] = 10;
        Seg_Buf[4] = 10;
        Seg_Buf[6] = 10;
        Seg_Buf[7] = 10;
        Seg_Buf[3] = Time_Ctrl[1] / 10;
        Seg_Buf[4] = Time_Ctrl[1] % 10;

        Seg_Buf[6] = Time_Ctrl[2] / 10;
        Seg_Buf[7] = Time_Ctrl[2] % 10;
      }
      break;
    case 2:
      // 温度参数显示
      Seg_Buf[0] = 18;
      Seg_Buf[1] = 3;
      Seg_Buf[2] = 10;
      Seg_Buf[3] = 10;
      Seg_Buf[4] = 10;
      Seg_Buf[5] = 10;
      Seg_Buf[6] = Temperature_Value / 10;
      Seg_Buf[7] = Temperature_Value % 10;
      break;
    }
  }
}

// LED显示函数及其他显示内容
void Led_Proc(void)
{
  unsigned char i;

  if (Control_Mode == 0)
  {
    // 若在温度控制模式下，温度大于温度控制值，打开继电器
    if (Temperature > Temperature_Ctrl)
    {
      Relay(1);
      xihe_Flag = 1;
    }
    // 否则关闭继电器
    else
    {
      Relay(0);
      xihe_Flag = 0;
    }
  }
  // 若不是温度控制模式，而是时间控制模式
  else if (Control_Mode == 1)
  {
    // 若到了整点，打开继电器
    if (Time_Ctrl[1] == 0 && Time_Ctrl[2] == 0)
    {

      Relay(1);
      xihe_Flag = 1;
    }
    // 到了整点之后，让继电器吸合5秒后释放
    else if (Time_Ctrl[1] == 0 && Time_Ctrl[2] == 5)
    {
      Relay(0);
      xihe_Flag = 0;
    }
  }
  // 整点时，led1点亮5秒
  if (Time_Ctrl[1] == 0 && Time_Ctrl[2] == 0)
  {

    ucLed[0] = 1;
  }
  else if (Time_Ctrl[1] == 0 && Time_Ctrl[2] == 5)
  {
    ucLed[0] = 0;
  }

  // 温度控制模式时，led1点亮
  if (Control_Mode)
  {
    ucLed[1] = 0;
  }
  else
  {
    ucLed[1] = 1;
  }
  // 若继电器处于吸合状态（L10点亮），指示灯L3以0.1秒为间隔切换亮灭状态，否则指示灯L3熄灭
  if (xihe_Flag)
  {
    ucLed[2] = Led_Blink_Flag ? 1 : 0;
  }
  else
  {
    ucLed[2] = 0;
  }
}

void main(void)
{
  unsigned char i;
  System_Init();      // 关闭LED灯和蜂鸣器
  Set_Rtc(Time_Ctrl); // 初始化时间
  // Timer0Init();  // 定时器0初始化

  while (rd_temperature() == 85)
    ;
  Temperature = rd_temperature();
  Timer1Init(); // 定时器1初始化

  /*若要防止温度上电为85，
  while (rd_temperature() == 85);
  死等语句一定要在定时器初始化之前，然后先读取一下温度信息，否则数码管显示会有异常
  */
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

  // 以100ms的间隔闪烁
  if (xihe_Flag)
  {
    if (++Timer_50Ms >= 50)
    {
      Timer_50Ms = 0;
      Led_Blink_Flag ^= 1;
    }
  }
  else
  {
    Timer_50Ms = 0;
    Led_Blink_Flag = 0;
  }
}
