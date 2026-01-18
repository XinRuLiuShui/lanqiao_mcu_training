#include <STC15F2K60S2.H>
#include <STDIO.H>
#include <STRING.H>
#include <CTYPE.H>
#include "chaosheng.h"
#include "ds1302.h"
#include "iic.h"
#include "init.h"
#include "led.h"
#include "seg.h"
#include "uart.h"

#define UART_BUF_SIZE 10

xdata unsigned char Uart_Recv_Buf[UART_BUF_SIZE+1]={0};
unsigned char Uart_Recv_Index;
unsigned char Uart_Recv_Tick;
bit Uart_Rx_Flag;

unsigned char Seg_Buf[8]={16,16,16,16,16,16,16,16};
unsigned char Seg_Point[8];
unsigned char Seg_Pos;
unsigned char Seg_Slow_Down;
unsigned char Seg_Mode;//0-数据显示 1-参数设置
unsigned char Display_Mode;//0-时间 1-距离 2-数据
unsigned char Set_Mode;//0-采集时间 1-距离参数
unsigned char Mode;//0-触发 1-定时
unsigned char Record_Mode;

xdata unsigned char Led_Buf[8]={0};

unsigned char Time[3]={16,30,30};
unsigned char Distance;

xdata unsigned char Max_Distance=0;
xdata float Average_Distance=0;
xdata unsigned char Min_Distance=0;

xdata unsigned char Can_Shu_Time=2;
xdata unsigned char Can_Shu_Distance=20;

void Timer1Init(void)		//1毫秒@12.000MHz
{
	AUXR &= 0xBF;		//定时器时钟12T模式
	TMOD &= 0x0F;		//设置定时器模式
	TL1 = 0x18;		//设置定时初值
	TH1 = 0xFC;		//设置定时初值
	TF1 = 0;		//清除TF1标志
	TR1 = 1;		//定时器1开始计时
    ET1 = 1;                        //使能定时器1中断
    EA = 1;
}

void Seg_Proc(void)
{
    switch(Seg_Slow_Down)
    {
        case 200:
            Distance=Read_Distance();
        break;
    }

    if(!(Seg_Slow_Down%100))
    {
        switch(Seg_Mode)
        {
            case 0:
                switch(Display_Mode)
                {
                    case 0:
                        Seg_Buf[0]=Time[0]/10;
                        Seg_Buf[1]=Time[0]%10;
                        Seg_Buf[2]=17;
                        Seg_Buf[3]=Time[1]/10;
                        Seg_Buf[4]=Time[1]%10;
                        Seg_Buf[5]=17;
                        Seg_Buf[6]=Time[2]/10;
                        Seg_Buf[7]=Time[2]%10;
                    break;

                    case 1:
                        Seg_Buf[0]=21;
                        Seg_Buf[1]=Mode?15:12;
                        Seg_Buf[2]=16;
                        Seg_Buf[3]=16;
                        Seg_Buf[4]=16;
                        Seg_Buf[5]=(Distance<100)?16:Distance/100;
                        Seg_Buf[6]=(Distance<10)?16:Distance/10%10;
                        Seg_Buf[7]=Distance%10;
                    break;
                }
            break;

            case 1:
                switch(Set_Mode)
                {
                    case 0:
                        Seg_Buf[0]=24;
                        Seg_Buf[1]=(Set_Mode+1);
                        Seg_Buf[2]=16;
                        Seg_Buf[3]=16;
                        Seg_Buf[4]=16;
                        Seg_Buf[5]=16;
                        Seg_Buf[6]=Can_Shu_Time/10;
                        Seg_Buf[7]=Can_Shu_Time%10;
                    break;

                    case 1:
                        Seg_Buf[0]=24;
                        Seg_Buf[1]=(Set_Mode+1);
                        Seg_Buf[2]=16;
                        Seg_Buf[3]=16;
                        Seg_Buf[4]=16;
                        Seg_Buf[5]=16;
                        Seg_Buf[6]=Can_Shu_Distance/10;
                        Seg_Buf[7]=Can_Shu_Distance%10;
                    break;
                }
            break;
        }
    }
}

