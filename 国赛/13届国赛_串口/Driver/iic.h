#include <STC15F2K60S2.H>
void DA_Write(unsigned char dat);
unsigned char Ad_Read(unsigned char addr);
void Write_EEPROM(unsigned char* string,unsigned char addr,unsigned char num);
void Read_EEPROM(unsigned char* string,unsigned char addr,unsigned char num);