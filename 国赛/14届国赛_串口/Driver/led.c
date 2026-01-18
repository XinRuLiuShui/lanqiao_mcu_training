#include "led.h"

void Led_Disp(unsigned char Pos,unsigned char enable)
{
    static unsigned char temp=0x00;
    static unsigned char temp_old=0xff;
    
    if(enable)
    {
        temp|=(0x01<<Pos);
    }else{
        temp&=~(0x01<<Pos);
    }

    if(temp!=temp_old)
    {
        P0=~temp;
        P2&=0x1f;
        P2|=0x80;
        P2&=0x1f;
        temp_old=temp;
    }
}


void Relay(unsigned char enable)
{
    static unsigned char temp=0x00;
    static unsigned char temp_old=0xff;

    if(enable){
        temp|=0x10;
    }else{
        temp&=~0x10;
    }

    if(temp!=temp_old)
    {
        P0=temp;
        P2&=0x1f;
        P2|=0xa0;
        P2&=0x1f;
        temp_old=temp;
    }
}