void Uart_Proc(void)
{
    if(Uart_Recv_Index==0)return;
    if(Uart_Recv_Tick>=10)
    {
        unsigned char len;
        xdata unsigned char temp_buf[UART_BUF_SIZE+1]={0};

        Led_Buf[0]=1;

        ES=0;
        len=Uart_Recv_Index;
        memcpy(temp_buf,Uart_Recv_Buf,len);
        ES=1;

        Uart_Rx_Flag=0;
        Uart_Recv_Tick=0;

        printf("temp_buf is %s\r\n",temp_buf);

        if(strncmp(temp_buf,"M1",2)==0)
        {
            Seg_Mode=0;
            printf("Seg_Mode is %bd\r\n",(Seg_Mode+1));
            printf("Send  DT to Display time \r\n");
            printf("Send  DD to Display Distance \r\n");
            printf("Send  Dd to Display data \r\n");
        }else if(strncmp(temp_buf,"M2",2)==0)
        {
            Seg_Mode=1;
            printf("Seg_Mode is %bd\r\n",(Seg_Mode+1));
            printf("Send  ST to Set time \r\n");
            printf("Send  SD to Set Distance \r\n");

        }else{
            switch(Seg_Mode)
            {
                case 0:
                    if(strncmp(temp_buf,"DT",2)==0)
                    {
                        Display_Mode=0;
                    }else if(strncmp(temp_buf,"DD",2)==0)
                    {
                        Display_Mode=1;
                    }else if(strncmp(temp_buf,"Dd",2)==0)
                    {
                        Display_Mode=2;
                    }else if(strncmp(temp_buf,"CM",2)==0)
                    {
                        Mode=0;
                    }else if(strncmp(temp_buf,"FM",2)==0)
                    {
                        Mode=1;
                    }else{
                        printf("ERROR\r\n");
                    }
                break;

                case 1:
                    if(strncmp(temp_buf,"ST",2)==0)
                    {
                        Set_Mode=0;
                        printf("Please Enter The Time Value\r\n");
                    }else if(strncmp(temp_buf,"SD",2)==0)
                    {
                        Set_Mode=1;
                        printf("Please Enter The Distance Value\r\n");
                    }else{
                        xdata unsigned char i=0;
                        xdata unsigned char temp=0;
                        while(i<len)
                        {
                            if(isdigit(temp_buf[i]))
                            {
                                temp=temp*10+(temp_buf[i]-'0');
                            }
                            i++;
                        }
                        switch(Set_Mode)
                        {
                            case 0:
                                Can_Shu_Time=temp;
                            break;

                            case 1:
                                Can_Shu_Distance=temp;
                            break;
                        }
                    }
                break;

            }
        }

        ES=0;
        Uart_Recv_Index=0;
        memset(Uart_Recv_Buf,0,UART_BUF_SIZE+1);
        ES=1;
    }
}

/* Timer1 interrupt routine */
void tm1_isr() interrupt 3
{
    Seg_Pos++;
    if(Seg_Pos>=8)
    {
        Seg_Pos=0;
    }

    Seg_Slow_Down++;
    if(Seg_Slow_Down>=250)
    {
        Seg_Slow_Down=0;
    }

    if(Uart_Rx_Flag)
    {
        Uart_Recv_Tick++;
    }

    Led_Disp(Seg_Pos,Led_Buf[Seg_Pos]);
    Seg_Disp(Seg_Pos,Seg_Buf[Seg_Pos],Seg_Point[Seg_Pos]);
}


/*----------------------------
UART 中断服务程序
-----------------------------*/
void Uart() interrupt 4
{
    if(RI)
    {
        RI=0;
        if(Uart_Recv_Index<UART_BUF_SIZE)
        {
            Uart_Recv_Buf[Uart_Recv_Index]=SBUF;
            Uart_Recv_Index++;
            Uart_Recv_Buf[Uart_Recv_Index]='\0';
            Uart_Rx_Flag=1;
            Uart_Recv_Tick=0;
        }else{
            printf("OVERFLOW!\r\n");
            Uart_Recv_Index=0;
            memset(Uart_Recv_Buf,0,UART_BUF_SIZE+1);
        }
    }
}



/* main program */
void main()
{
    System_Init();
    Set_Time(Time);
    Timer1Init();
    UartInit();
    while(1)
    {
        Read_Time(Time);
        Seg_Proc();
        Uart_Proc();
    }
}

