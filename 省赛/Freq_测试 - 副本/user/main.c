#include <stc15.h>
#include "intrins.h"
 
 
code unsigned char Seg_Table[] =
{
0xc0, //0
0xf9, //1
0xa4, //2
0xb0, //3
0x99, //4
0x92, //5
0x82, //6
0xf8, //7
0x80, //8
0x90, //9
0xFF
};
unsigned char Led_Num=0xFF;
#define LED_ON(x)			Led_Num&=~(0x01<<x);P0=Led_Num;	P2|=0x80;P2&=0x9F;P2&=0x1F;
#define LED_OFF(x)		Led_Num|=0x01<<x;		P0=Led_Num;	P2|=0x80;P2&=0x9F;P2&=0x1F;
#define LED_OFF_ALL()	Led_Num=0xFF;				P0=0xFF;		P2|=0x80;P2&=0x9F;P2&=0x1F;
 
#define NIXIE_CHECK()	P2|=0xC0;P2&=0xDF;P2&=0x1F;
#define NIXIE_ON()		P2|=0xE0;P2&=0xFF;P2&=0x1F;
 
void Time0_Init(void);
void Timer1_Init(void);		//1毫秒@11.0592MHz
 
unsigned char Nixie_num[]={10,10,10,10,10,10,10,10};//数码管要显示的数据
unsigned char location=0;
unsigned int fre=0;//定义频率
bit is_read_NE555=0;//每隔1s读取一次
void main()
{
	Time0_Init();//注意定时器0的初始化一定要放在定时器1的前边，因为定时器0初始化代码是抄的，写的不够完备，初始化时会干扰定时器1
	Timer1_Init();
	EA=1;
	while(1)
	{
		if(is_read_NE555==1)
		{
			TR0=0;
			fre=TH0;
			fre<<=8;
			fre|=TL0;
			TH0=0;//TH0和TL0清零
			TL0=0;
			TR0=1;//重新开始计数
			is_read_NE555=0;//为了1s数的更精确，在重新开始计时之后，才重新开始数1s（其实影响不大）
			/*数码管显示读取到的数据*/
			Nixie_num[0]=fre/10000%10;
			Nixie_num[1]=fre/1000%10;
			Nixie_num[2]=fre/100%10;
			Nixie_num[3]=fre/10%10;
			Nixie_num[4]=fre/1%10;
		}
	}
}
unsigned int count_1s=0;//中间变量
void Timer1_Isr(void) interrupt 3
{
	P0=0x01<<location;NIXIE_CHECK();
	P0=Seg_Table[Nixie_num[location]];NIXIE_ON();
	
	if(++location==8)
		location=0;
	
	if(is_read_NE555==0)//is_read_NE555为0时
	{
		if(++count_1s>1000)
		{
			is_read_NE555=1;
			count_1s=0;
		}
	}
}
 
void Time0_Init(void)
{
	AUXR = 0x80;                    //定时器0为1T模式
	TMOD = 0x04;                    //设置定时器0为16位自动重装载外部记数模式
	TH0 = TL0 = 0x00;               //设置定时器0初始值
	TR0 = 1;                        //定时器0开始工作
	ET0 = 1;                        //开定时器0中断
}
void Timer1_Init(void)		//1毫秒@11.0592MHz
{
	AUXR |= 0x40;			//定时器时钟1T模式
	TMOD &= 0x0F;			//设置定时器模式
	TL1 = 0xCD;				//设置定时初始值
	TH1 = 0xD4;				//设置定时初始值
	TF1 = 0;				//清除TF1标志
	TR1 = 1;				//定时器1开始计时
	ET1 = 1;				//使能定时器1中断
}