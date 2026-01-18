#include <STC15F2K60S2.H>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include "init.h"
#include "uart.h"
#include "iic.h"
#include "seg.h"
#include "led.h"
#include "onewire.h"
#include "chaosheng.h"

#define UART_BUF_SIZE 10 // 缓冲区大小（含终止符需定义为 11）

xdata unsigned char Uart_Recv[UART_BUF_SIZE+1];//串口接收数据储存数组 默认10个字节 若接收数据较长 可更改最大字节数
unsigned char Uart_Recv_Index;//串口接收数组指针
unsigned char Uart_Recv_Tick; 
bit Uart_Rx_Flag;

unsigned char Seg_Pos;
unsigned char Seg_Buf[8] = {10,10,10,10,10,10,10,10};//数码管显示数据存放数组
unsigned char Seg_Point[8];
unsigned char ucLed[8] = {0,0,0,0,0,0,0,0};//Led显示数据存放数组
unsigned int Seg_Slow_Down;//数码管减速专用变量
unsigned char Seg_Mode;//0-测距界面 1-参数界面 2-工厂模式
bit Parameter_Set_Mode;//0-距离参数 1-温度参数

unsigned int Timer_750ms;
float Temperature;

unsigned int Distance;

unsigned char canshu_Distance=40;
unsigned char canshu_Temperature=30;

signed char Factory_JiaoZhun=0;
unsigned int Factory_Speed=340;
unsigned char Factory_DAC_Limit_10x=10;
unsigned char Factory_Set_Mode;//0-校准值 1-传输速度 2-DAC输出下限

float Output_Voltage;

unsigned char Timer_100ms;


bit Start_Set_Parameter;//
bit Start_Set_Factory_Parameter;//
bit Blink_flag;

bit Uart_Buffer_Overflow;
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
            Distance=Read_Distance();
            if (Factory_JiaoZhun<0)
            {
                unsigned char temp=-Factory_JiaoZhun;
                if (temp>=Distance)
                {
                    Distance=0;
                }else{
                    Distance-=temp;
                }
            }else{
                Distance+=Factory_JiaoZhun;
            }

            if(Distance<=10)
            {
                Output_Voltage=Factory_DAC_Limit_10x/10.0;
            }else if (Distance>=90)
            {
                Output_Voltage=5;
            }else{
                float vol=Factory_DAC_Limit_10x/10.0;
                Output_Voltage=((Distance-10)/80.0)*(5-vol)+vol;
            }
        break;
    }

    if(Timer_750ms>=750)
    {
        Timer_750ms=0;
        Temperature=rd_temperature();
        Start_Convert();
    }

    if (!(Seg_Slow_Down%100))
    {
        unsigned char i=0;
        Seg_Slow_Down++;
        for(i=0;i<8;i++)
        {
            Seg_Point[i]=0;
        }

        switch(Seg_Mode)
        {
            case 0:
                Seg_Buf[0]=Temperature/10;
                Seg_Buf[1]=((unsigned char)(Temperature))%10;
                Seg_Point[1]=1;
                Seg_Buf[2]=((unsigned int)(Temperature*10))%10;
                Seg_Buf[3]=18;
                Seg_Buf[4]=(Distance<1000)?10:Distance/1000;
                Seg_Buf[5]=(Distance<100)?10:Distance/100%10;
                Seg_Buf[6]=(Distance<10)?10:Distance/10%10;
                Seg_Buf[7]=Distance%10;
            break;

            case 1:
                Seg_Buf[0]=17;

                Seg_Buf[2]=10;
                Seg_Buf[3]=10;
                Seg_Buf[4]=10;
                Seg_Buf[5]=10;
                if (Parameter_Set_Mode)
                {
                    Seg_Buf[1]=2;
                    Seg_Buf[6]=(canshu_Temperature<10)?10:canshu_Temperature/10;
                    Seg_Buf[7]=canshu_Temperature%10;
                }else{
                    Seg_Buf[1]=1;
                    Seg_Buf[6]=canshu_Distance/10;
                    Seg_Buf[7]=canshu_Distance%10;
                }
            break;

            case 2:
                Seg_Buf[0]=16;
                Seg_Point[6]=0;
                switch(Factory_Set_Mode)
                {
                    case 0:
                        Seg_Buf[1]=1;
                        Seg_Buf[2]=10;
                        Seg_Buf[3]=10;
                        Seg_Buf[4]=10;
                        if (Factory_JiaoZhun>=0)
                        {
                            Seg_Buf[5]=10;
                            Seg_Buf[6]=(Factory_JiaoZhun<10)?10:Factory_JiaoZhun/10;
                            Seg_Buf[7]=Factory_JiaoZhun%10;
                        }else{
                            unsigned char temp=-Factory_JiaoZhun;
                            if (temp>=10)
                            {
                                Seg_Buf[5]=18;
                                Seg_Buf[6]=temp/10;
                                Seg_Buf[7]=temp%10;
                            }else{
                                Seg_Buf[5]=10;
                                Seg_Buf[6]=18;
                                Seg_Buf[7]=temp;
                            }
                        }
                    break;

                    case 1:
                        Seg_Buf[1]=2;
                        Seg_Buf[2]=10;
                        Seg_Buf[3]=10;
                        Seg_Buf[4]=(Factory_Speed<1000)?10:Factory_Speed/1000;
                        Seg_Buf[5]=(Factory_Speed<100)?10:Factory_Speed/100%10;
                        Seg_Buf[6]=(Factory_Speed<10)?10:Factory_Speed/10%10;
                        Seg_Buf[7]=Factory_Speed%10;
                    break;

                    case 2:
                        Seg_Buf[1]=3;
                        Seg_Buf[2]=10;
                        Seg_Buf[3]=10;
                        Seg_Buf[4]=10;
                        Seg_Buf[5]=10;
                        Seg_Buf[6]=Factory_DAC_Limit_10x/10;
                        Seg_Point[6]=1;
                        Seg_Buf[7]=Factory_DAC_Limit_10x%10;
                    break;
                }
            break;
        }
    }
    
}

