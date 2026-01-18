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

//*******************************************
float Temperature;  // 储存温度数值

unsigned char Time_Value[3] = {23, 59, 50};  // 实时时间暂存
unsigned char Time_Ctrl[3] = {23, 59, 50};   // 实时时间控制

unsigned char Alarm_Value[3] = {0, 0, 0};  // 闹钟设置暂存
unsigned char Alarm_Ctrl[3] = {0, 0, 0};   // 闹钟设置真正控制

unsigned char Time_Set_Mode;   // 实时时间 0-时 1-分 2-秒
unsigned char Alarm_Set_Mode;  // 闹钟时间 0-时 1-分 2-秒

unsigned char
    Seg_Set_Mode;  // 0-实时时钟显示
                   // 1-实时时钟的小时设置 2-实时时钟的分钟设置
                   // 3-实时时钟的秒设置
                   // 10-闹钟的小时设置 20-闹钟的分钟设置 30-闹钟的秒设置
unsigned char
    Time_Set_Only;  // 默认为0，在设置实时时间时，置1，此时无法跳转到设置闹钟界面，退出设置实时时间界面后，置0
unsigned char
    Alarm_Set_Only;  // 默认为0，在设置闹钟时间时，置1，此时无法跳转到设置实时时间界面，退出设置闹钟时间界面后，置0

unsigned char
    Temperature_Display_Flag;  // 默认为0，在非设置界面时，按下按键4，置1，表明可以显示温度信息，在松开按键4后，置0
