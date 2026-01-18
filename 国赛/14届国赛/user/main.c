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

unsigned char Timer_50Ms; // 延时50ms变量

bit Led_Blink_Flag; // 数码管闪烁标志位

unsigned char Seg_Mode = 0; // 0-测距界面 1-参数界面 2-工厂模式
float Temperature;

unsigned char can_shu_mode;   // 0-距离参数 1-温度参数
unsigned char gong_chan_mode; // 0-校准值 1-传输速度 2-DAC下限

unsigned char Distance_Value = 40;
unsigned char Distance_Ctrl = 40;

unsigned char Temperature_Value = 30;
unsigned char Temperature_Ctrl = 30;

signed char jiao_zhun_Value = 0;
signed char jiao_zhun_Ctrl = 0;

unsigned int Speed_Value = 340;
unsigned int Speed_Ctrl = 340;
unsigned char Distance;

unsigned char DAC_Limited_Value = 1;
unsigned char DAC_Limited_Ctrl = 1;

unsigned char Distance_Store[8];

bit Distance_Disp;
float output_Value;
bit ji_dian_qi_flag;
bit ji_dian_qi_flag_old;

bit Clear_Flag;
unsigned int Clear_Timer;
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
    if (Seg_Mode == 3) {
      Seg_Mode = 0;
    }
    if (Seg_Mode == 0) {
      jiao_zhun_Ctrl = jiao_zhun_Value;
      Speed_Value = Speed_Ctrl;
      DAC_Limited_Value = DAC_Limited_Value;
      gong_chan_mode = 0;
    }
    if (Seg_Mode == 2) {
      Distance_Ctrl = Distance_Value;
      Temperature_Ctrl = Temperature_Value;
      can_shu_mode = 0;
    }
    break;
  case 5: // 按键5被按下
    if (Seg_Mode == 1) {
      can_shu_mode++;
      if (can_shu_mode == 2) {
        can_shu_mode = 0;
      }
    }
    if (Seg_Mode == 0) {
      Distance_Disp ^= 1;
    }
    if (Seg_Mode == 2) {
      gong_chan_mode++;
      if (gong_chan_mode == 3) {
        gong_chan_mode = 0;
      }
    }
    break;

  case 8:
    if (Seg_Mode == 1) {
      switch (can_shu_mode) {
      case 0:
        Distance_Value += 10;
        if (Distance_Value == 100) {
          Distance_Value = 90;
        }

        break;
      case 1:
        Temperature_Value += 1;
        if (Temperature_Value == 81) {
          Temperature_Value = 80;
        }

        break;
      }
    }
    if (Seg_Mode == 2) {
      switch (gong_chan_mode) {

      case 0:
        jiao_zhun_Value += 5;
        if (jiao_zhun_Value == 95) {
          jiao_zhun_Value = 90;
        }

        break;
      case 1:
        Speed_Value += 10;
        if (Speed_Value == 10000) {
          Speed_Value = 9990;
        }

        break;

      case 2:
        DAC_Limited_Value += 1;
        if (Distance_Value == 21) {
          Distance_Value = 20;
        }
        break;
      }
    }

    break;
  case 9:
    if (Seg_Mode == 1) {
      switch (can_shu_mode) {
      case 0:
        Distance_Value -= 10;
        if (Distance_Value == 0) {
          Distance_Value = 10;
        }

        break;
      case 1:
        Temperature_Value -= 1;
        if (Temperature_Value == 255) {
          Temperature_Value = 0;
        }

        break;
      }
    }
    if (Seg_Mode == 2) {
      switch (gong_chan_mode) {

      case 0:
        jiao_zhun_Value -= 5;
        if (jiao_zhun_Value == -95) {
          jiao_zhun_Value = -90;
        }

        break;
      case 1:
        Speed_Value -= 10;

        if (Speed_Value == 0) {
          Speed_Value = 10;
        }

        break;
      case 2:
        DAC_Limited_Value -= 1;
        if (Distance_Value == 0) {
          Distance_Value = 1;
        }
        break;
      }
    }

    break;
  case 89:
    Clear_Flag = 1;
    break;
  }

  switch (Key_Up) {
  case 89:
    Clear_Flag = 0;
    break;

  default:
    break;
  }
}
void Seg_Proc(void) {
  unsigned char i;

  switch (Seg_Slow_Down) {
  case 200: // 计时为400ms时

    if (jiao_zhun_Ctrl < 0) {
      unsigned char Value;
      unsigned char dis;
      Value = -jiao_zhun_Ctrl;
      dis = Ut_Wave_Data();
      if (dis <= Value) {
        Distance = 0;
      } else {
        Distance = dis - Value;
      }

    } else {

      Distance = Ut_Wave_Data() + jiao_zhun_Ctrl;
    }

    Temperature = rd_temperature();
    Seg_Slow_Down += 1; // 继续加1
    break;
  }

  if (!(Seg_Slow_Down % 10)) {
    Seg_Slow_Down += 1; // 继续加1
    switch (Seg_Mode) {
    case 0:

      Seg_Buf[0] = (unsigned char)Temperature / 10;
      Seg_Buf[1] = (unsigned char)Temperature % 10;
      Seg_Buf[2] = (unsigned int)(Temperature * 10) % 10;
      Seg_Point[1] = 1;
      Seg_Buf[3] = 11;

      if (Distance_Disp) {
        Seg_Point[5] = 1;

        Seg_Buf[4] = (Distance / 1000) ? Distance / 1000 % 10 : 10;
        Seg_Buf[5] = (Distance / 100) ? Distance / 100 % 10 : 10;
        Seg_Buf[6] = (Distance / 10) ? Distance / 10 % 10 : 10;
        Seg_Buf[7] = Distance % 10;
      } else {
        Seg_Point[5] = 0;
        Seg_Buf[4] = (Distance / 1000) ? Distance / 1000 % 10 : 10;
        Seg_Buf[5] = (Distance / 100) ? Distance / 100 % 10 : 10;
        Seg_Buf[6] = (Distance / 10) ? Distance / 10 % 10 : 10;
        Seg_Buf[7] = Distance % 10;
      }
      // for (i = 0; i < 8; i++) {
      //   Seg_Buf[i] = Distance_Store[i];
      // }

      break;
    case 1:
      Seg_Point[1] = 0;
      switch (can_shu_mode) {
      case 0:
        Seg_Buf[0] = 15;
        Seg_Buf[1] = 1;
        Seg_Buf[2] = 10;
        Seg_Buf[3] = 10;
        Seg_Buf[4] = 10;
        Seg_Buf[5] = 10;
        Seg_Buf[6] = (unsigned char)Distance_Value / 10;
        Seg_Buf[7] = (unsigned char)Distance_Value % 10;

        break;
      case 1:
        Seg_Buf[0] = 15;
        Seg_Buf[1] = 2;

        Seg_Buf[2] = 10;
        Seg_Buf[3] = 10;
        Seg_Buf[4] = 10;
        Seg_Buf[5] = 10;
        Seg_Buf[6] = Temperature_Value / 10;
        Seg_Buf[7] = Temperature_Value % 10;

        break;
      }
      break;
    case 2:
      switch (gong_chan_mode) {
      case 0:
        Seg_Point[6] = 0;
        Seg_Buf[0] = 14;
        Seg_Buf[1] = 1;
        Seg_Buf[2] = 10;
        Seg_Buf[3] = 10;
        Seg_Buf[4] = 10;
        if (jiao_zhun_Value < 0) {
          unsigned char Value = -jiao_zhun_Value;
          Seg_Buf[5] = 11;
          Seg_Buf[6] = Value / 10;
          Seg_Buf[7] = Value % 10;
        } else {
          Seg_Buf[5] = 10;
          Seg_Buf[6] = jiao_zhun_Value / 10;
          Seg_Buf[7] = jiao_zhun_Value % 10;
        }

        break;

      case 1:
        Seg_Point[6] = 0;
        Seg_Buf[0] = 14;
        Seg_Buf[1] = 2;
        Seg_Buf[2] = 10;
        Seg_Buf[3] = 10;
        Seg_Buf[4] = (Speed_Value / 1000) ? Speed_Value / 1000 % 10 : 10;
        Seg_Buf[5] = (Speed_Value / 100) ? Speed_Value / 100 % 10 : 10;
        Seg_Buf[6] = (Speed_Value / 10) ? Speed_Value / 10 % 10 : 10;
        Seg_Buf[7] = Speed_Value % 10;
        break;
      case 2:
        Seg_Buf[0] = 14;
        Seg_Buf[1] = 3;
        Seg_Buf[2] = 10;
        Seg_Buf[3] = 10;
        Seg_Buf[4] = 10;
        Seg_Buf[5] = 10;
        Seg_Buf[6] = DAC_Limited_Value / 10;
        Seg_Point[6] = 1;
        Seg_Buf[7] = DAC_Limited_Value % 10;
        break;
      }

      break;
    }
  }
}

