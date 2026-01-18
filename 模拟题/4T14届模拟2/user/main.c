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

float Temperature;
float Voltage;

bit send_flag; // 发送距离标志位
bit lock_flag;
// 串口接收数组
unsigned char store[3];
unsigned char store_index;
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

void Timer2Init(void) // 100微秒@12.000MHz
{
  AUXR &= 0xFB; // 定时器时钟12T模式
  T2L = 0x9C;   // 设置定时初值
  T2H = 0xFF;   // 设置定时初值
  AUXR |= 0x10; // 定时器2开始计时
  IE2 |= (1 << 2);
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
    lock_flag = 1;
    break;
  case 5:
    lock_flag = 0;
    break;
  case 12: // 按键9被按下，发送标志位置1
    send_flag = 1;
    break;
  }
}
void Seg_Proc(void) {
  unsigned char i;
  switch (Seg_Slow_Down) {
  case 200: // 计时为400ms时
    Temperature = rd_temperature();
    if (send_flag) { // 发送标志位为1时，发送距离内容
      send_flag = 0; // 标志位置0

      switch (Seg_Mode) {
      case 0:
        printf("TEMP:%.1f°C\r\n", Temperature);
        break;

      case 1:
        printf("Voltage:%.2fV\r\n", Voltage);
        break;
      }
    }
    Seg_Slow_Down += 1; // 继续加1
    break;
  }
  if (!(Seg_Slow_Down % 10)) {
    Seg_Slow_Down += 1; // 继续加1
    switch (Seg_Mode) {
    case 0: // 距离界面
      Seg_Point[5] = 0;
      Seg_Buf[0] = 18;
      Seg_Buf[1] = 1;
      Seg_Buf[2] = 10;
      Seg_Buf[3] = 10;
      Seg_Buf[4] = 10;

      Seg_Buf[5] = (Temperature / 10) ? Temperature / 10 : 10;
      Seg_Buf[6] = (unsigned char)(Temperature) % 10;
      Seg_Point[6] = 1;
      Seg_Buf[7] = (unsigned int)(Temperature * 10) % 10;
      break;
    case 1: // 参数界面
      Seg_Point[6] = 0;

      Seg_Buf[0] = 18;
      Seg_Buf[1] = 2;
      Seg_Buf[2] = 10;
      Seg_Buf[3] = 10;
      Seg_Buf[4] = 10;
      Seg_Buf[5] = (unsigned char)(Voltage);
      Seg_Point[5] = 1;
      Seg_Buf[6] = (unsigned char)(Voltage * 10) % 10;
      Seg_Buf[7] = (unsigned int)(Voltage * 100) % 10;
      break;
    }
  }
}

// LED显示函数及其他显示内容
void Led_Proc(void) {
  unsigned char i;
  switch (Seg_Slow_Down) {
  case 200:
    Voltage = Ad_Read(0x03) / 51.0;
    break;
  }

  // 根据要求显示指示灯
  ucLed[0] = (Seg_Mode == 0) ? 1 : 0;
  ucLed[1] = (Seg_Mode == 1) ? 1 : 0;
  if (lock_flag == 1) {
    ucLed[2] = Led_Blink_Flag ? 1 : 0;

  } else {
    ucLed[2] = 0;
  }

  Relay(Temperature > 28);
  Beep(Voltage > 3.6);
}

void Uart_Proc(void) {
  if (Seg_Slow_Down % 200) {
    return;
  }

  if (lock_flag == 0) {
    switch (store[0]) {
    case 'A':
      Seg_Mode = 0;
      break;

    case 'B':
      Seg_Mode = 1;
      break;
    }

    memset(store, 0, 3);
    store_index = 0;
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
  if (++Timer_50Ms >= 50) {
    Timer_50Ms = 0;
    Led_Blink_Flag ^= 1;
  }
}

/*尽量把中断处理函数放在main函数上面*/

/*这里出现一个问题，在使用printf重定向时，uart底层忘记保存了，导致处理了一段时间
一般在vscode保存之后，返回keil是有显示重新加载的*/

/*并且在之前初始化串口，并打开了串口中断，但是没有在main.c写中断函数，所以在按下发送按键时，程序就卡住了*/
void Uart1_Isr(void) interrupt 4 {
  if (RI == 1) {

    store[store_index] = SBUF;
    store_index++;
    RI = 0;
    ucLed[7] = 1;
  }
}

void main(void) {
  unsigned char i;
  System_Init(); // 关闭LED灯和蜂鸣器
  // 防止温度上电为85
  Timer0Init(); // 定时器0初始化
  Timer1Init(); // 定时器1初始化
  UartInit();
  // Timer2Init();
  while (1) {
    Key_Proc(); // 按键处理函数
    Seg_Proc(); // 数码管处理函数
    Led_Proc(); // LED显示函数及温度采集
    Uart_Proc();
  }
}