unsigned char Alarm_Start_Flag;  // 闹钟时间到了的标志位
unsigned int Timer_100Ms;        // 延时1ms变量
unsigned int Timer_5s;           // 延时5s变量
unsigned char Alarm_Blink_Flag;  // 闹钟时间到了，led闪烁的标志位
void Timer0Init(void)            // 0.1毫秒@12.000MHz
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
  if (Key_Down != 0) {
    if (Alarm_Start_Flag == 1) {
      Alarm_Start_Flag =
          0;  // 当闹钟时间到达之后，led灯开始闪烁，此时按下任意键，停止闪烁
      return;
    }
  }
  switch (Key_Down) {  // 若有按键按下
    case 4:            // 按键4被按下
      if (Seg_Set_Mode == 1) {
        Time_Value[0]--;  // 实时时钟的小时设置时，减1，并保证数值界限合理
        if (Time_Value[0] == 255) {
          Time_Value[0] = 23;
        }
      }
      if (Seg_Set_Mode == 2) {
        Time_Value[1]--;  // 实时时钟的分钟设置时，减1，并保证数值界限合理
        if (Time_Value[1] == 255) {
          Time_Value[1] = 59;
        }
      }
      if (Seg_Set_Mode == 3) {
        Time_Value[2]--;  // 实时时钟的秒设置时，减1，并保证数值界限合理
        if (Time_Value[2] == 255) {
          Time_Value[2] = 59;
        }
      }

      if (Seg_Set_Mode == 10) {
        Alarm_Value[0]--;  // 闹钟时间的小时设置时，减1，并保证数值界限合理
        if (Alarm_Value[0] == 255) {
          Alarm_Value[0] = 23;
        }
      }
      if (Seg_Set_Mode == 20) {
        Alarm_Value[1]--;  // 闹钟时间的分钟设置时，减1，并保证数值界限合理
        if (Alarm_Value[1] == 255) {
          Alarm_Value[1] = 59;
        }
      }
      if (Seg_Set_Mode == 30) {
        Alarm_Value[2]--;  // 闹钟时间的秒设置时，减1，并保证数值界限合理
        if (Alarm_Value[2] == 255) {
          Alarm_Value[2] = 59;
        }
      }
      if (Seg_Set_Mode == 0) {
        Temperature_Display_Flag =
            1;  // 若在非设置界面下，按键4被按下，温度显示标志位置1
      }
      break;
    case 5:  // 按键5被按下
      if (Seg_Set_Mode == 1) {
        Time_Value[0]++;  // 实时时钟的小时设置时，加1，并保证数值界限合理
        if (Time_Value[0] == 24) {
          Time_Value[0] = 0;
        }
      }
      if (Seg_Set_Mode == 2) {
        Time_Value[1]++;  // 实时时钟的分钟设置时，加1，并保证数值界限合理
        if (Time_Value[1] == 60) {
          Time_Value[1] = 0;
        }
      }
      if (Seg_Set_Mode == 3) {
        Time_Value[2]++;  // 实时时钟的秒设置时，加1，并保证数值界限合理
        if (Time_Value[2] == 60) {
          Time_Value[2] = 0;
        }
      }

      if (Seg_Set_Mode == 10) {
        Alarm_Value[0]++;  // 闹钟时间的小时设置时，加1，并保证数值界限合理
        if (Alarm_Value[0] == 24) {
          Alarm_Value[0] = 0;
        }
      }
      if (Seg_Set_Mode == 20) {
        Alarm_Value[1]++;  // 闹钟时间的分钟设置时，加1，并保证数值界限合理
        if (Alarm_Value[1] == 60) {
          Alarm_Value[1] = 0;
        }
      }
      if (Seg_Set_Mode == 30) {
        Alarm_Value[2]++;  // 闹钟时间的秒设置时，加1，并保证数值界限合理
        if (Alarm_Value[2] == 60) {
          Alarm_Value[2] = 0;
        }
      }
      break;
    case 6:  // 按键6被按下
             // 按键 S6 定义为“闹钟设置”按键
      // 只有不是在实时时间设置界面下才可以使用
      if (Time_Set_Only == 0) {
        Seg_Set_Mode +=
            10;  // 实时时间显示，闹钟小时设置，闹钟分钟设置，闹钟秒设置，界面循环
        Alarm_Set_Only =
            1;  // 将Alarm_Set_Only标志位置1，表明实时时间此时不可以进行设置
        if (Seg_Set_Mode == 40) {
          Seg_Set_Mode = 0;
        }
        if (Seg_Set_Mode == 0) {
          // 若从闹钟秒设置界面，跳转到实时时间显示界面，表明设置结束
          // 保存设置好的数值
          for (i = 0; i < 3; i++) {
            Alarm_Ctrl[i] = Alarm_Value[i];
          }
          // 并且将Alarm_Set_Only标志位置0，表明闹钟和实时时间设置此时都可以进行设置
          Alarm_Set_Only = 0;
        }
      }
      break;
    case 7:  // 按键7被按下
             // 按键 S7 定义为“时钟设置”按键
      // 只有不是在闹钟设置界面下才可以使用
      if (Alarm_Set_Only == 0) {
        Seg_Set_Mode++;  // 实时时间显示，实时时间小时设置，实时时间分钟设置，实时时间秒设置，界面循环
        Time_Set_Only =
            1;  // 将Time_Set_Only标志位置1，表明闹钟时间此时不可以进行设置
        if (Seg_Set_Mode == 4) {
          Seg_Set_Mode = 0;
        }
        if (Seg_Set_Mode == 1) {
          // 若一进入到实时时钟设置界面之后，将此时的实时时间赋给Time_Value数组，以便进行接下来的时间设置
          for (i = 0; i < 3; i++) {
            Time_Value[i] = Time_Ctrl[i];
          }
        }

        if (Seg_Set_Mode == 0) {
          // 若从实时时钟秒设置界面，跳转到实时时间显示界面，表明设置结束
          // 保存设置好的数值
          for (i = 0; i < 3; i++) {
            Time_Ctrl[i] = Time_Value[i];
          }
          Set_Rtc(Time_Ctrl);  // 重新设置时间
          Time_Set_Only =
              0;  // 并且将Time_Set_Only标志位置0，表明闹钟和实时时间设置此时都可以进行设置
        }
      }
      break;
  }

  switch (Key_Up) {
    // 检测到按键4被释放时，将标志位置0，停止温度信息显示
    case 4:
      Temperature_Display_Flag = 0;
      break;
  }
}
void Seg_Proc(void) {
  unsigned char i;
  switch (Seg_Slow_Down) {
    case 400:                          // 计时为400ms时
      Seg_Slow_Down += 1;              // 继续加1
      Temperature = rd_temperature();  // 每400ms读一次温度值
      break;
  }

  // 数码管显示数据30毫秒刷新一次
  if (!(Seg_Slow_Down % 30)) {
    Seg_Slow_Down += 1;  // 继续加1
    switch (Seg_Set_Mode) {
      case 0:  // 实时时钟模式
        Seg_Buf[0] = Time_Ctrl[0] / 10;
        Seg_Buf[1] = Time_Ctrl[0] % 10;
        Seg_Buf[2] = 11;
        Seg_Buf[3] = Time_Ctrl[1] / 10;
        Seg_Buf[4] = Time_Ctrl[1] % 10;
        Seg_Buf[5] = 11;
        Seg_Buf[6] = Time_Ctrl[2] / 10;
        Seg_Buf[7] = Time_Ctrl[2] % 10;
        if (Temperature_Display_Flag == 1) {
          // 若按键4被按下，允许温度显示，显示温度信息
          for (i = 0; i < 8; i++) {
            Seg_Buf[i] = 10;
          }

          Seg_Buf[5] = ((unsigned char)Temperature) / 10;
          Seg_Buf[6] = ((unsigned char)Temperature) % 10;
          Seg_Buf[7] = 12;
        }

        break;
      case 1:
        // 实时时钟的小时设置，并闪烁
        Seg_Buf[0] = (Led_Blink_Flag) ? Time_Value[0] / 10 : 10;
        Seg_Buf[1] = (Led_Blink_Flag) ? Time_Value[0] % 10 : 10;
        Seg_Buf[2] = 11;
        Seg_Buf[3] = Time_Value[1] / 10;
        Seg_Buf[4] = Time_Value[1] % 10;
        Seg_Buf[5] = 11;
        Seg_Buf[6] = Time_Value[2] / 10;
        Seg_Buf[7] = Time_Value[2] % 10;
        break;
      case 2:
        // 实时时钟的分钟设置，并闪烁
        Seg_Buf[0] = Time_Value[0] / 10;
        Seg_Buf[1] = Time_Value[0] % 10;
        Seg_Buf[2] = 11;
        Seg_Buf[3] = (Led_Blink_Flag) ? Time_Value[1] / 10 : 10;
        Seg_Buf[4] = (Led_Blink_Flag) ? Time_Value[1] % 10 : 10;
        Seg_Buf[5] = 11;
        Seg_Buf[6] = Time_Value[2] / 10;
        Seg_Buf[7] = Time_Value[2] % 10;
        break;
      case 3:
        // 实时时钟的秒设置，并闪烁
        Seg_Buf[0] = Time_Value[0] / 10;
        Seg_Buf[1] = Time_Value[0] % 10;
        Seg_Buf[2] = 11;
        Seg_Buf[3] = Time_Value[1] / 10;
        Seg_Buf[4] = Time_Value[1] % 10;
        Seg_Buf[5] = 11;
        Seg_Buf[6] = (Led_Blink_Flag) ? Time_Value[2] / 10 : 10;
        Seg_Buf[7] = (Led_Blink_Flag) ? Time_Value[2] % 10 : 10;
        break;
      case 10:
        // 闹钟设置模式
        // 闹钟的小时设置，并闪烁
        Seg_Buf[0] = (Led_Blink_Flag) ? Alarm_Value[0] / 10 : 10;
        Seg_Buf[1] = (Led_Blink_Flag) ? Alarm_Value[0] % 10 : 10;
        Seg_Buf[2] = 11;
        Seg_Buf[3] = Alarm_Value[1] / 10;
        Seg_Buf[4] = Alarm_Value[1] % 10;
        Seg_Buf[5] = 11;
        Seg_Buf[6] = Alarm_Value[2] / 10;
        Seg_Buf[7] = Alarm_Value[2] % 10;
        break;
      case 20:
        // 闹钟的分钟设置，并闪烁
        Seg_Buf[0] = Alarm_Value[0] / 10;
        Seg_Buf[1] = Alarm_Value[0] % 10;
        Seg_Buf[2] = 11;
        Seg_Buf[3] = (Led_Blink_Flag) ? Alarm_Value[1] / 10 : 10;
        Seg_Buf[4] = (Led_Blink_Flag) ? Alarm_Value[1] % 10 : 10;
        Seg_Buf[5] = 11;
        Seg_Buf[6] = Alarm_Value[2] / 10;
        Seg_Buf[7] = Alarm_Value[2] % 10;
        break;
      case 30:
        // 闹钟的秒设置，并闪烁
        Seg_Buf[0] = Alarm_Value[0] / 10;
        Seg_Buf[1] = Alarm_Value[0] % 10;
        Seg_Buf[2] = 11;
        Seg_Buf[3] = Alarm_Value[1] / 10;
        Seg_Buf[4] = Alarm_Value[1] % 10;
        Seg_Buf[5] = 11;
        Seg_Buf[6] = (Led_Blink_Flag) ? Alarm_Value[2] / 10 : 10;
        Seg_Buf[7] = (Led_Blink_Flag) ? Alarm_Value[2] % 10 : 10;
        break;
    }
  }
}