// LED显示函数及其他显示内容
void Led_Proc(void) {
  unsigned char i;
  unsigned char Value;

  Value = Distance % 256;

  if (Seg_Mode == 0) {
    if (Value >= 255) {
      for (i = 0; i < 8; i++) {
        ucLed[i] = 1;
      }

    } else {

      for (i = 0; i < 8; i++) {
        Distance_Store[i] = (unsigned char)(Value) % 2;
        Value /= 2;
      }

      for (i = 0; i < 8; i++) {
        ucLed[i] = Distance_Store[i];
      }
      ucLed[7] = Distance_Store[7];
    }
  }

  if (Seg_Mode == 1) {
    for (i = 0; i < 7; i++) {
      ucLed[i] = 0;
    }
    ucLed[7] = 1;
  }

  if (Seg_Mode == 2) {

    ucLed[0] = Led_Blink_Flag ? 1 : 0;
  }

  if ((Distance >= Distance_Ctrl - 5 && Distance <= Distance_Ctrl + 5) &&
      Temperature <= Temperature_Ctrl) {
    Relay(1);
  } else {
    Relay(0);
  }

  output_Value =
      Distance * (5 - (float)(DAC_Limited_Ctrl)) / 80 + DAC_Limited_Ctrl;
  Da_Write(output_Value * 51);
}

// 定时器1中断服务函数
void Timer1Server(void)(interrupt 3) {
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
  if (Clear_Flag == 1) {
    Clear_Timer++;
    if (Clear_Timer >= 2000) {
      Clear_Timer = 0;
      Distance_Disp = 0;
      Distance_Ctrl = Distance_Value = 40;
      Temperature_Value = Temperature_Ctrl = 30;
      jiao_zhun_Ctrl = jiao_zhun_Value = 0;
      Speed_Ctrl = Speed_Value = 340;
      DAC_Limited_Ctrl = DAC_Limited_Value = 1;
    }
  } else {
    Clear_Timer = 0;
  }
}

void main(void) {
  unsigned char i;
  System_Init(); // 关闭LED灯和蜂鸣器
  // 防止温度上电为85
  while (rd_temperature() == 85)
    ;
  Timer0Init(); // 定时器0初始化
  Timer1Init(); // 定时器1初始化
  while (1) {
    Key_Proc(); // 按键处理函数
    Seg_Proc(); // 数码管处理函数
    Led_Proc(); // LED显示函数及温度采集
  }
}
