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
unsigned char Key_Flag;                            // 按键9计时标志位
unsigned int Key_Time;                             // 按键9按下的时间

unsigned int Seg_Slow_Down;  // 数码管显示减速变量
unsigned char Seg_Pos;       // 数码管显示位选变量
unsigned char Seg_Buf[8] = {10, 10, 10, 10,
                            10, 10, 10, 10};  // 数码管显示数值数组
unsigned char Seg_Point[8] = {0, 0, 0, 0,
                              0, 0, 0, 0};  // 数码管显示是否加小数点数组
unsigned char Seg_Disp_Mode;  // 数码管显示模式 0-显示时间 1-回显模式
                              // 2-温度参数设置模式 3-触发模式
unsigned char Seg_Disp_Mode_Old;  // 保存触发前的显示模式

// 湿度
unsigned int Freq;
unsigned int Count_Freq;
unsigned int Average_Humidity_Num;  // 保存采集湿度的次数

// 时间
unsigned char ucRtc[3] = {16, 29, 30};  // 设置时间初始值
unsigned char Timer_Val[3];             // 保存触发时的时间

// 温度
float temperature;                     // 保存读取的温度值
unsigned char Temperature_Val = 30;    // 保存设置的温度参数
unsigned char Temperature_Ctrl;        // 真正温度参数控制值
unsigned int Average_Temperature_Num;  // 保存采集温度的次数

// 延时变量
unsigned int Timer_2000Ms;  // 延时2S变量
unsigned int Timer_1000Ms;  // 延时1S变量
unsigned int Uart_3000Ms;   // 延时3S变量
unsigned char Timer_200Ms;

unsigned char Val_Index;  // 在1回显模式中的界面指针

// 光照强度
unsigned char Vollage_Val;  // 保存读取的光照强度
bit Vollage_Flag;           // 光照强度等级标志 1-亮 0-暗

// 温湿度平均值与最大值
float Val_Average[2];      // 保存温湿度平均值数组
unsigned char Val_Max[2];  // 保存温湿度最大值数组

unsigned char Message_Num;  // 触发的次数
bit Message_Flag = 1;  // 允许采集标志位，1为允许采集，0为不允许采集
unsigned char Message[2];      // 保存触发时的温湿度信息
unsigned char Message_Old[2];  // 保存上一次触发时的温湿度信息

unsigned char str[5];  // 串口发送数组

// led显示
unsigned char ucLed[8] = {0};
bit Led_Star_Flag;
void Timer0Init(void) {
  // AUXR &= 0X7F;
  // TMOD &= 0XF0;
  // TMOD |= 0x05;
  // TL0 = 0;
  // TH0 = 0;
  // TF0 = 0;
  // TR0 = 1;

  AUXR &= 0X7F;
  TMOD &= 0XF0;
  TMOD |= 0x05;
  TL0 = 0;
  TH0 = 0xff;
  TF0 = 0xff;
  ET0 = 1;
  EA = 1;
  TR0 = 1;
}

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

