#include <STC15F2K60S2.H>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include "init.h"
#include "led.h"
#include "uart.h"
#include "iic.h"
#include "seg.h"
#include "chaosheng.h"
#include "key.h"

unsigned char Key_Slow_Down,Key_Value,Key_Down,Key_Up,Key_Old;
unsigned char Seg_Pos;
unsigned char ucLed[8] = {0,0,0,0,0,0,0,0};//Led显示数据存放数组
unsigned char Uart_Recv[10];//串口接收数据储存数组 默认10个字节 若接收数据较长 可更改最大字节数
unsigned char Uart_Recv_Index;//串口接收数组指针
unsigned char Seg_Buf[8] = {10,10,10,10,10,10,10,10};//数码管显示数据存放数组
unsigned char Seg_Point[8];
unsigned int Seg_Slow_Down;//数码管减速专用变量
unsigned char Seg_Mode;//0-坐标 1-速度 2-参数
unsigned char Move_State;//0-空闲 1-运行 2-等待

unsigned char R_10x=10;
signed char Speed_B=0;

unsigned int Timer_1000ms;
unsigned int Freq;

xdata float Light_Voltage;
unsigned char Distance;

unsigned int Destination_x;
unsigned int Destination_y;

// xdata unsigned int Now_x=0;
// xdata unsigned int Now_y=0;

xdata float Now_x=0;
xdata float Now_y=0;

xdata unsigned int Start_x=0;
xdata unsigned int Start_y=0;

// xdata unsigned int Already_Go=0;
// xdata unsigned int Need_To_Go=0;

xdata float Already_Go=0;
xdata float Need_To_Go=0;

unsigned char Uart_Recv_Tick; 
bit Uart_Rx_Flag;


float Speed;

unsigned char Distance;

unsigned char Move_Slow_Down;

xdata unsigned char Timer_100ms=0;

xdata unsigned int Timer_3000ms=0;

xdata unsigned int Timer=0;

bit canshu_flag;//0-R参数 1-B参数
bit can_move_flag;//接收到目标地址之后，置1，表示按下
bit encounter_barrier_flag;//1-为遇到障碍
bit no_barrier;//1-为无障碍
bit Arrived_Destination;//1-到达目的地
bit blink_flag;
bit day_or_night;//0-日 1-晚
bit in_flag;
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
          if(can_move_flag==1)
          {
            can_move_flag=0;
            Move_State=1;
          }
          printf("Move_State is %bd\r\n",Move_State);
          return;
        }

        if (Move_State==2)
        {
          if(no_barrier==1)
          {
            no_barrier=0;
            Move_State=1;
          }
          printf("Move_State is %bd\r\n",Move_State);
          return;
        }

        if (Move_State==1)
        {                     
            Move_State=2;    
            printf("Move_State is %bd\r\n",Move_State);  
            return;    
        }

        
      break;

      case 8:
        // ucLed[0]^=1;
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

