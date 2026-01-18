#include <STC15F2K60S2.H>
#include "init.h"
#include "led.h"
#include "uart.h"
#include "ds1302.h"
#include "iic.h"
#include "seg.h"
#include "onewire.h"
#include "chaosheng.h"
#include "key.h"
#include <string.h>
#include <stdio.h>
#include <math.h>
unsigned char Key_Slow_Down,Key_Value,Key_Down,Key_Up,Key_Old;
idata unsigned char Seg_Pos;
idata unsigned char ucLed[8] = {0,0,0,0,0,0,0,0};//Led显示数据存放数组
idata unsigned char Uart_Recv[10];//串口接收数据储存数组 默认10个字节 若接收数据较长 可更改最大字节数
idata unsigned char Uart_Recv_Index;//串口接收数组指针

/* 串口数据 */
idata unsigned char Uart_Recv_Tick;     // 串口接收时间标志
bit Uart_Rx_Flag;
idata unsigned char Uart_Slow_Down;//串口减速专用变量



unsigned char Seg_Buf[8] = {10,10,10,10,10,10,10,10};//数码管显示数据存放数组
idata unsigned char Seg_Point[8];
idata unsigned int Seg_Slow_Down;//数码管减速专用变量

xdata unsigned char Seg_Mode;//0-坐标 1-速度 2-参数
bit canshu_flag;//0-R参数 1-B参数

xdata unsigned char Move_State;//0-空闲 1-运行 2-等待

idata unsigned int Destination_x;
idata unsigned int Destination_y;

idata unsigned int Now_x;
idata unsigned int Now_y;


xdata unsigned int x;
xdata unsigned int y;

idata float Voltage;


unsigned char Distance;

idata unsigned int Timer_1000ms;
idata unsigned int Freq;

idata float Speed;

xdata unsigned char R_10x=10;
xdata signed char Speed_B=0;

bit can_start_flag;
bit encounter_zuai_flag;
bit zuai_out;

idata unsigned int need_to_go_xy;
idata unsigned int already_go_xy;
idata unsigned char Timer_200ms=0;

void Timer0Init(void)		//1毫秒@12.000MHz
{
	AUXR &= 0x7F;		//定时器时钟12T模式
	TMOD &= 0xF0;		//设置计数器模式
  TMOD |= 0x05;
	TL0 = 0x00;		//设置定时初值
	TH0 = 0x00;		//设置定时初值
	TF0 = 0;		//清除TF0标志
	TR0 = 1;		//定时器0开始计时
}


void Key_Proc()
{
  if(Key_Slow_Down)return;
    Key_Slow_Down=1;
    
    Key_Value=Read_Key();
    Key_Down=Key_Value&(Key_Value^Key_Old);
    Key_Up=~Key_Value&(Key_Value^Key_Old);
    Key_Old=Key_Value;

    switch(Key_Down)
    {
      case 4:
        if (Move_State==0)
        {
          if(can_start_flag==1)
          {
            can_start_flag=0;
            Move_State=1;
          }
        }
        
        if (Move_State==1)
        {
          Move_State=2;
        }

        if (Move_State==2)
        {
          if(zuai_out==1)
          {
            zuai_out=0;
            Move_State=1;;
          }          
        }
      break;

      case 5:
        if (Move_State==0)
        {
          Now_x=0;
          Now_y=0;
        }
      break;

      case 8:
        Seg_Mode++;
        if (Seg_Mode==3)
        {
          Seg_Mode=0;
        }        
      break;

      case 9:
        if (Seg_Mode==2)
        {
          canshu_flag^=1;
        }                     
      break;        
      
      case 12:
      if (Seg_Mode==2)
      {
        if (canshu_flag==0)
        {
          R_10x+=1;
          if (R_10x>=21)
          {
            R_10x=20;
          }          
        }
        
        if (canshu_flag==1)
        {
          Speed_B+=5;
          if (Speed_B>=95)
          {
            Speed_B=90;
          }          
        } 
      }                     
      break;   

      case 13:
      if (Seg_Mode==2)
      {
        if (canshu_flag==0)
        {
          R_10x-=1;
          if (R_10x<=9)
          {
            R_10x=10;
          }          
        }
        
        if (canshu_flag==1)
        {
          Speed_B-=5;
          if (Speed_B<=-95)
          {
            Speed_B=-90;
          }          
        } 
      }                     
      break; 

    }
}

