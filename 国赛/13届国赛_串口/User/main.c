#include <STC15F2K60S2.H>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include "init.h"
#include "uart.h"
#include "iic.h"
#include "seg.h"
#include "led.h"
#include "chaosheng.h"


#define UART_BUF_SIZE 10 // 缓冲区大小（含终止符需定义为 11）

unsigned char Uart_Recv[UART_BUF_SIZE+1];//串口接收数据储存数组 默认10个字节 若接收数据较长 可更改最大字节数
unsigned char Uart_Recv_Index;//串口接收数组指针
unsigned char Uart_Recv_Tick; 
bit Uart_Rx_Flag;

unsigned char Seg_Pos;
unsigned char Seg_Buf[8] = {10,10,10,10,10,10,10,10};//数码管显示数据存放数组
unsigned char Seg_Point[8];
unsigned char ucLed[8] = {0,0,0,0,0,0,0,0};//Led显示数据存放数组
unsigned int Seg_Slow_Down;//数码管减速专用变量
unsigned char Seg_Mode;//0-频率界面 1-湿度界面 2-测距界面 3-参数界面 

unsigned int Timer_1000ms;
unsigned int Freq;

float R_Voltage;
unsigned char Humidity;

unsigned char Distance;


unsigned char canshu_Freq_10x=90;//1.0kHz - 12.0kHz
unsigned char canshu_Humidity=40;//10% - 60%
unsigned char canshu_Distance_10x=6;//0.1m - 1.2m
unsigned char canshu_mode;//0-设置频率参数 1-设置湿度参数 2-设置距离参数

xdata float Output_Voltage=0;

xdata unsigned char Timer_100ms;

xdata unsigned char Relay_Times=0;

bit Uart_Buffer_Overflow;
bit Start_Set_Parameter;
bit Blink_flag;
bit Relay_flag;
bit Relay_old_flag;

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



void Seg_Proc(void)
{
    switch(Seg_Slow_Down)
    {
        case 200:
            Relay_old_flag=Relay_flag;
            Distance=Read_Distance();
            if(Distance>(canshu_Distance_10x*10))
            {
                Relay_flag=1;
            }else{
                Relay_flag=0;
            }
            if(Relay_old_flag==0&&Relay_flag==1)
            {
                Relay_Times++;
                Write_EEPROM(&Relay_Times,0,1);
            }

            Ad_Read(0x03);
            R_Voltage=(Ad_Read(0x03)/51.0);
            Humidity=R_Voltage*20.0;
            if(Humidity>99)
            {
                Humidity=99;
            }

            if(Humidity<=1)
            {
                Output_Voltage=1;
            }else if(Humidity>=80)
            {
                Output_Voltage=5;
            }else{
                Output_Voltage=((Humidity-canshu_Humidity)/(80-canshu_Humidity)*4.0)+1;
            }
        break;
    }

    if (!(Seg_Slow_Down%100))
    {
        Seg_Point[6]=0;
        switch(Seg_Mode)
        {
            case 0:
                Seg_Buf[0]=16;
                Seg_Buf[1]=10;
                Seg_Buf[2]=Freq/100000;
                Seg_Buf[3]=Freq/10000%10;
                Seg_Buf[4]=Freq/1000%10;
                Seg_Buf[5]=Freq/100%10;
                Seg_Buf[6]=Freq/10%10;
                Seg_Buf[7]=Freq%10;
            break;

            case 1:
                Seg_Buf[0]=19;
                Seg_Buf[1]=10;
                Seg_Buf[2]=10;
                Seg_Buf[3]=10;
                Seg_Buf[4]=10;
                Seg_Buf[5]=10;
                Seg_Buf[6]=Humidity/10;
                Seg_Buf[7]=Humidity%10;
            break;

            case 2:
                Seg_Buf[0]=11;
                Seg_Buf[1]=10;
                Seg_Buf[2]=10;
                Seg_Buf[3]=10;
                Seg_Buf[4]=10;
                Seg_Buf[5]=Distance/100;
                Seg_Buf[6]=Distance/10%10;
                Seg_Buf[7]=Distance%10;
            break;

            case 3:
                switch(canshu_mode)
                {
                    case 0:
                        Seg_Buf[0]=17;
                        Seg_Buf[1]=1;
                        Seg_Buf[2]=10;
                        Seg_Buf[3]=10;
                        Seg_Buf[4]=10;
                        Seg_Buf[5]=canshu_Freq_10x/100;
                        Seg_Buf[6]=canshu_Freq_10x/10%10;
                        Seg_Point[6]=1;
                        Seg_Buf[7]=canshu_Freq_10x%10;
                    break;

                    case 1:
                        Seg_Buf[0]=17;
                        Seg_Buf[1]=2;
                        Seg_Buf[2]=10;
                        Seg_Buf[3]=10;
                        Seg_Buf[4]=10;
                        Seg_Buf[5]=10;
                        Seg_Buf[6]=canshu_Humidity/10;
                        Seg_Buf[7]=canshu_Humidity%10;
                    break;

                    case 2:
                        Seg_Buf[0]=17;
                        Seg_Buf[1]=2;
                        Seg_Buf[2]=10;
                        Seg_Buf[3]=10;
                        Seg_Buf[4]=10;
                        Seg_Buf[5]=10;
                        Seg_Buf[6]=canshu_Distance_10x/10;
                        Seg_Point[6]=1;
                        Seg_Buf[7]=canshu_Distance_10x%10;
                    break;
                }
            break;
        }
    }
}

