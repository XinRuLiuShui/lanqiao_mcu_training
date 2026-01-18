#include "Seg.h"
// 段选 0 1 2 3 4 5 6 7 8 9 灭
// - C H F P E A

// 0 1 2 3 4 5
// 6 7 8 9 无 C
// - H F P E A
// U
code unsigned char seg_dula[] = {
    0xc0, // 0
    0xf9, // 1
    0xa4, // 2
    0xb0, // 3
    0x99, // 4
    0x92, // 5
    0x82, // 6
    0xf8, // 7
    0x80, // 8
    0x90, // 9
    0xff, // 无
    0xbf, //- (11)
    0xc6, // C(12)
    0x89, // H (13)
    0x8e, // F(14)
    0x8c, // P (15)
    0x86, // E(16)
    0x88,
    0xc1 // U
};
// 位选
code unsigned char seg_wela[] = {0x01, 0x02, 0x04, 0x08,
                                 0x10, 0x20, 0x40, 0x80};

void Seg_Disp(unsigned char wela, unsigned char dula, unsigned char point) {
  // 手动消抖
  P0 = 0xff;
  // P2 = P2 & 0x1f | 0xe0;
  P2 &= 0x1f;
  P2 |= 0xe0;

  P0 = seg_wela[wela];
  // P2 = P2 & 0x1f | 0xc0;
  P2 &= 0x1f;
  P2 |= 0xc0;

  P2 &= 0x1f;

  P0 = seg_dula[dula];
  if (point)
    P0 &= 0x7f; // 0111 1111打开小数点
                // P2 = P2 & 0x1f | 0xe0;
  P2 &= 0x1f;
  P2 |= 0xe0;

  P2 &= 0x1f;
}