void Key_Proc(void) {
  if (Key_Slow_Down)  // 按键减速（消抖）
    return;
  Key_Slow_Down = 1;

  Key_Val = Key_Read();                      // 获取被按下的按键的值
  Key_Down = Key_Val & (Key_Old ^ Key_Val);  // 获取按键的下降沿
  Key_Up = ~Key_Val & (Key_Old ^ Key_Val);   // 获取按键的上升沿
  Key_Old = Key_Val;

  if (Key_Down == 9) {  // 按键9需要实现长按功能，故定义Key_Flag变量定时
    Key_Flag = 1;  // 若按键9被按下，开始计时
  }
  if (Key_Up == 9) {  // 按键9被松开，根据按下的时间判断长按或短按
    if (Timer_2000Ms < 2000) {   // 若为短按
      if (Seg_Disp_Mode == 2) {  // 若处于模式2
        if (--Temperature_Val == 255) {  // 温度值减1，若减至255（溢出）时，置0
          Temperature_Val = 0;
        }
      }
    } else  // 若为长按
      Message_Num = 0;
    Timer_2000Ms = Key_Val = 0;  // 计时时间和获取按键的值置0
  }

  switch (Key_Down *
          Message_Flag) {  // 若有按键按下，且当前允许采集按键数值时，按键有效
    case 4:                        // 按键4被按下
      if (++Seg_Disp_Mode == 3) {  // 界面循环
        Seg_Disp_Mode = 0;
      }
      if (Seg_Disp_Mode == 1) {  // 切换到界面1时，显示指针置0
        Val_Index = 0;
      }
      if (Seg_Disp_Mode == 0) {  // 切换到界面0时，温度参数赋给真正温度参数
        Temperature_Ctrl = Temperature_Val;
      }

      break;
    case 5:                      // 按键5被按下
      if (Seg_Disp_Mode == 1) {  // 若当前为模式1，在三个显示界面中循环切换
        if (++Val_Index == 3) {
          Val_Index = 0;
        }
      }
      break;
    case 8:  // 按键8被按下
      if (Seg_Disp_Mode == 2) {
        // 若处于模式2，温度参数加1，加至100置为99
        if (++Temperature_Val == 100) {
          Temperature_Val = 99;
        }
      }
      break;
  }
}
void Seg_Proc(void) {
  unsigned char i;
  switch (Seg_Slow_Down) {  // 用定时器来显示不同的内容
    case 200:               // 计时为200ms时
      Seg_Slow_Down += 1;   // 为了计时精确，进入语句时，仍然加1
      Read_Rtc(ucRtc);      // 读取当前时间
      if (Message_Flag == 0) {  // 若当前不允许采集
        if ((ucRtc[2] % 10) == ((Timer_Val[2] + 3) % 10)) {  // 若经过了3秒
          Seg_Disp_Mode =
              Seg_Disp_Mode_Old;  // 返回因光照强度低进入不允许采集模式前的显示模式
          Message_Flag = 1;  // 设置为允许采集
        }
      }
      break;
    case 400:                          // 计时为400ms时
      Seg_Slow_Down += 1;              // 继续加1
      temperature = rd_temperature();  // 读取温度值
      break;
    case 300:                       // 计时为300ms时
      Seg_Slow_Down += 1;           // 继续加1
      Vollage_Val = Ad_Read(0x01);  // 读取光照值
      if (Vollage_Val > 100) {      // 若读取光照值大于100
        Vollage_Flag = 1;           // 光照强度标志位置1
      }  // 若读取光照值小于100，且之前光照强度标志位与允许采集标志位为1，将光照强度标志位置为0（防止误入）
      else if (Vollage_Flag == 1 && Message_Flag == 1) {
        Message_Flag = 0;
        Read_Rtc(Timer_Val);                // 储存触发时的时间点
        Seg_Disp_Mode_Old = Seg_Disp_Mode;  // 储存触发时的显示模式
        Seg_Disp_Mode = 3;                  // 将显示模式置为触发模式
        Message_Num++;                      // 触发次数加1
        Message_Old[0] = Message[0];  // 将上一次触发时采集的信息保存
        Message[0] = temperature;  // 将这一次触发时采集的信息保存
        // 计算平均温度
        Val_Average[0] =
            ((Val_Average[0] * Average_Temperature_Num + Message[0]) /
             (float)(Average_Temperature_Num + 1));
        Average_Temperature_Num++;

        // 若频率数值处于正常数时
        if (Freq >= 200 && Freq <= 2000) {
          Message_Old[1] = Message[1];  // 将上一次触发时采集的信息保存
          // 将这一次触发时采集的信息保存
          Message[1] = (unsigned char)(10 + (Freq - 200) * (80.0 / 1800.0));
          // 计算平均湿度
          Val_Average[1] =
              ((Val_Average[1] * Average_Humidity_Num + Message[1]) /
               (float)(Average_Humidity_Num + 1));
          Average_Humidity_Num++;
        } else  // 若频率数值不是处于正常数时，置0
          Message[1] = 0;

        // 保存最大值
        for (i = 0; i < 2; i++) {
          if (Message[i] > Val_Max[i]) {
            Val_Max[i] = Message[i];
          }
        }
      }
      break;
  }

  // 数码管显示数据30毫秒刷新一次
  if (!(Seg_Slow_Down % 30)) {
    Seg_Slow_Down += 1;  // 继续加1
    switch (Seg_Disp_Mode) {
      // 处于模式0时，显示时间
      case 0:
        Seg_Point[6] = 0;
        Seg_Buf[0] = ucRtc[0] / 10;
        Seg_Buf[1] = ucRtc[0] % 10;
        Seg_Buf[2] = 11;  //-
        Seg_Buf[3] = ucRtc[1] / 10;
        Seg_Buf[4] = ucRtc[1] % 10;
        Seg_Buf[5] = 11;  //-
        Seg_Buf[6] = ucRtc[2] / 10;
        Seg_Buf[7] = ucRtc[2] % 10;
        break;
      // 处于模式1时
      case 1:
        // 因为温度与湿度显示时的样式基本一致，可用数组与指针实现
        // Val_Index为0时，温度，为1时，湿度
        Seg_Buf[0] = 12 + Val_Index;
        if (Val_Index < 2) {
          Seg_Point[6] = 1;
          Seg_Buf[1] = 10;
          Seg_Buf[2] = Val_Max[Val_Index] / 10;
          Seg_Buf[3] = Val_Max[Val_Index] % 10;
          Seg_Buf[4] = 11;
          Seg_Buf[5] = (unsigned char)Val_Average[Val_Index] / 10;
          Seg_Buf[6] = (unsigned char)Val_Average[Val_Index] % 10;
          Seg_Buf[7] = (unsigned int)(Val_Average[Val_Index] * 10) % 10;
        }
        // Val_Index为2时，显示触发信息
        else {
          Seg_Point[6] = 0;
          Seg_Buf[1] = Message_Num / 10;
          Seg_Buf[2] = Message_Num % 10;
          Seg_Buf[3] = Timer_Val[0] / 10;
          Seg_Buf[4] = Timer_Val[0] % 10;
          Seg_Buf[5] = 11;
          Seg_Buf[6] = Timer_Val[1] / 10;
          Seg_Buf[7] = Timer_Val[1] % 10;
        }
        // 触发次数为0时
        if (Message_Num == 0) {
          Seg_Point[6] = 0;
          for (i = 2 + (Val_Index == 2); i < 8; i++) {
            Seg_Buf[i] = 10;
          }
        }
        break;

        // 处于模式2时
      case 2:
        Seg_Buf[6] = 0;
        for (i = 0; i < 5; i++) {
          Seg_Buf[1 + i] = 10;
        }
        Seg_Buf[0] = 15;
        Seg_Buf[6] = Temperature_Val / 10;
        Seg_Buf[7] = Temperature_Val % 10;
        break;
        // 处于触发模式时
      case 3:
        Seg_Point[6] = 0;
        Seg_Buf[0] = 16;
        Seg_Buf[1] = Seg_Buf[2] = 10;
        Seg_Buf[3] = Message[0] / 10;
        Seg_Buf[4] = Message[0] % 10;
        Seg_Buf[5] = 11;
        if (Message[1] > 0) {
          Seg_Buf[6] = Message[1] / 10;
          Seg_Buf[7] = Message[1] % 10;
        } else
          Seg_Buf[6] = Seg_Buf[7] = 17;
        break;
    }
  }
}