// LED显示函数及其他显示内容
void Led_Proc(void) {
  unsigned char i;
  // 当闹钟时间到了时，Alarm_Start_Flag置1
  if (Time_Ctrl[0] == Alarm_Ctrl[0] && Time_Ctrl[1] == Alarm_Ctrl[1] &&
      Time_Ctrl[2] == Alarm_Ctrl[2]) {
    Alarm_Start_Flag = 1;
  }

  // Alarm_Start_Flag置1时，led1闪烁五秒
  if (Alarm_Start_Flag == 1) {
    ucLed[0] = (Alarm_Blink_Flag) ? 1 : 0;
  } else {
    ucLed[0] = 0;
  }
}

void main(void) {
  unsigned char i;
  System_Init();       // 关闭LED灯和蜂鸣器
  Set_Rtc(Time_Ctrl);  // 初始化时间
  // Timer0Init();  // 定时器0初始化
  Timer1Init();  // 定时器1初始化
  // 防止温度上电为85
  while (rd_temperature() == 85)
    ;

  while (1) {
    Read_Rtc(Time_Ctrl);  // 读取时间
    Key_Proc();           // 按键处理函数
    Seg_Proc();           // 数码管处理函数
    Led_Proc();           // LED显示函数及DAC输出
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

  // 选择的参数以400ms的间隔闪烁
  if (++Timer_400Ms >= 500) {
    Timer_400Ms = 0;
    Led_Blink_Flag ^= 1;
  }

  // 闹钟时间到了之后，5s定时，5s过后Alarm_Start_Flag置0
  if (Alarm_Start_Flag == 1) {
    Timer_5s++;
    if (Timer_5s >= 5000) {
      Alarm_Start_Flag = 0;
    }
  }
  // Alarm_Start_Flag置1时，led1闪烁频率
  if (Alarm_Start_Flag == 1) {
    if (++Timer_100Ms >= 100) {
      Timer_100Ms = 0;
      Alarm_Blink_Flag ^= 1;
    }
  } else {
    Timer_100Ms = 0;
  }
}
