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

unsigned char Select = 0;  // 选择下限值或上限值 0-下限 1-上限 默认为下限值

unsigned char Temperature_Max_Ctrl = 30;  // 真正温度上限控制值
unsigned char Temperature_Min_Ctrl = 20;  // 真正温度下限控制值

unsigned char Temperature_Max_Value = 30;  // 保存温度上限值
unsigned char Temperature_Min_Value = 20;  // 保存温度下限值

float Temperature;  // 读取的温度值

unsigned char Error_Flag = 0;  // 输入参数不合理的标志位
// led显示
unsigned char ucLed[8] = {0};  // 0为熄灭，1为点亮

unsigned int Timer_300Ms;  // 延时1S变量

unsigned char DAC_value;       // DAC输入的值
unsigned char Led_Blink_Flag;  // 数码管闪烁标志位

// 定时器1初始化函数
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
  if (Key_Slow_Down)  // 按键减速（消抖）
    return;
  Key_Slow_Down = 1;

  Key_Val = Key_Read();                      // 获取被按下的按键的值
  Key_Down = Key_Val & (Key_Old ^ Key_Val);  // 获取按键的下降沿
  Key_Up = ~Key_Val & (Key_Old ^ Key_Val);   // 获取按键的上升沿
  Key_Old = Key_Val;

  switch (Key_Down) {              // 若有按键按下
    case 4:                        // 按键4被按下
      if (++Seg_Disp_Mode == 2) {  // 温度显示，参数设置，界面循环
        Seg_Disp_Mode = 0;
      }
      if (Seg_Disp_Mode == 0) {  // 在温度显示模式下
        if (Temperature_Min_Value >
            Temperature_Max_Value) {  // 当输入参数异常时
          Temperature_Max_Value =
              Temperature_Max_Ctrl;  // 恢复为上次输入的合理的参数
          Temperature_Min_Value = Temperature_Min_Ctrl;
          Error_Flag = 1;  // 异常标志位置1，表明输入了不合理的参数
        } else {
          Temperature_Max_Ctrl =
              Temperature_Max_Value;  // 正常时，将参数赋值给真正温度控制值
          Temperature_Min_Ctrl = Temperature_Min_Value;
          Error_Flag = 0;  // 当重新输入合理的参数时，异常标志位置0
        }
      }
      if (Seg_Disp_Mode == 1) {
        Select =
            0;  // 当从温度显示界面，转到参数设置界面时，默认选择的参数是下限值
      }
      break;
    case 5:  // 按键5被按下
      if (Seg_Disp_Mode == 1) {
        if (++Select == 2) {  // 选择下限值，或上限值，循环切换
          Select = 0;
        }
      }
      break;
    case 6:                      // 按键6被按下
      if (Seg_Disp_Mode == 1) {  // LED灯使能，熄灭，循环切换
        if (Select == 0) {       // 当选择的是下限值时，参数加1
          Temperature_Min_Value++;
          if (Temperature_Min_Value >= 100) {  // 保证参数合理
            Temperature_Min_Value = 99;
          }
        }
        if (Select == 1) {  // 当选择的是上限值时，参数加1
          Temperature_Max_Value++;
          if (Temperature_Max_Value >= 100) {  // 保证参数合理
            Temperature_Max_Value = 99;
          }
        }
      }
      break;
    case 7:               // 按键7被按下
      if (Select == 0) {  // 当选择的是下限值时，参数减1
        Temperature_Min_Value--;
        if (Temperature_Min_Value == 255) {  // 保证参数合理
          Temperature_Min_Value = 0;
        }
      }
      if (Select == 1) {  // 当选择的是上限值时，参数减1
        Temperature_Max_Value--;
        if (Temperature_Max_Value == 255) {  // 保证参数合理
          Temperature_Max_Value = 0;
        }
      }
      break;
  }
}
void Seg_Proc(void) {
  switch (Seg_Slow_Down) {
    case 400:                          // 计时为400ms时
      Seg_Slow_Down += 1;              // 继续加1
      Temperature = rd_temperature();  // 读取温度值
      break;
  }

  // 数码管显示数据30毫秒刷新一次
  if (!(Seg_Slow_Down % 30)) {
    Seg_Slow_Down += 1;  // 继续加1
    switch (Seg_Disp_Mode) {
      case 0:  // 界面0显示温度信息
        // 注意
        // unsigned char的数值范围为0-255 1个字节
        // unsigned int的数值范围为0-65535 2个字节
        Seg_Buf[0] = 12;
        Seg_Buf[3] = 10;
        Seg_Buf[4] = 10;
        Seg_Buf[6] = (unsigned char)Temperature / 10;
        Seg_Buf[7] = (unsigned char)Temperature % 10;
        break;
      case 1:  // 界面1显示参数值
        Seg_Buf[0] = 15;
        Seg_Buf[3] = Temperature_Max_Value / 10;
        Seg_Buf[4] = Temperature_Max_Value % 10;
        Seg_Buf[6] = Temperature_Min_Value / 10;
        Seg_Buf[7] = Temperature_Min_Value % 10;
        if (Select == 0) {  // 当选择的是下限值时，参数闪烁
          Seg_Buf[6] = (Led_Blink_Flag == 0) ? Temperature_Min_Value / 10 : 10;
          Seg_Buf[7] = (Led_Blink_Flag == 0) ? Temperature_Min_Value % 10 : 10;
        } else {  // 否则，保持常亮
          Seg_Buf[6] = Temperature_Min_Value / 10;
          Seg_Buf[7] = Temperature_Min_Value % 10;
        }
        if (Select == 1) {  // 当选择的是上限值时，参数闪烁
          Seg_Buf[3] = (Led_Blink_Flag == 0) ? Temperature_Max_Value / 10 : 10;
          Seg_Buf[4] = (Led_Blink_Flag == 0) ? Temperature_Max_Value % 10 : 10;
        } else {  // 否则，保持常亮
          Seg_Buf[3] = Temperature_Max_Value / 10;
          Seg_Buf[4] = Temperature_Max_Value % 10;
        }
        break;
    }
  }
}

