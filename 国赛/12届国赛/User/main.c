#include <STC15F2K60S2.H>
#include "chaosheng.h"
#include "ds1302.h"
#include "iic.h"
#include "init.h"
#include "led.h"
#include "seg.h"
#include "key.h"

unsigned char Key_Value,Key_Down,Key_Up,Key_Old,Key_Slow_Down;

unsigned char Seg_Pos;
unsigned char Seg_Buf[8]={16,16,16,16,16,16,16,16};
unsigned char Seg_Point[8];
unsigned int Seg_Slow_Down;

unsigned char Led_Buf[8];

unsigned char Seg_Mode;//0-数据显示界面 1-参数设置界面
unsigned char Data_Disp_Mode;//0-时间显示 1-距离显示 2-数据记录
unsigned char Data_Record_Mode;//0-最大值 1-平均值 2-最小值
unsigned char CanShu_Set_Mode;//0-采集时间参数 1-距离参数
unsigned char CanShu_Time[]={2,3,5,7,9};
unsigned char CanShu_Time_Index;
unsigned char CanShu_Distance=20;//10 ~ 80
bit Mode_Flag=0;//0-触发模式 1-定时模式

unsigned char Max_Data;
unsigned char Min_Data=255;
float Average_Data;

unsigned char Time[3]={16,30,30};

unsigned char Distance;

float Output_Voltage;

float Light_Voltage;
float Light_Voltage_Old;
unsigned char Trigger_Time;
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

void Key_Proc(void)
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
            Seg_Mode++;
            if(Seg_Mode==2)Seg_Mode=0;
        break;

        case 5:
            switch(Seg_Mode)
            {
                case 0:
                    Data_Disp_Mode++;
                    if(Data_Disp_Mode==3)Data_Disp_Mode=0;
                break;

                case 1:
                    CanShu_Set_Mode++;
                    if(CanShu_Set_Mode==2)CanShu_Set_Mode=0;
                break;
            }
        break;

        case 8:
            switch(Seg_Mode)
            {
                case 0:
                    switch(Data_Disp_Mode)
                    {
                        case 1:
                            Mode_Flag^=1;
                        break;

                        case 2:
                            // CanShu_Time_Index++;
                            // if(CanShu_Time_Index==5)CanShu_Time_Index=0;
                            Data_Record_Mode++;
                            if(Data_Record_Mode==3)Data_Record_Mode=0;
                        break;
                    }
                break;
            }
        break;

        case 9:
            switch(Seg_Mode)
            {
                case 1:
                    switch(CanShu_Set_Mode)
                    {
                        case 0:
                            CanShu_Time_Index++;
                            if(CanShu_Time_Index==5)CanShu_Time_Index=0;
                        break;

                        case 1:
                            CanShu_Distance+=10;
                            if(CanShu_Distance>80)CanShu_Distance=10;
                        break;
                    }
                break;
            }
        break;
    }
}

