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

unsigned int Timer_50Ms;   // 延时50ms变量
unsigned int Timer_1000Ms; // 延时1000ms变量

bit Led_Blink_Flag; // 数码管闪烁标志位

unsigned char Time_Ctrl[3] = {8, 30, 0}; // 实时时间控制

unsigned char Seg_Mode = 0; // 0-频率界面 1-湿度界面 2-测距界面 4-参数界面

bit Frequency_Display; // 0-Hz 1-KHZ
unsigned int Frequency;
unsigned int Frequency1;
float Vrb2;
float Humidity;

unsigned char can_shu_mode; // 0-频率参数 1-湿度参数 2-距离参数

unsigned char p1_Value = 90;
unsigned char p1_Ctrl = 90;

unsigned char p2_Value = 40;
unsigned char p2_Ctrl = 40;

unsigned char p3_Value = 6;
unsigned char p3_Ctrl = 6;

unsigned char Distance;
char Distance1;
bit Distance_Disp;
float output_Value;
bit ji_dian_qi_flag;
bit ji_dian_qi_flag_old;
unsigned char ji_dian_qi_num;
unsigned int eeprom_timer;
bit eeprom_timer_start_flag;
unsigned char PWM_Count;
unsigned char PWM_Degree;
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
  Vrb2 = Ad_Read(0x03) / 51.0;
  Humidity = Vrb2 * 20;
  if (Humidity >= 100) {
    Humidity = 99;
  }
  if (Humidity <= p2_Ctrl) {
    output_Value = 1;
  } else if (Humidity >= 80) {
    output_Value = 5;
  } else {
    output_Value = Humidity * 4 / (80 - p2_Ctrl) + 1;
  }
  Da_Write(output_Value * 51);

  // Distance = Ut_Wave_Data();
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
    if (Seg_Mode == 0) {
      p1_Ctrl = p1_Value;
      p2_Ctrl = p2_Value;
      p3_Ctrl = p3_Value;
      can_shu_mode = 0;
    }

    break;
  case 5: // 按键5被按下
    if (Seg_Mode == 3) {
      can_shu_mode++;
      if (can_shu_mode == 3) {
        can_shu_mode = 0;
      }
    }

    break;
  case 6: // 按键6被按下
    if (Seg_Mode == 3) {
      switch (can_shu_mode) {
      case 0:
        p1_Value += 5;
        if (p1_Value == 125) {
          p1_Value = 10;
        }

        break;
      case 1:
        p2_Value += 10;
        if (p2_Value == 70) {
          p2_Value = 10;
        }

        break;
      case 2:
        p3_Value += 1;
        if (p3_Value == 13) {
          p3_Value = 1;
        }

        break;
      }
    }
    if (Seg_Mode == 2) {
      Distance_Disp ^= 1;
    }

    break;
  case 7:
    if (Seg_Mode == 3) {
      switch (can_shu_mode) {
      case 0:
        p1_Value -= 5;
        if (p1_Value == 5) {
          p1_Value = 120;
        }

        break;
      case 1:
        p2_Value -= 10;
        if (p2_Value == 0) {
          p2_Value = 60;
        }

        break;
      case 2:
        p3_Value -= 1;
        if (p3_Value == 0) {
          p3_Value = 12;
        }

        break;
      }
    }
    if (Seg_Mode == 0) {
      Frequency_Display ^= 1;
      // if (Frequency_Display) {
      //   Frequency = Frequency / 100;
      // }
    }

    if (Seg_Mode == 1) {
      eeprom_timer_start_flag = 1;
    }
    break;
  }

  switch (Key_Up) {
  case 7:
    if (Seg_Mode == 1) {
      eeprom_timer_start_flag = 0;
      if (eeprom_timer >= 1000) {
        ji_dian_qi_num = 0;
        EEPROM_Write(&ji_dian_qi_num, 0, 1);
      }
      eeprom_timer = 0;
    }

    break;

  default:
    break;
  }
}
void Seg_Proc(void) {
  unsigned char i;

  switch (Seg_Slow_Down) {
  case 200: // 计时为400ms时
    Distance = Ut_Wave_Data();

    Seg_Slow_Down += 1; // 继续加1
    break;
  }

  if (!(Seg_Slow_Down % 10)) {
    Seg_Slow_Down += 1; // 继续加1
    switch (Seg_Mode) {
    case 0:
      if (Frequency_Display) {

        // Frequency = Frequency / 100;

        Seg_Point[6] = 1;
        Seg_Buf[0] = 14;
        Seg_Buf[1] = 10;
        Seg_Buf[2] = 10;
        Seg_Buf[3] = 10;
        Seg_Buf[4] = 10;
        Seg_Buf[5] = (Frequency1 / 100) ? Frequency1 / 100 : 10;
        Seg_Buf[6] = (Frequency1 / 10) ? Frequency1 / 10 % 10 : 0;
        Seg_Buf[7] = Frequency1 % 10;
      } else {

        Seg_Point[6] = 0;
        Seg_Buf[0] = 14;
        Seg_Buf[1] = 10;
        Seg_Buf[2] = 10;
        Seg_Buf[3] = (Frequency / 10000) ? Frequency / 10000 : 10;
        Seg_Buf[4] = (Frequency / 1000) ? Frequency / 1000 % 10 : 10;
        Seg_Buf[5] = (Frequency / 100) ? Frequency / 100 % 10 : 10;
        Seg_Buf[6] = (Frequency / 10) ? Frequency / 10 % 10 : 10;
        Seg_Buf[7] = Frequency % 10;
      }

      break;
    case 1:
      Seg_Point[6] = 0;
      Seg_Buf[0] = 13;
      Seg_Buf[1] = 10;
      Seg_Buf[2] = 10;
      Seg_Buf[3] = 10;
      Seg_Buf[4] = 10;
      Seg_Buf[5] = 10;
      Seg_Buf[6] = (unsigned char)Humidity / 10;
      Seg_Buf[7] = (unsigned char)Humidity % 10;
      break;
    case 2:
      if (Distance_Disp) {
        Seg_Buf[0] = 17;
        Seg_Buf[1] = 10;
        Seg_Buf[2] = 10;
        Seg_Buf[3] = 10;
        Seg_Buf[4] = 10;
        Seg_Buf[5] = Distance / 100 ? Distance / 100 : 0;
        Seg_Point[5] = 1;
        Seg_Buf[6] = Distance / 10 % 10;
        Seg_Buf[7] = Distance % 10;
      } else {
        Seg_Point[5] = 0;
        Seg_Buf[0] = 17;
        Seg_Buf[1] = 10;
        // Seg_Buf[2] = 10;
        // Seg_Buf[3] = 10;
        Seg_Buf[2] = ji_dian_qi_num / 10;
        Seg_Buf[3] = ji_dian_qi_num % 10;
        Seg_Buf[4] = 10;
        Seg_Buf[5] = Distance / 100 ? Distance / 100 : 10;
        Seg_Buf[6] = Distance / 10 % 10;
        Seg_Buf[7] = Distance % 10;
      }

      break;
    case 3:
      Seg_Point[5] = 0;
      switch (can_shu_mode) {
      case 0:
        Seg_Buf[0] = 15;
        Seg_Buf[1] = 1;
        Seg_Buf[2] = 10;
        Seg_Buf[3] = 10;
        Seg_Buf[4] = 10;
        Seg_Buf[5] = (p1_Value / 100) ? p1_Value / 100 : 10;
        Seg_Buf[6] = p1_Value / 10 % 10;
        Seg_Point[6] = 1;
        Seg_Buf[7] = p1_Value % 10;
        break;
      case 1:
        Seg_Buf[0] = 15;
        Seg_Buf[1] = 2;
        Seg_Buf[2] = 10;
        Seg_Buf[3] = 10;
        Seg_Buf[4] = 10;
        Seg_Buf[5] = 10;
        Seg_Buf[6] = p2_Value / 10;
        Seg_Point[6] = 0;
        Seg_Buf[7] = p2_Value % 10;

        break;
      case 2:
        Seg_Buf[0] = 15;
        Seg_Buf[1] = 3;
        Seg_Buf[2] = 10;
        Seg_Buf[3] = 10;
        Seg_Buf[4] = 10;
        Seg_Buf[5] = 10;
        Seg_Buf[6] = p3_Value / 10;
        Seg_Point[6] = 1;
        Seg_Buf[7] = p3_Value % 10;

        break;
      }

      break;
    }
  }
}