/* 信息处理函数 */
void Seg_Proc()
{
    // if(Seg_Slow_Down<500) return;
    // Seg_Slow_Down = 0;//数码管减速程序
    unsigned char i;
  switch (Seg_Slow_Down)
  {
    case 200:
      Voltage=(Ad_Read(0x01)/51.0);
      Distance=Read_Distance();
      if(Move_State==1&&Distance<30)
      {
        Move_State=2;
      }
      if(Move_State==2&&Distance>=30)
      {
        zuai_out=1;
      }
    break;
  }

  if(!(Seg_Slow_Down%30))
  {
    switch (Seg_Mode)
    {

      case 0:
        Seg_Point[2]=0;
        if (Move_State==1||Move_State==2)
        {
          Seg_Buf[0]=20;
          Seg_Buf[1]=Destination_x/100;
          Seg_Buf[2]=Destination_x/10%10;
          Seg_Buf[3]=Destination_x%10;
          Seg_Buf[4]=18;
          Seg_Buf[5]=Destination_y/100;
          Seg_Buf[6]=Destination_y/10%10;
          Seg_Buf[7]=Destination_y%10;
        }
        
        if (Move_State==0)
        {
          Seg_Buf[0]=20;
          Seg_Buf[1]=Now_x/100;
          Seg_Buf[2]=Now_x/10%10;
          Seg_Buf[3]=Now_x%10;
          Seg_Buf[4]=18;
          Seg_Buf[5]=Now_y/100;
          Seg_Buf[6]=Now_y/10%10;
          Seg_Buf[7]=Now_y%10;
        }        
      break;

    case 1:
      Seg_Point[6]=0;
      if (Move_State==1)
      {
        Seg_Buf[0]=15;
        Seg_Buf[1]=1;
        Seg_Buf[2]=10;
        Seg_Buf[3]=Speed/1000;
        Seg_Buf[4]=((unsigned int)(Speed))/100%10;
        Seg_Buf[5]=((unsigned int)(Speed/10))%10;
        Seg_Buf[6]=((unsigned int)(Speed))%10;
        Seg_Point[6]=1;
        Seg_Buf[7]=((unsigned int)(Speed*10))%10;
      }
      
      if (Move_State==0)
      {
        unsigned char i;
        Seg_Buf[0]=15;
        Seg_Buf[1]=2;
        Seg_Buf[2]=10;
        
        for ( i = 3; i < 8; i++)
        {
          Seg_Buf[i]=18;
        }
      }

      if (Move_State==2)
      {
        Seg_Buf[0]=15;
        Seg_Buf[1]=3;
        Seg_Buf[2]=10;
        Seg_Buf[3]=Distance/10000;
        Seg_Buf[4]=Distance/1000%10;
        Seg_Buf[5]=Distance/100%10;
        Seg_Buf[6]=Distance/10%10;
        Seg_Buf[7]=Distance%10;
      }      
    break;

    case 2:
      Seg_Point[6]=0;

      Seg_Buf[0]=17;
      Seg_Buf[1]=10;

      Seg_Buf[2]=R_10x/10;
      Seg_Point[2]=1;
      Seg_Buf[3]=R_10x%10;

      Seg_Buf[4]=10;
      if (Speed_B<0)
      {
        unsigned char temp=-Speed_B;
        Seg_Buf[5]=18;
        
        Seg_Buf[6]=temp/10;
        Seg_Buf[7]=temp%10;
      }else{
        Seg_Buf[5]=10;
        Seg_Buf[6]=Speed_B/10;
        Seg_Buf[7]=Speed_B%10;
      }
      
    break;
    }
  }
}


/* 其他显示函数 */
void Led_Proc()
{
  
  
}

void Move_Proc()
{
  float p;
  if(Timer_200ms)return;
  Timer_200ms=1;
  if (Move_State==1)
  {
    if(Speed>0)
    {
      need_to_go_xy=sqrt(pow((Destination_x-x),2)+pow(Destination_y-y,2));
      already_go_xy+=(Speed/5.0);
      p=already_go_xy/need_to_go_xy;
      Now_x+=p*(Destination_x-Now_x);
      Now_y+=p*(Destination_y-Now_y);

      if(already_go_xy>=need_to_go_xy)
      {
        Move_State=0;
        x=Now_x;
        y=Now_y;
      }
    }
  }
  
  
}