void Seg_Proc()
{
    switch (Seg_Slow_Down)
    {
        case 200:
          if (Move_State==1)
          {
            Light_Voltage=(Ad_Read(0x01)/51.0);
            if (Light_Voltage>1.2)
            {
              day_or_night=0;
            }else{
              day_or_night=1;
            }            
          }
          
            
            // printf("Light_Voltage is %f\r\n",Light_Voltage);
            Distance=Read_Distance();
            // printf("Distance is %bd\r\n",Distance);

            if (Move_State==1)
            {
              if (Distance<30)
              {
                // encounter_barrier_flag=1;
                Move_State=2;
              }             
            }

            if (Move_State==2)
            {
              if (Distance>=30)
              {
                no_barrier=1;
              }             
            }
            
        break;
    }

    if(!(Seg_Slow_Down%30))
    {
      Seg_Point[2]=0;
      Seg_Point[6]=0;
      switch(Seg_Mode)
      {
        case 0:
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
            Seg_Buf[2]=(unsigned int)(Now_x)/10%10;
            Seg_Buf[3]=(unsigned int)(Now_x)%10;
            Seg_Buf[4]=18;
            Seg_Buf[5]=Now_y/100;
            Seg_Buf[6]=(unsigned int)(Now_y)/10%10;
            Seg_Buf[7]=(unsigned int)(Now_y)%10;
          }
          
            

            // Seg_Buf[0]=Distance/10000;
            // Seg_Buf[1]=Distance/1000%10;
            // Seg_Buf[2]=Distance/100%10;
            // Seg_Buf[3]=Distance/10%10;
            // Seg_Buf[4]=Distance%10;
        break;

        case 1:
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
            unsigned char i;
            Seg_Buf[0]=15;
            Seg_Buf[1]=3;
            Seg_Buf[2]=10;
            
            Seg_Buf[3]=Distance/10000;
            Seg_Buf[4]=Distance/1000%10;
            Seg_Buf[5]=Distance/100%10;
            Seg_Buf[6]=Distance/10%10;
            Seg_Buf[7]=Distance%10;
          }

          
            
            // Seg_Buf[0]=Freq/10000;
            // Seg_Buf[1]=Freq/1000%10;
            // Seg_Buf[2]=Freq/100%10;
            // Seg_Buf[3]=Freq/10%10;
            // Seg_Buf[4]=Freq%10;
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

void Uart_Proc()
{  

    if (Uart_Recv_Index == 0)return; 
        
    
    if (Uart_Recv_Tick >= 10)
    {
        Uart_Recv_Tick = 0;
        Uart_Rx_Flag = 0;

        // if(Move_State==0)
        // {
        //     if(Uart_Recv[0]=='(')
        //     {
        //         unsigned char i=0;
        //         bit num_flag=0;
        //         Destination_x=0;Destination_y=0;
        //         while (Uart_Recv[i]!=')')
        //         {
        //             if(Uart_Recv[i]>='0'&&Uart_Recv[i]<='9')
        //             {
        //                 if(num_flag)
        //                 {
        //                     Destination_y=Destination_y*10+(Uart_Recv[i]-'0');
        //                 }else{
        //                     Destination_x=Destination_x*10+(Uart_Recv[i]-'0');
        //                 }
        //             }

        //             if (Uart_Recv[i]==',')
        //             {
        //                 num_flag=1;
        //             }

        //             i++;
        //         }
        //             // can_start_flag=1;
        //             printf("Got it\r\n");
        //     }
                    
        // }
        
          if(Uart_Recv[0]=='(')
          {
              unsigned char i=0;
              unsigned char a=0;
              xdata unsigned int aim_x,aim_y;
              bit num_flag=0;
              aim_x=0;aim_y=0;
              // printf("Uart_Recv_Index is %bd\r\n",Uart_Recv_Index);

              // for ( a = 0; a < Uart_Recv_Index; a++)
              // {
              //   printf("Uart_Recv[%bd] is %c\r\n",a,Uart_Recv[a]);
              // }
              
              while (Uart_Recv[i]!=')')
              {
                  if(Uart_Recv[i]>='0'&&Uart_Recv[i]<='9')
                  {
                      if(num_flag)
                      {
                          aim_y=aim_y*10+(Uart_Recv[i]-'0');
                      }else{
                          aim_x=aim_x*10+(Uart_Recv[i]-'0');
                      }
                  }

                  if (Uart_Recv[i]==',')
                  {
                      num_flag=1;
                  }

                  i++;
              }

              if (num_flag!=1||Uart_Recv[Uart_Recv_Index-1]!=')')
              {
                printf("Error\r\n");
                memset(Uart_Recv, 0, 10); // 清空接收数据
                Uart_Recv_Index = 0;
                return;
              }
              

              if (Move_State!=0)
              {
                printf("Busy\r\n");
              }else{
                Destination_x=aim_x;
                Destination_y=aim_y;
                can_move_flag=1;
                printf("Got it\r\n");
              }                                
          }else

          if(strcmp(Uart_Recv, "?") == 0) 
          {
            switch(Move_State)
            {
              case 0:
                printf("Idle\r\n");
              break;

              case 1:
                printf("Busy\r\n");
              break;

              case 2:
                printf("Wait\r\n");
              break;
            }
          }else

          if(strcmp(Uart_Recv, "#") == 0)
          {
            printf("(%f,%f)\r\n",Now_x,Now_y);
          } else{
            printf("Error\r\n");
          }
                   
        
        memset(Uart_Recv, 0, 10); // 清空接收数据
        Uart_Recv_Index = 0;
    }
}

void Move_Proc(void)
{
  if(Move_Slow_Down)return;
  Move_Slow_Down=1;

  // if(in_flag==0)
  // {
  //   in_flag=1;
  // }else{
  //   in_flag=0;
  //   printf("the time is %dms",Timer);
  //   Timer=0;
  // }

  if (Move_State==1)
  {
    xdata float p;
    Need_To_Go=sqrt((pow(((float)(Destination_y)-Start_y),2)+pow(((float)(Destination_x)-Start_x),2)));
    Already_Go+=Speed/5.0;
    p=((float)(Already_Go)/(float)(Need_To_Go));
    Now_x=p*Destination_x+Start_x;
    Now_y=p*Destination_y+Start_y;
    if (Already_Go>=Need_To_Go)
    {
      Now_x=Destination_x;Start_x=Destination_x;
      Now_y=Destination_y;Start_y=Destination_y;
      Already_Go=0;
      Arrived_Destination=1;
      Move_State=0;
    }
    // printf("***********************\r\n");

    // printf("(-1)2 is %f\r\n",pow((-1),2));
    printf("Speed is %f\r\n",Speed);
    printf("the distance every 200ms go %f\r\n",Speed/5.0);   
    printf("Need_To_Go is %f\r\n",Need_To_Go);
    printf("Already_Go is %f\r\n",Already_Go);
    printf("p is %f\r\n",p);
    printf("Start_x is %d\r\n",Start_x);
    printf("Start_y is %d\r\n",Start_y);
    printf("Now_x is %f\r\n",Now_x);
    printf("Now_y is %f\r\n",Now_y);
    printf("***********************\r\n");
    
  }
  
}

void Led_Proc(void)
{
  switch(Move_State)
  {
    case 0:
      ucLed[0]=0;
      ucLed[1]=0;
    break;

    case 1:
      ucLed[0]=1;
      ucLed[1]=day_or_night?1:0;
    break;

    case 2:
      ucLed[0]=blink_flag?1:0;
      ucLed[1]=0;
    break;
  }
  
  ucLed[2]=Arrived_Destination?1:0;
}


void Timer1Server() interrupt 3
{  
    Key_Slow_Down++;
    if(Key_Slow_Down==10)Key_Slow_Down=0;

    Seg_Pos++;
    if(Seg_Pos==8)Seg_Pos=0;

    Seg_Slow_Down++;
    if(Seg_Slow_Down==500)Seg_Slow_Down=0;
    
    Move_Slow_Down++;
    if(Move_Slow_Down==200)Move_Slow_Down=0;

    if (Move_State==2)
    {
      Timer_100ms++;
      if(Timer_100ms==100)
      {
        Timer_100ms=0;
        blink_flag^=1;
      }
    }else{
      Timer_100ms=0;
      blink_flag=0;
    }
    
    if (Arrived_Destination)
    {
      Timer_3000ms++;
      if(Timer_3000ms>=3000)
      {
        Timer_3000ms=0;
        Arrived_Destination=0;
      }
    }
    
    if(++Timer_1000ms>=1000)
    {
        Timer_1000ms=0;
        Freq=((TH0<<8)|TL0);
        TH0=0;TL0=0;
        Speed=(((3.14*Freq*((float)(R_10x/10.0)))/100.0)+Speed_B);
    }

    if (in_flag)
    {
      Timer++;
    }
    
    if(Uart_Rx_Flag == 1)
    {
        Uart_Recv_Tick++;
    }
        

    Led_Disp(Seg_Pos,ucLed[Seg_Pos]); 
    Seg_Disp(Seg_Pos, Seg_Buf[Seg_Pos], Seg_Point[Seg_Pos]);

}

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
            memset(Uart_Recv,0,10);
        }
    }
}

void main()
{
    System_Init();
    Timer0Init();
    Timer1Init();
    UartInit();
	while (1)
	{
        Key_Proc();
        Led_Proc();
        Seg_Proc();
        Uart_Proc();
        Move_Proc();
	}
}