// LED显示函数及其他显示内容
void Led_Proc(void) {
  unsigned char i;
  if (Seg_Mode == 0) {
    ucLed[0] = 1;
  } else {
    ucLed[0] = 0;
  }
  if (Seg_Mode == 1) {
    ucLed[1] = 1;
  } else {
    ucLed[1] = 0;
  }

  if (Seg_Mode == 2) {
    ucLed[2] = 1;
  } else {
    ucLed[2] = 0;
  }
  if (Seg_Mode == 3) {
    if (can_shu_mode == 0) {
      ucLed[0] = Led_Blink_Flag ? 1 : 0;
    } else {
      ucLed[0] = 0;
    }

    if (can_shu_mode == 1) {
      ucLed[1] = Led_Blink_Flag ? 1 : 0;
    } else {
      ucLed[1] = 0;
    }
    if (can_shu_mode == 2) {
      ucLed[2] = Led_Blink_Flag ? 1 : 0;
    } else {
      ucLed[2] = 0;
    }
  }

  if (Frequency > p1_Ctrl * 100) {
    ucLed[3] = 1;
    PWM_Degree = 8;
  } else {
    ucLed[3] = 0;
    PWM_Degree = 2;
  }

  if (Humidity > p2_Ctrl) {
    ucLed[4] = 1;
  } else {
    ucLed[4] = 0;
  }
  ji_dian_qi_flag_old = ji_dian_qi_flag;
  if (Distance > p3_Ctrl * 10) {
    ucLed[5] = 1;
    Relay(1);
    ji_dian_qi_flag = 1;
  } else {
    ucLed[5] = 0;
    Relay(0);
    ji_dian_qi_flag = 0;
  }

  if (ji_dian_qi_flag_old == 0 && ji_dian_qi_flag == 1) {
    ji_dian_qi_num++;
  }
  EEPROM_Write(&ji_dian_qi_num, 0, 1);
}