void Seg_Proc(void)
{
    switch(Seg_Slow_Down)
    {
        case 200:
            Light_Voltage_Old=Light_Voltage;
            
            Light_Voltage=(AD_Read(0x01)/51.0);
            if(Mode_Flag)
            {
                if(Time[2]%CanShu_Time[CanShu_Time_Index]==0)
                {
                    Distance=Read_Distance();

                    if(Distance>Max_Data)
                    {
                        Max_Data=Distance;
                    }

                    if(Distance<Min_Data)
                    {
                        Min_Data=Distance;
                    }
                    
                    Average_Data=(Average_Data*Trigger_Time+Distance)/(float)(Trigger_Time+1);
                    Trigger_Time++;

                    if(Distance>=80)
                    {
                        Output_Voltage=5;
                    }else if(Distance<=10){
                        Output_Voltage=1;
                    }else{
                        Output_Voltage=5-(((80-Distance)/70.0)*4.0);
                    }
                }
            }else{
                if(Light_Voltage<1.5&&Light_Voltage_Old>1.5)
                {
                    Distance=Read_Distance();
                    
                    if(Distance>Max_Data)
                    {
                        Max_Data=Distance;
                    }

                    if(Distance<Min_Data)
                    {
                        Min_Data=Distance;
                    }
                    
                    Average_Data=(Average_Data*Trigger_Time+Distance)/(float)(Trigger_Time+1);
                    Trigger_Time++;
                    if(Distance>=80)
                    {
                        Output_Voltage=5;
                    }else if(Distance<=10){
                        Output_Voltage=1;
                    }else{
                        Output_Voltage=5-(((80-Distance)/70.0)*4.0);
                    }
                }
            }
        break;
    }    

    if(!(Seg_Slow_Down%100))
    {
        Seg_Point[6]=0;
        switch(Seg_Mode)
        {
            case 0:
                switch(Data_Disp_Mode)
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
                        Seg_Buf[1]=(Mode_Flag)?15:12;
                        Seg_Buf[2]=17;
                        Seg_Buf[3]=17;
                        Seg_Buf[4]=17;
                        Seg_Buf[5]=(Distance<100)?16:Distance/100;
                        Seg_Buf[6]=(Distance<10)?16:Distance/10%10;
                        Seg_Buf[7]=Distance%10;
                    break;

                    case 2:
                        Seg_Buf[0]=18;
                        
                        Seg_Buf[2]=17;
                        Seg_Buf[3]=17;
                        switch(Data_Record_Mode)
                        {
                            case 0:
                                Seg_Buf[1]=1;

                                Seg_Buf[4]=(Max_Data<1000)?16:Max_Data/1000;
                                Seg_Buf[5]=(Max_Data<100)?16:Max_Data/100;
                                Seg_Buf[6]=(Max_Data<10)?16:Max_Data/10%10;
                                Seg_Buf[7]=Max_Data%10;
                            break;

                            case 1:
                                Seg_Buf[1]=2;

                                Seg_Buf[4]=(Average_Data<100)?16:Average_Data/100;
                                Seg_Buf[5]=(Average_Data<10)?16:(unsigned char)(Average_Data)/10%10;
                                Seg_Buf[6]=(unsigned char)(Average_Data)%10;
                                Seg_Point[6]=1;
                                Seg_Buf[7]=(unsigned int)(Average_Data*10)%10;
                            break;

                            case 2:
                                Seg_Buf[1]=3;

                                Seg_Buf[4]=(Trigger_Time!=0)?(Min_Data<1000)?16:Min_Data/1000:0;
                                Seg_Buf[5]=(Trigger_Time!=0)?(Min_Data<100)?16:Min_Data/100:0;
                                Seg_Buf[6]=(Trigger_Time!=0)?(Min_Data<10)?16:Min_Data/10%10:0;
                                Seg_Buf[7]=(Trigger_Time!=0)?Min_Data%10:0;
                            break;
                        }
                    break;
                }
            break;

            case 1:
                Seg_Buf[0]=24;
                Seg_Buf[1]=(CanShu_Set_Mode+1);
                Seg_Buf[2]=17;
                Seg_Buf[3]=17;
                Seg_Buf[4]=17;
                Seg_Buf[5]=17;
                switch(CanShu_Set_Mode)
                {
                    case 0:

                        Seg_Buf[6]=CanShu_Time[CanShu_Time_Index]/10;
                        Seg_Buf[7]=CanShu_Time[CanShu_Time_Index]%10;
                    break;

                    case 1:
                        Seg_Buf[6]=CanShu_Distance/10;
                        Seg_Buf[7]=CanShu_Distance%10;
                    break;
                }
            break;
        }
    }
}

void Led_Proc(void)
{
    DA_Write(Output_Voltage*51.0);

    Led_Buf[0]=(Seg_Mode==0&&Data_Disp_Mode==0)?1:0;
    Led_Buf[1]=(Seg_Mode==0&&Data_Disp_Mode==1)?1:0;
    Led_Buf[2]=(Seg_Mode==0&&Data_Disp_Mode==2)?1:0;

    Led_Buf[3]=(Mode_Flag==0)?1:0;

    
    Led_Buf[5]=(Light_Voltage>1.5)?1:0;
}
/* Timer1 interrupt routine */
void tm1_isr() interrupt 3
{
    Seg_Pos++;
    if(Seg_Pos==8)Seg_Pos=0;

    Key_Slow_Down++;
    if(Key_Slow_Down==10)Key_Slow_Down=0;

    Seg_Slow_Down++;
    if(Seg_Slow_Down==250)Seg_Slow_Down=0;

    Seg_Disp(Seg_Pos,Seg_Buf[Seg_Pos],Seg_Point[Seg_Pos]);
    Led_Disp(Seg_Pos,Led_Buf[Seg_Pos]);
}


/* main program */
void main()
{
    System_Init();
    Timer1Init();
    Set_Time(&Time);
    while(1)
    {
        Read_Time(&Time);
        Key_Proc();
        Seg_Proc();
        Led_Proc();
    }
}