void handleFMCommand();
void handleHMCommand();
void handleDMCommand();
void handlePMCommand();
void handleSegMode1(const char *recv_buf,unsigned char recv_len);
void handleSegMode3(const char *recv_buf,unsigned char recv_len);
void parseAndSetParameter(const char *recv_buf,unsigned char recv_len);

void Uart_Proc(void)
{  
    unsigned char recv_len=Uart_Recv_Index;
    xdata char recv_buf[UART_BUF_SIZE + 1];

    if (Uart_Buffer_Overflow) 
    {
        printf("Error: UART buffer overflow!\r\n");
        Uart_Buffer_Overflow = 0;  // 清除标志
    }

    
    ES = 0;  // 仅禁用串口中断
    strncpy(recv_buf, Uart_Recv, UART_BUF_SIZE);
    recv_buf[recv_len] = '\0';
    ES = 1;  // 恢复串口中断

    if(Uart_Recv_Index==0)return;
    if(Uart_Recv_Tick>=10)
    {
        Uart_Recv_Tick=0;
        Uart_Rx_Flag=0;

        // 4. 统一处理命令解析
        // if (strcmp(recv_buf, "RESET") == 0) {
        //     handleResetCommand();
        // } else 
        if (strcmp(recv_buf, "FM") == 0) {
            handleFMCommand();
        } else if (strcmp(recv_buf, "HM") == 0) {
            handleHMCommand();
        } else if (strcmp(recv_buf, "DM") == 0) {
            handleDMCommand();
        } else if (strcmp(recv_buf, "PM") == 0) {
            handlePMCommand();
        } else if (Seg_Mode == 1) {
            handleSegMode1(recv_buf,recv_len);
        } else if (Seg_Mode == 3) {
            handleSegMode3(recv_buf,recv_len);
        }        

        // 清空接收缓冲区（原子操作）
        ES = 0;
        Uart_Recv_Index = 0;
        memset(Uart_Recv, 0, UART_BUF_SIZE);
        ES = 1;
    }

}

// 处理 FM 命令
void handleFMCommand() {
    Seg_Mode=0;
    printf("Frequency mode\r\n");
}

// 处理 HM 命令
void handleHMCommand() {
    Seg_Mode=1;
    printf("Humidity mode\r\n");
}

// 处理 DM 命令
void handleDMCommand() {
    Seg_Mode=2;
    printf("Distance mode\r\n");
}

// 处理 PM 命令
void handlePMCommand() {
    Seg_Mode = 3;
    canshu_mode = 0;
    printf("Please enter the parameters you want to set\r\n");
    printf("SF:Set Frequency\r\nSH:Set Humidity\r\nSD:Set distance\r\n");
}

// 处理 Seg_Mode=1 的参数设置
void handleSegMode1(const char *recv_buf,unsigned char recv_len)
{
    if (strcmp(recv_buf, "ClEAN") == 0) {
        Relay_Times = 0;
        Write_EEPROM(&Relay_Times,0,1);
    } 
}