void main(void) {
  unsigned char i;
  System_Init();      // 关闭LED灯和蜂鸣器
  Set_Rtc(Time_Ctrl); // 初始化时间
  // 防止温度上电为85
  // while (rd_temperature() == 85)
  //   ;
  Timer0Init(); // 定时器0初始化
  Timer1Init(); // 定时器1初始化
  Timer2Init();
  EEPROM_Read(&ji_dian_qi_num, 0, 1);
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
  if (++Timer_50Ms >= 50) {
    Timer_50Ms = 0;
    Led_Blink_Flag ^= 1;
  }

  // 以500ms的间隔闪烁
  if (++Timer_1000Ms >= 1000) {
    Timer_1000Ms = 0;
    TR0 = 0;
    Frequency = TH0 << 8 | TL0;
    Frequency1 = Frequency / 100;
    TH0 = TL0 = 0;
    TR0 = 1;
    // Frequency = (Frequency_Display) ? Frequency / 100 : Frequency;
  }

  if (eeprom_timer_start_flag) {
    eeprom_timer++;
  }
}

// 定时器2中断服务函数
void Timer2Server(void) interrupt 12 {
  // ucLed[7] = 1;
  PWM_Count++;
  if (PWM_Count == 10) {
    PWM_Count = 0;
  }
  Pulse(PWM_Count < PWM_Degree);
  if (PWM_Count < PWM_Degree) {
    ucLed[7] = 0;
  } else {
    ucLed[7] = 1;
  }
}