void Led_Proc(void)
{
    DA_Write(Output_Voltage*51);

    if(Distance>=canshu_Distance-5&&Distance<=canshu_Distance+5&&Temperature<=canshu_Temperature)
    {
        Relay(1);
    }else{
        Relay(0);
    }

    if (Seg_Mode==0)
    {
        if(Distance>=255)
        {
            unsigned char i=0;
            for(i=0;i<8;i++)
            {
                ucLed[i]=1;
            }
        }else{
            unsigned char i=0;
            for(i=0;i<8;i++)
            {
                ucLed[i]=((Distance>>i)&(0x01));
            }
        }
    }else if (Seg_Mode==1)
    {
        unsigned char i=0;
        for(i=0;i<8;i++)
        {
            ucLed[i]=0;
        }
        ucLed[7]=1;
    }else if(Seg_Mode==2)
    {
        unsigned char i=0;
        for(i=0;i<8;i++)
        {
            ucLed[i]=0;
        }
        ucLed[0]=Blink_flag?1:0;
    }
    
    
}


// 处理 RESET 命令
void handleResetCommand() {
    Seg_Mode = 0;
    canshu_Distance = 40;
    canshu_Temperature = 30;
    Factory_JiaoZhun = 0;
    Factory_Speed = 340;
    Factory_DAC_Limit_10x = 10;
}


// 处理 DM 命令
void handleDMCommand() {
    Seg_Mode = 0;
}

// 处理 PM 命令
void handlePMCommand() {
    Seg_Mode = 1;
    Parameter_Set_Mode = 0;
    printf("Please enter the parameters you want to set\r\n");
    printf("SD:Set distance\r\nST:Set temperature\r\n");
}

// 处理 FM 命令
void handleFMCommand() {
    Seg_Mode = 2;
    printf("Please enter the parameters you want to set\r\n");
    printf("SC:Set calibration \r\nSS:Set Speed\r\nSDAC:Set DAC Limit\r\n");
}

// 解析并设置普通参数（温度/距离）
void parseAndSetParameter(const char *recv_buf) {
    unsigned char temp = 0;
    unsigned char i = 0;
    
    while (isdigit(recv_buf[i])) {
        temp = temp * 10 + (recv_buf[i] - '0');
        printf("recv_buf[%bd] is %c\r\n", i, recv_buf[i]);
        i++;
    }
    
    printf("temp is %bd\r\n", temp);
    if (Parameter_Set_Mode) {
        if (temp >= 0 && temp <= 80) {
            canshu_Temperature = temp;
        } else {
            printf("Temperature must be 0-80!\r\n");
        }
    } else {
        if (temp >= 10 && temp <= 90) {
            canshu_Distance = temp;
        } else {
            printf("Distance must be 10-90!\r\n");
        }
    }
}

