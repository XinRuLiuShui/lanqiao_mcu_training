#include "chaosheng.h"
#include <INTRINS.H>

sbit Tx=P1^0;
sbit Rx=P1^1;

void Delay12us()		//@12.000MHz
{
	unsigned char i;

	_nop_();
	_nop_();
	i = 33;
	while (--i);
}

void chaosheng_init(void)
{
    // Tx=1;
    // Delay12us();
    // Tx=0;
    // Delay12us();
    unsigned char i;
	for(i=0;i<8;i++)
	{
		Tx = 1;
		Delay12us();
		Tx = 0;
		Delay12us();
	}
}

unsigned char Read_Distance(void)
{
    CMOD=0X00;
    CH=0;CL=0;
    CF=0;
    chaosheng_init();
    CR=1;
    while((Rx==1)&&(CF==0));
    CR=0;
    if(CF)
    {
        CF=0;
        return 0;
    }else{
        unsigned int temp;
        temp=((CH<<8)|CL);
        return (temp*0.017);
    }
}