// LED显示函数及其他显示内容
void Led_Proc(void) {
  // 根据要求，控制LED灯的亮与暗
  // 以及DAC的输出
  if (Temperature > Temperature_Max_Ctrl) {
    ucLed[0] = 1;
    DAC_value = 4;

  } else {
    ucLed[0] = 0;
  }
  if (Temperature >= Temperature_Min_Ctrl &&
      Temperature <= Temperature_Max_Ctrl) {
    ucLed[1] = 1;
    DAC_value = 3;
  } else {
    ucLed[1] = 0;
  }
  if (Temperature < Temperature_Min_Ctrl) {
    ucLed[2] = 1;
    DAC_value = 2;
  } else {
    ucLed[2] = 0;
  }

  if (Error_Flag == 1) {
    ucLed[3] = 1;
  } else {
    ucLed[3] = 0;
  }

  // 尝试将Da_Write函数放在定时器1服务函数中，但是会导致温度的实时显示异常
  // 可能是因为DAC输出需要连续，而定时器1服务函数是每1ms进入1次
  Da_Write(DAC_value * 51);
}

void main(void) {
  System_Init();  // 关闭LED灯和蜂鸣器
  while (rd_temperature() == 85)
    ;  // 防止上电读取的温度时为85
  // 需要注意应该在温度不等于85之后，再初始化定时器，否则不起作用
  Timer1Init();  // 定时器1初始化
  while (1) {
    Key_Proc();  // 按键处理函数
    Seg_Proc();  // 数码管处理函数
    Led_Proc();  // LED显示函数及DAC输出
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

  // 选择的参数以300ms的间隔闪烁
  if (++Timer_300Ms >= 300) {
    Timer_300Ms = 0;
    Led_Blink_Flag ^= 1;
  }
}