// 处理 Seg_Mode=3 的参数设置
void handleSegMode3(const char *recv_buf,unsigned char recv_len)
{
    if (strcmp(recv_buf, "SF") == 0) {
        canshu_mode = 0;
        Start_Set_Parameter = 1;
        printf("Please Enter The Frequency value(1.0 to 12.0)\r\n");
    } else if (strcmp(recv_buf, "SH") == 0) {
        canshu_mode = 1;
        Start_Set_Parameter = 1;
        printf("Please Enter The Humidity value(10 to 60)\r\n");
    } else if (strcmp(recv_buf, "SD") == 0) {
        canshu_mode = 2;
        Start_Set_Parameter = 1;
        printf("Please Enter The distance value(0.1 to 1.2)\r\n");
    }else if (Start_Set_Parameter) {
        parseAndSetParameter(recv_buf,recv_len);
        Start_Set_Parameter = 0;
    }
}

// 解析并设置参数
void parseAndSetParameter(const char *recv_buf,unsigned char recv_len)
{

    unsigned char i=0;
    unsigned char temp=0;
    switch(canshu_mode)
    {
        case 0:
            printf("recv_buf is %s\r\n",recv_buf);
            printf("recv_len is %bd\r\n",recv_len);
            while(i<recv_len)
            {
                if(isdigit(recv_buf[i]))
                {
                    temp=temp*10+(recv_buf[i]-'0');
                }
                i++;
            }
            if(temp<10||temp>120) {
                printf("Frequency value out of range!\r\n");
            }else{
                canshu_Freq_10x=temp;
            }
            printf("canshu_Freq_10x is %bd\r\n",canshu_Freq_10x);
        break;

        case 1:
            while(i<recv_len)
            {
                if(isdigit(recv_buf[i]))
                {
                    temp=temp*10+(recv_buf[i]-'0');
                }
                i++;
            }
            if(temp<10||temp>60) {
                printf("Humidity value out of range!\r\n");
            }else{
                canshu_Humidity=temp;
            }
        break;

        case 2:
            while(i<recv_len)
            {
                if(isdigit(recv_buf[i]))
                {
                    temp=temp*10+(recv_buf[i]-'0');
                }
                i++;
            }
            if(temp<1||temp>12) {
                printf("Distance value out of range!\r\n");
            }else{
                canshu_Distance_10x=temp;
            }
        break;
    }
}

void Led_Proc(void)
{
    DA_Write(Output_Voltage*51.0);
    Relay(Relay_flag);
    ucLed[0]=(Seg_Mode==0)?Blink_flag:0;
    ucLed[1]=(Seg_Mode==1)?Blink_flag:0;
    ucLed[2]=(Seg_Mode==2)?Blink_flag:0;

    ucLed[3]=(Freq>(canshu_Freq_10x*100))?1:0;
    ucLed[4]=(Humidity>canshu_Humidity)?1:0;
    ucLed[5]=(Distance>(canshu_Distance_10x*10))?1:0;
}
void Uart1Server() interrupt 4
{
    if(RI == 1) //串口接收数据
    {

        RI = 0;
        Uart_Rx_Flag = 1; // 标记有完整命令
        Uart_Recv_Tick = 0;

        if(Uart_Recv_Index<UART_BUF_SIZE)
        {
            Uart_Recv[Uart_Recv_Index] = SBUF;
            Uart_Recv_Index++;
            Uart_Recv[Uart_Recv_Index]='\0';
        }else{
            Uart_Buffer_Overflow = 1;               // 标记溢出
            Uart_Recv_Index = 0;                    // 重置索引，准备接收新数据
            memset(Uart_Recv, 0, UART_BUF_SIZE + 1); // 清空缓冲区（可选）
        }
    }
}


void Timer1Server() interrupt 3
{  
    Seg_Pos++;
    if(Seg_Pos==8)Seg_Pos=0;

    Seg_Slow_Down++;
    if(Seg_Slow_Down>=500)Seg_Slow_Down=0;
    
    if(++Timer_1000ms>=1000)
    {
        Timer_1000ms=0;
        Freq=((TH0<<8)|TL0);
        TH0=0;TL0=0;
    }


    if(Uart_Rx_Flag == 1)
    {
        Uart_Recv_Tick++;
    }

    if(++Timer_100ms>=100)
    {
        Timer_100ms=0;
        Blink_flag^=1;
    }

    Led_Disp(Seg_Pos,ucLed[Seg_Pos]); 
    Seg_Disp(Seg_Pos, Seg_Buf[Seg_Pos], Seg_Point[Seg_Pos]);

}

void main()
{
    System_Init();
    Timer0Init();
    Timer1Init();
    UartInit();
    
    Read_EEPROM(&Relay_Times,0,1);
    printf("Relay_Times is %bd",Relay_Times);
    while (1)
	{
        Seg_Proc();
        Uart_Proc();
        Led_Proc();
    }
}