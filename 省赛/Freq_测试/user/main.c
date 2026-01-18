#include <STC15F2K60S2.h>
#include <stdio.h>
#include "intrins.h"

#include "Init.h"
#include "Key.h"
#include "Led.h"
#include "Seg.h"
#include "Uart.h"
#include "ds1302.h"
#include "iic.h"
#include "onewire.h"

unsigned char Key_Slow_Down;
unsigned char Key_Val, Key_Old, Key_Down, Key_Up;
unsigned char Key_Flag;
unsigned int Key_Time;

unsigned int Seg_Slow_Down;
unsigned char Seg_Pos;
unsigned char Seg_Buf[8] = {10, 10, 10, 10, 10, 10, 10, 10};
unsigned char Seg_Point[8] = {0, 0, 0, 0, 0, 0, 0, 0};
unsigned char Seg_Disp_Mode;
unsigned char Seg_Star_Flag;

// shidu can_shu
unsigned int Freq;
unsigned int Count_Freq;
unsigned char FreqBuf[6];
unsigned char ucRtc[3] = {16, 29, 30};

float temperature;
unsigned char Temperature_Val = 30;
unsigned char Temperature_Ctrl;
unsigned int Timer_2000Ms;
unsigned int Timer_1000Ms;
unsigned int Uart_3000Ms;
unsigned char Message_Num;
bit Message_Flag;

unsigned char Val_Index;

unsigned char Seg_Disp_Mode_Old;
unsigned char Timer_Val[3];

unsigned char Vollage_Val;
bit Vollage_Flag;

float Val_Average[2];
unsigned char Val_Max[2];
unsigned char Message[2];
unsigned char Message_Old[2];

unsigned int Average_Temperature_Num;
unsigned int Average_Humidity_Num;

unsigned char str[6];

void Timer0Init(void) {
  // AUXR &= 0X7F;
  // TMOD &= 0XF0;
  // TMOD |= 0x05;
  // TL0 = 0;
  // TH0 = 0;
  // TF0 = 0;
  // TR0 = 1;

  AUXR &= 0X7F;
  TMOD &= 0XF0;
  TMOD |= 0x05;
  TL0 = 0xff;
  TH0 = 0xff;
  TF0 = 0;
  TR0 = 1;
  ET0 = 1;
  EA = 1;

}

void Timer1Init(void) {
  AUXR &= 0xBF;
  TMOD &= 0x0f;
  TL1 = 0x18;
  TH1 = 0xFC;
  TF1 = 0;
  TR1 = 1;
  ET1 = 1;
  EA = 1;
}


void main(void) {
  System_Init();

  Timer0Init();
  Timer1Init();
  UartInit();
  while (1) {


  }
}

void Timer1Server(void) interrupt 3 {
  if (++Uart_3000Ms >= 1000) {
		Freq = Count_Freq;  //读取当前的频率值
                 //Count清零
		Uart_3000Ms=0;
//		  //显示个位    
//        str[4]=Freq%10 +'0';    
//               //显示十位        
//            str[3]=Freq/10%10+'0';
//                 //显示百位            
//                str[2]=Freq/100%10+'0';
//                 //显示千位                
//                    str[1]=Freq/1000%10+'0';
//                        //显示万位                        
//                            str[0]=Freq/10000%10+'0';                           
                        
                           
        		  //显示个位    
        str[4]=Count_Freq%10 +'0';    
               //显示十位        
            str[3]=Count_Freq/10%10+'0';
                 //显示百位            
                str[2]=Count_Freq/100%10+'0';
                 //显示千位                
                    str[1]=Count_Freq/1000%10+'0';
                        //显示万位                        
                            str[0]=Count_Freq/10000%10+'0'; 
   
//str[0]=0+'0';
		str[5]=0;
    Uart_Send_String("Count_Freq is ");
    Uart_Send_String(str);
    Uart_Send_String("\r\n");
  }

}

void Timer0Service() interrupt 1 {
  Count_Freq++;
}