void Led_Proc(void) {
  ucLed[0] = (Seg_Disp_Mode == 0);
  ucLed[1] = (Seg_Disp_Mode == 1);
  ucLed[2] = (Seg_Disp_Mode == 3);
  ucLed[3] = (Message[0] > Temperature_Ctrl) * Led_Star_Flag;
  ucLed[4] = !Message[1];
  ucLed[5] = ((Message[0] > Message_Old[0]) && (Message[1] > Message_Old[1])) *
             (Message_Num / 2);
}
void Delay1000ms()  //@11.0592MHz
{
  unsigned char i, j, k;

  _nop_();
  _nop_();
  i = 43;
  j = 6;
  k = 203;
  do {
    do {
      while (--k)
        ;
    } while (--j);
  } while (--i);
}

void main(void) {
  System_Init();                  // 关闭LED灯和蜂鸣器
  Set_Rtc(ucRtc);                 // 设备初始时间
  Read_Rtc(ucRtc);                // 读取时间
  while (rd_temperature() == 85)  // 防止数码管上显示温度为85度
    ;
  Timer0Init();  // 定时器0初始化
  Timer1Init();  // 定时器1初始化
  UartInit();    // 串口初始化
  while (1) {
    Key_Proc();  // 按键处理函数
    Seg_Proc();  // 数码管处理函数
    Led_Proc();  // LED显示函数
  }
}

