#include "chaosheng.h"
#include <INTRINS.H>

sbit Tx=P1^0;
sbit Rx=P1^1;

void Delay12us()		//@12.000MHz
{
	unsigned char i;

	_nop_();
	_nop_();
	i = 38;
	while (--i);
}

void Chao_Sheng_Init(void)
{
	unsigned char i;
    for(i=0;i<8;i++)
    {
        Tx=1;
        Delay12us();
        Tx=0;
        Delay12us();
    }
}

unsigned char Read_Distance(void)
{
    unsigned int temp;
    CMOD=0X00;
    CH=0;CL=0;CF=0;
    Chao_Sheng_Init();
    CR=1;
    while((CF==0)&&(Rx==1));
    CR=0;
    if(CF)
    {
        CF=0;
        temp=0;
    }else{
        temp=((CH<<8)|CL);
    }
    return (temp*0.017);
}