// 解析并设置工厂参数（校准/速度/DAC）
void parseAndSetFactoryParameter(const char *recv_buf,unsigned char recv_len) {
    unsigned char i = 0;
    unsigned int temp1 = 0;
    signed int temp = 0;
    signed char sign=1;

    switch (Factory_Set_Mode) {
        case 0: // 校准值
            if (recv_buf[0] == '-') {
                sign=-1;
                i = 1;

                if(i>=recv_len||!isdigit(recv_buf[i]))
                {
                    printf("Error: Invalid negative value!\n");
                    break;
                }
            }

            while (i<recv_len&&isdigit(recv_buf[i])) 
            {
                temp = temp * 10 + (recv_buf[i] - '0');
                i++;
            }

            temp *= sign;
            if (temp < -90 || temp > 90) {
                printf("Error: Calibration value out of range!\n");
            } else {
                Factory_JiaoZhun = temp;
            }
            break;

        case 1: // 速度
            while (isdigit(recv_buf[i])) {
                temp1 = temp1 * 10 + (recv_buf[i] - '0');
                i++;
            }
            if (temp1 < 10 || temp1 > 9990) {
                printf("Speed value out of range!\r\n");
            } else {
                Factory_Speed = temp1;
            }
            break;

        case 2: // DAC限制
            while (i < strlen(recv_buf)) {
                if (isdigit(recv_buf[i])) {
                    temp1 = temp1 * 10 + (recv_buf[i] - '0');
                }
                i++;
            }
            if (temp1 < 1 || temp1 > 20) {
                printf("DAC value out of range!\r\n");
            } else {
                Factory_DAC_Limit_10x = temp1;
            }
            break;
    }
}

// 处理 Seg_Mode=1 的参数设置
void handleSegMode1(const char *recv_buf) {
    if (strcmp(recv_buf, "SD") == 0) {
        Parameter_Set_Mode = 0;
        Start_Set_Parameter = 1;
        printf("Please Enter The Distance Parameter(10 to 90)\r\n");
    } else if (strcmp(recv_buf, "ST") == 0) {
        Parameter_Set_Mode = 1;
        Start_Set_Parameter = 1;
        printf("Please Enter The Temperature Parameter(0 to 80)\r\n");
    }else if (Start_Set_Parameter) {
        parseAndSetParameter(recv_buf);
        Start_Set_Parameter = 0;
    }
}

// 处理 Seg_Mode=2 的工厂参数设置
void handleSegMode2(const char *recv_buf,unsigned char recv_len) {
    if (strcmp(recv_buf, "SC") == 0) {
        Factory_Set_Mode = 0;
        Start_Set_Factory_Parameter = 1;
        printf("Please Enter The calibration value(-90 to 90)\r\n");
    } else if (strcmp(recv_buf, "SS") == 0) {
        Factory_Set_Mode = 1;
        Start_Set_Factory_Parameter = 1;
        printf("Please Enter The Speed value(10 to 9990)\r\n");
    } else if (strcmp(recv_buf, "SDAC") == 0) {
        Factory_Set_Mode = 2;
        Start_Set_Factory_Parameter = 1;
        printf("Please Enter The DAC value(0.1 to 2.0)\r\n");
    }else

    if (Start_Set_Factory_Parameter) {
        parseAndSetFactoryParameter(recv_buf,recv_len);
        Start_Set_Factory_Parameter = 0;
    }
}



void Uart_Proc(void)
{  
    unsigned char  recv_len = Uart_Recv_Index;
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
        if (strcmp(recv_buf, "RESET") == 0) {
            handleResetCommand();
        } else if (strcmp(recv_buf, "DM") == 0) {
            handleDMCommand();
        } else if (strcmp(recv_buf, "PM") == 0) {
            handlePMCommand();
        } else if (strcmp(recv_buf, "FM") == 0) {
            handleFMCommand();
        } else if (Seg_Mode == 1) {
            handleSegMode1(recv_buf);
        } else if (Seg_Mode == 2) {
            handleSegMode2(recv_buf,recv_len);
        }

        // 清空接收缓冲区（原子操作）
        ES = 0;
        Uart_Recv_Index = 0;
        memset(Uart_Recv, 0, UART_BUF_SIZE);
        ES = 1;
    }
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
    
    Timer_750ms++;

    if(Uart_Rx_Flag == 1)
    {
        Uart_Recv_Tick++;
    }

    if(Seg_Mode==2)
    {
        Timer_100ms++;
        if(Timer_100ms>=100)
        {
            Timer_100ms=0;
            Blink_flag^=1;
        }
    }else{
        Timer_100ms=0;
        Blink_flag=0;
    }
    
    Led_Disp(Seg_Pos,ucLed[Seg_Pos]); 
    Seg_Disp(Seg_Pos, Seg_Buf[Seg_Pos], Seg_Point[Seg_Pos]);

}


void main()
{
    System_Init();
    Start_Convert();
    // Timer0Init();
    Timer1Init();
    UartInit();
    printf("DM-Detect Mode\r\n");
    printf("PM-Parameter Mode\r\n");
    printf("FM-factory Mode\r\n");
    while (1)
	{
        Seg_Proc();
        Uart_Proc();
        Led_Proc();
    }
}