// 定时器0中断服务函数
void Timer0Service() interrupt 1 {
  Count_Freq++;
}

// 定时器1中断服务函数
void Timer1Server(void) interrupt 3 {
  TF1 = 0;
  if (++Key_Slow_Down == 10) {
    Key_Slow_Down = 0;
  }

  if (++Seg_Slow_Down == 500)
    Seg_Slow_Down = 0;

  if (++Seg_Pos == 8)
    Seg_Pos = 0;

  Seg_Disp(Seg_Pos, Seg_Buf[Seg_Pos], Seg_Point[Seg_Pos]);
  Led_Disp(Seg_Pos, ucLed[Seg_Pos]);

  if (Key_Flag == 1) {
    if (++Timer_2000Ms > 2000) {
      Timer_2000Ms = 3000;
    }
  }

  if (++Timer_200Ms > 200) {
    Timer_200Ms = 0;
    Led_Star_Flag ^= 1;
  }

  if (++Uart_3000Ms >= 3000) {
    Uart_3000Ms = 0;
    str[0] = ((unsigned char)temperature / 10 + '0');
    str[1] = ((unsigned char)temperature % 10 + '0');
    str[2] = '.';
    str[3] = ((unsigned int)(temperature * 10) % 10 + '0');
    str[4] = 0;
    Uart_Send_String("temperature is ");
    Uart_Send_String(str);
    Uart_Send_String("\r\n");
    str[0] = (Vollage_Val / 100 + '0');
    str[1] = (Vollage_Val / 10 % 10 + '0');
    str[2] = Vollage_Val % 10 + '0';
    str[3] = 0;
    str[4] = 0;
    Uart_Send_String("Vollage_Val is ");
    Uart_Send_String(str);
    Uart_Send_String("\r\n");

    Freq = Count_Freq;
    Count_Freq = 0;
    str[0] = (Freq / 100 + '0');
    str[1] = (Freq / 10 % 10 + '0');
    str[2] = Freq % 10 + '0';
    str[3] = 0;
    str[4] = 0;
    Uart_Send_String("Freq is ");
    Uart_Send_String(str);
    Uart_Send_String("\r\n");
  }
}

// 串口接收中断服务函数
//  void ServiceUart() interrupt 4 {
//    if (RI == 1) {
//      RI = 0;
//      // Uart_Send_String("hello\r\n");
//      // sprintf(str, "temperature is %d\r\n", (unsigned int)temperature);
//      // Uart_Send_String(str);
//      str[0] = ((unsigned char)temperature / 10 + '0');
//      str[1] = ((unsigned char)temperature % 10 + '0');
//      str[2] = '.';
//      str[3] = ((unsigned int)(temperature * 10) % 10 + '0');
//      str[4] = 0;
//      Uart_Send_String("temperature is ");
//      Uart_Send_String(str);
//      Uart_Send_String("\r\n");
//    }
//  }
