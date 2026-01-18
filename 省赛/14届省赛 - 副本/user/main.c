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

unsigned char Time_Ctrl[3] = {8, 30, 0}; // 实时时间控制

unsigned char Seg_Mode = 0; // 0-时钟信息界面 1-回显界面 2-参数设置界面
unsigned char HuiXian_Mode;//0-温度回显 1-湿度回显 2-时间回显
float Temperature;
unsigned char Temperature_Max;
float Temperature_Average;
unsigned char Temperature_Value=30;
unsigned char Temperature_Ctrl=30;

unsigned char Humidity;//湿度储存
unsigned char Humidity_Max;//储存湿度最大值
float Humidity_Average;//储存湿度平均值

unsigned char Temperature_Old;//储存上一次温度采集值
unsigned char Humidity_Old;//储存上一次湿度采集值
/*。当检测到环境从“亮”
状态切换到“暗”状态时，触发一次温度、湿度数据采集功能。*/
unsigned char Light_Degree;//大于50为亮，小于50为暗
unsigned char Light_Degree_Old;//储存上一次高度采集值
bit Trigger_Flag;//0-非触发 1-触发状态
unsigned char Trigger_Time[3];//储存触发的时间
unsigned char Trigger_Num;//储存触发的次数
unsigned int Timer_5000Ms;//5s定时变量
bit Clean_Trigger_Num_Timer_Flag;//当按键9被按下时,标志位置1，开始计时，松开置0，停止计时
unsigned int Clean_Trigger_Num_Timer;//当按键9被按下时，计算按下的时间
unsigned int Timer_1000Ms;//1s定时变量
unsigned int Freq;//采集频率值
bit Error_Flag;//采集到错误的频率时使用的标志值
bit L5_Flag;
bit Temperature_Blink_Flag;
bit Higher_Flag;
void Timer0Init(void)		//@12.000MHz
{
	AUXR &= 0x7F;		//定时器时钟12T模式
	TMOD &= 0xF0;		//设置计数器模式
	TMOD |= 0x05;
	TL0 = 0x0;		//设置定时初值
	TH0 = 0x0;		//设置定时初值
	TF0 = 0;		//清除TF0标志
	TR0 = 1;		//定时器0开始计时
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
if(Trigger_Flag==1){
return;
}
  switch (Key_Down)
  {       // 若有按键按下
  case 4: // 按键4被按下
  

if(++Seg_Mode==3)
{
	Seg_Mode=0;
}
if(Seg_Mode==1)
{
	HuiXian_Mode=0;
}

if(Seg_Mode==0)
{
	Temperature_Ctrl=Temperature_Value;
}
	break;
  case 5: // 按键5被按下
if(Seg_Mode==1)
{
	
	HuiXian_Mode++;
	if(HuiXian_Mode==3)
{
	HuiXian_Mode=0;
}
}
	break;
  case 8: // 按键6被按下
if(Seg_Mode==2){
Temperature_Value++;
if(Temperature_Value==100)
{
	Temperature_Value=99;
}
}
	break;
  case 9:
if(Seg_Mode==2){
Temperature_Value--;
if(Temperature_Value==255)
{
	Temperature_Value=0;
}
}


if(Seg_Mode==1&&HuiXian_Mode==2){
Clean_Trigger_Num_Timer_Flag=1;
}
	break;
  }
  
  switch(Key_Up)
  {
  
    case 9:
  
  if(Seg_Mode==1&&HuiXian_Mode==2){
Clean_Trigger_Num_Timer_Flag=0;
if(Clean_Trigger_Num_Timer>=2000)
{
Trigger_Num=0;
}
Clean_Trigger_Num_Timer=0;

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
	//Temperature = rd_temperature(); // 每400ms读一次温度值
	
	Light_Degree_Old=Light_Degree;
	
	Light_Degree=Ad_Read(0x01);
	
	/*if(Freq>=200&&Freq<=2000)
	{
		Error_Flag=0;
		
	}else{
		Error_Flag=1;
	}*/
	
	if(Light_Degree<=50&&Trigger_Flag!=1&&Light_Degree_Old>50)
	{
		Trigger_Flag=1;
		
		
		Temperature_Old=Temperature;
		//Humidity_Old=Humidity;
		Temperature = rd_temperature();
		if(Freq>=200&&Freq<=2000)
	{
		Error_Flag=0;
		
	}else{
		Error_Flag=1;
		return;
	}
		Trigger_Num++;
		if(Temperature_Max<Temperature)
		{
			Temperature_Max=Temperature;
		}
		if(Temperature>Temperature_Ctrl)
		{
			Temperature_Blink_Flag=1;
		}else{
		Temperature_Blink_Flag=0;
		}
		
		Temperature_Average=(Temperature_Average*(Trigger_Num-1)+Temperature)/(float)Trigger_Num;
		Humidity_Old=Humidity;
		Humidity=(unsigned char)(Freq*2/45+10/9);
		if(Humidity_Max<Humidity)
		{
			Humidity_Max=Humidity;
		}
		Humidity_Average=(Humidity_Average*(Trigger_Num-1)+Humidity)/(float)Trigger_Num;
		Trigger_Time[0]=Time_Ctrl[0];
		Trigger_Time[1]=Time_Ctrl[1];
		Trigger_Time[2]=Time_Ctrl[2];
		if(Trigger_Num>=2&&Temperature_Old<Temperature&&Humidity_Old<Humidity)
		{
			Higher_Flag=1;		
		}else{
			Higher_Flag=0;
		}
				
	}
	break;
  }

  if (!(Seg_Slow_Down % 30))
  {
	Seg_Slow_Down += 1; // 继续加1
	if(Trigger_Flag)
	{
		//显示温湿度
		Seg_Buf[0]=16;
Seg_Buf[1]=10;
Seg_Buf[2]=10;
Seg_Buf[3]=(unsigned char)Temperature/10;
		Seg_Buf[4]=(unsigned char)Temperature%10;
		Seg_Buf[5]=11;
		Seg_Buf[6]=(Error_Flag)?17:Humidity/10;
		Seg_Buf[7]=(Error_Flag)?17:Humidity%10;
		Seg_Point[6]=0;
		return;
	}
	switch (Seg_Mode)
	{
	case 0:
Seg_Buf[0]=Time_Ctrl[0]/10;
Seg_Buf[1]=Time_Ctrl[0]%10;
Seg_Buf[2]=11;
Seg_Buf[3]=Time_Ctrl[1]/10;
Seg_Buf[4]=Time_Ctrl[1]%10;
Seg_Buf[5]=11;
Seg_Buf[6]=Time_Ctrl[2]/10;
Seg_Buf[7]=Time_Ctrl[2]%10;
Seg_Point[6]=0;

/*
Seg_Buf[0]=Freq/10000;
Seg_Buf[1]=Freq/1000%10;
Seg_Buf[2]=Freq/100%10;
Seg_Buf[3]=Freq/10%10;
Seg_Buf[4]=Freq%10;
*/
/*
if(Freq>=200&&Freq<=2000)
{
Humidity=(unsigned char)(Freq*2/45+10/9);
Seg_Buf[0]=Humidity/10000;
Seg_Buf[1]=Humidity/1000%10;
Seg_Buf[2]=Humidity/100%10;
Seg_Buf[3]=Humidity/10%10;
Seg_Buf[4]=Humidity%10;
}else{
Seg_Buf[0]=10;
Seg_Buf[1]=10;
Seg_Buf[2]=10;
Seg_Buf[3]=10;
Seg_Buf[4]=10;
Seg_Buf[5]=10;
Seg_Buf[6]=10;
Seg_Point[6]=0;
Seg_Buf[7]=10;
}*/


	  break;
	case 1:
switch(HuiXian_Mode)
{
case 0:
Seg_Buf[0]=12;
if(Trigger_Num){

Seg_Buf[1]=10;
Seg_Buf[2]=Temperature_Max/10;
Seg_Buf[3]=Temperature_Max%10;
Seg_Buf[4]=11;
Seg_Buf[5]=(unsigned char)Temperature_Average/10;
Seg_Buf[6]=(unsigned char)Temperature_Average%10;
Seg_Point[6]=1;
Seg_Buf[7]=(unsigned int)(Temperature_Average*10)%10;
}else{
Seg_Buf[1]=10;
Seg_Buf[2]=10;
Seg_Buf[3]=10;
Seg_Buf[4]=10;
Seg_Buf[5]=10;
Seg_Buf[6]=10;
Seg_Point[6]=0;
Seg_Buf[7]=10;

}

break;
case 1:
Seg_Buf[0]=13;
if(Trigger_Num){



Seg_Buf[1]=10;
Seg_Buf[2]=Humidity_Max/10;
Seg_Buf[3]=Humidity_Max%10;
Seg_Buf[4]=11;
Seg_Buf[5]=(unsigned char)Humidity_Average/10;
Seg_Buf[6]=(unsigned char)Humidity_Average%10;
Seg_Point[6]=1;
Seg_Buf[7]=(unsigned int)(Humidity_Average*10)%10;}

else{
Seg_Buf[1]=10;
Seg_Buf[2]=10;
Seg_Buf[3]=10;
Seg_Buf[4]=10;
Seg_Buf[5]=10;
Seg_Buf[6]=10;
Seg_Point[6]=0;
Seg_Buf[7]=10;
}

break;
case 2:
Seg_Buf[0]=14;

if(Trigger_Num){
Seg_Buf[1]=Trigger_Num/10;
Seg_Buf[2]=Trigger_Num%10;
Seg_Buf[3]=Trigger_Time[0]/10;
Seg_Buf[4]=Trigger_Time[0]%10;
Seg_Buf[5]=11;
Seg_Buf[6]=Trigger_Time[1]/10;
Seg_Buf[7]=Trigger_Time[1]%10;
Seg_Point[6]=0;}

else{
Seg_Buf[1]=10;
Seg_Buf[2]=10;
Seg_Buf[3]=10;
Seg_Buf[4]=10;
Seg_Buf[5]=10;
Seg_Buf[6]=10;
Seg_Point[6]=0;
Seg_Buf[7]=10;

}
break;
}
	  break;
	case 2:
Seg_Buf[0]=15;
Seg_Buf[1]=10;
Seg_Buf[2]=10;
Seg_Buf[3]=10;
Seg_Buf[4]=10;
Seg_Buf[5]=10;
Seg_Point[6]=0;
Seg_Buf[6]=Temperature_Value/10;
Seg_Buf[7]=Temperature_Value%10;
	  break;
	}
  }
}

// LED显示函数及其他显示内容
void Led_Proc(void)
{
  unsigned char i;
  
  ucLed[0]=(Seg_Mode==0)?1:0;
  ucLed[1]=(Seg_Mode==1)?1:0;
  ucLed[2]=(Trigger_Flag)?1:0;
  ucLed[3]=(Led_Blink_Flag)?1:0;
  ucLed[4]=(Error_Flag)?1:0;
  ucLed[5]=(Higher_Flag)?1:0;


}

void main(void)
{
  unsigned char i;
  System_Init();      // 关闭LED灯和蜂鸣器
  Set_Rtc(Time_Ctrl); // 初始化时间

  
  // 防止温度上电为85
   while (rd_temperature() == 85)
	 ;  
	  Timer0Init();  // 定时器0初始化
Timer1Init(); // 定时器1初始化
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


if(Temperature_Blink_Flag)
{
  // 以500ms的间隔闪烁
  if (++Timer_50Ms >= 50)
  {
	Timer_50Ms = 0;
	Led_Blink_Flag ^= 1;
  }
}else{
Led_Blink_Flag=0;
}

  
	// 以500ms的间隔闪烁
	if(Trigger_Flag==1){
	
	  if (++Timer_5000Ms >= 5000)
  {
	Timer_5000Ms = 0;
	 Trigger_Flag= 0;
  }
	}
	
	if(Clean_Trigger_Num_Timer_Flag)
	{
		Clean_Trigger_Num_Timer++;	
	}
	
		if(++Timer_1000Ms == 1000)
	{
		Timer_1000Ms = 0;
		TR0 = 0;
		Freq = TH0 << 8 | TL0;
		TH0 = TL0 = 0;
		TR0 = 1;
	}
	
	

}