/* 串口处理函数 */
void Uart_Proc()
{  
  unsigned char i;

  if (Uart_Recv_Index == 0)
    return; // 无数据，直接返回
    
  if (Uart_Recv_Tick >= 10)
  { 
    // 若接收超时，对数据读取，清空缓存区
    Uart_Recv_Tick = 0;
    Uart_Rx_Flag = 0;

    // for (i = 0; i < 15; i++) {
    //   printf("Uart_Recv[%bd] is %c \r\n ",i,Uart_Recv[i]);
    //   }

    // 解析命令

    if(Move_State==0)
    {
      // if(strcmp(Uart_Recv, "SETHOUR") == 0) 
      // {      
      //   SettingMode = 1; // 进入设置小时模式
      //   printf("Uart_Recv_Index is %bd\r\n",Uart_Recv_Index);
      // } 
      if(Uart_Recv[0]=='(')
      {
        unsigned char i=0;
        bit num_flag=0;
        while (Uart_Recv[i]!=')')
        {
          if(Uart_Recv[i]>='0'&&Uart_Recv[i]<='9')
          {
            if(num_flag)
            {
              Destination_y=Destination_y*10+(Uart_Recv[i]-'0');
            }else{
              Destination_x=Destination_x*10+(Uart_Recv[i]-'0');
            }
          }
          if (Uart_Recv[i]==',')
          {
            num_flag=1;
          }
          i++;
        }
        can_start_flag=1;
        printf("Got it");
      }
                    
    }

  if(strcmp(Uart_Recv, "?") == 0) 
  {
    // ucLed[1]^=1;
    switch (Move_State)
    {
      case 0:
        printf("Idle");
      break;

      case 1:
        printf("Busy");
      break;

      case 2:
        printf("Wait");
      break;    
    }
  } 

  if(strcmp(Uart_Recv, "#") == 0) 
  {
     printf("(%hd,%hd)",Now_x,Now_y);
  }
  
    memset(Uart_Recv, 0, 10); // 清空接收数据
    Uart_Recv_Index = 0;
    // for (i = 0; i < 15; i++) {
    //   printf("Uart_Recv[%bd] is %c \r\n ",i,Uart_Recv[i]);
    //   }
  }
}

/* 定时器1中断初始化函数 */
void Timer1Init(void)		//1毫秒@12.000MHz
{
	AUXR &= 0xBF;		//定时器时钟12T模式
	TMOD &= 0x0F;		//设置定时器模式
	TL1 = 0x18;		//设置定时初值
	TH1 = 0xFC;		//设置定时初值
	TF1 = 0;		//清除TF1标志
	TR1 = 1;		//定时器1开始计时
  ET1 = 1;    //定时器中断0打开
	EA = 1;     //总中断打开
}



/* 定时器0中断服务函数 */
void Timer1Server() interrupt 3
{  
  Seg_Pos++;
  if(Seg_Pos==8)Seg_Pos=0;
	Uart_Slow_Down++;
  Seg_Slow_Down ++;
  if(Seg_Slow_Down==500)Seg_Slow_Down=0;
  Led_Disp(Seg_Pos,ucLed[Seg_Pos]); 
  Seg_Disp(Seg_Pos, Seg_Buf[Seg_Pos], Seg_Point[Seg_Pos]);

  if(++Timer_1000ms>=1000)
  {
    // unsigned char temp;
    // TR0=0;
    Timer_1000ms=0;
    // Freq=(((TH0<<8)|TL0)+(jiaozhun_Ctrl*100));   
    Freq=((TH0<<8)|TL0);
    TH0=0;TL0=0;
    // TR0=1;
    Speed=(((3.14*Freq*((float)(R_10x/10.0)))/100.0)+B);
  }

  if(Uart_Rx_Flag == 1)
    Uart_Recv_Tick ++;

    if(++Timer_200ms>=200)
    {
    // unsigned char temp;
    // TR0=0;
    Timer_200ms=0;
    }

}
/* 串口1中断服务函数 */
void Uart1Server() interrupt 4
{
    if(RI == 1) //串口接收数据
    {
      RI = 0;
      Uart_Rx_Flag = 1; // 标记有完整命令
      Uart_Recv_Tick = 0;

        Uart_Recv[Uart_Recv_Index] = SBUF;
        Uart_Recv_Index++;

        if(Uart_Recv_Index>10)
        {
            Uart_Recv_Index = 0;
            memset(Uart_Recv,0,15);
        }
    }
}

/* Main */
void main()
{
	System_Init();
	Timer0Init();
  Timer1Init();
	UartInit();

	while (1)
	{
    Key_Proc();
		// Led_Proc();
		// Uart_Proc();
    Seg_Proc();
    // Seg_Buf[0]=2;
    Move_Proc();
	}
}