#include "init.h"

void System_Init(void)
{
    P0=0xff;
    P2&=0x1f;
    P2|=0x80;
    P2&=0x1f;
    
    P0=0x00;
    P2&=0x1f;
    P2|=0xa0;
    P2&=0x1f;
}