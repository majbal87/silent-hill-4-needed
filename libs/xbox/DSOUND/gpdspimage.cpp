/* DirectSound, the program for the sound chip's first processor (GP) that the driver itself loads (0x1b47c4). gpdsp.cpp copies it to memory that the chip reads.
   It clears the memory; then in every round it waits for the chip, moves the mixed channels on, and calls the game's program at 171, which it has fetched
   when a mark in the shared memory said so. Until then only a rts stands at 171.
   This is no x86 code but data. The numbers are those of the owner's program; a script wrote this file. The name is ours.
   The processor is of the DSP56300 family: words of 24 bits, each kept here in four bytes. At the right stand the address in the
   chip's program memory and the instruction, as our reader of such code understands it (written from
   what is commonly known of that family; no manual was at hand, so a comment can be wrong, a number not). Every jump leads to the beginning of an instruction, and no word was left unread.
   #>n is a number in a word of its own, x:<<$n a register of the chip, dor a loop, jsr and bsr call, bra jumps. */
#include "segments.h"
#include "dsound.h"

extern "C" {

extern const DWORD g_adwGpDspImage[371] = {
    0x0bf080, 0x000155,    // 000  jsr >$155
    0x300600,              // 002  move #<$6,r0
    0x310000,              // 003  move #<$0,r1
    0x62f400, 0x000800,    // 004  move #>$800,r2
    0x330600,              // 006  move #<$6,r3
    0x0bf080, 0x0000db,    // 007  jsr >$db
    0x301800,              // 009  move #<$18,r0
    0x310000,              // 00a  move #<$0,r1
    0x62f400, 0x000800,    // 00b  move #>$800,r2
    0x330600,              // 00d  move #<$6,r3
    0x0bf080, 0x0000eb,    // 00e  jsr >$eb
    0x0bf080, 0x00009e,    // 010  jsr >$9e
    0x301e00,              // 012  move #<$1e,r0
    0x61f400, 0x001560,    // 013  move #>$1560,r1
    0x62f400, 0x00b000,    // 015  move #>$b000,r2
    0x63f400, 0x000280,    // 017  move #>$280,r3
    0x0bf080, 0x0000eb,    // 019  jsr >$eb
    0x44f400, 0x0049e2,    // 01b  move #>$49e2,x0
    0x0200c4,              // 01d  move x0,x:(r0+1)
    0x240000,              // 01e  move #<$0,x0
    0x447000, 0x00007f,    // 01f  move x0,x:>$7f
    0x447000, 0x00007e,    // 021  move x0,x:>$7e
    0x07f432, 0xffffff,    // 023  movep #>$ffffff,x:<<$ffffb2
    0x07f430, 0x000001,    // 025  movep #>$1,x:<<$ffffb0
    0x07f431, 0x000001,    // 027  movep #>$1,x:<<$ffffb1
    0x08f484, 0x000001,    // 029  movep #>$1,x:<<$ffffc4
    0x0bf080, 0x000160,    // 02b  jsr >$160
    0x44f000, 0xffffb3,    // 02d  move x:>$ffffb3,x0
    0x447000, 0x00007f,    // 02f  move x0,x:>$7f
    0x0bf080, 0x00005c,    // 031  jsr >$5c
    0x44f000, 0xffffb3,    // 033  move x:>$ffffb3,x0
    0x447000, 0x00007d,    // 035  move x0,x:>$7d
    0x0bf080, 0x000171,    // 037  jsr >$171
    0x200013,              // 039  clr a
    0x54f000, 0xffffb3,    // 03a  move x:>$ffffb3,a1
    0x44f000, 0x00007d,    // 03c  move x:>$7d,x0
    0x0c1ff8,              // 03e  cmpu x0,a
    0x059405,              // 03f  blt $44
    0x218e00,              // 040  move a1,a
    0x200044,              // 041  sub x0,a
    0x547000, 0x00007c,    // 042  move a1,x:>$7c
    0x56f400, 0x000025,    // 044  move #>$25,a
    0x0bf080, 0x000126,    // 046  jsr >$126
    0x56f400, 0x00001e,    // 048  move #>$1e,a
    0x0bf080, 0x000126,    // 04a  jsr >$126
    0x200013,              // 04c  clr a
    0x54f000, 0xffffb3,    // 04d  move x:>$ffffb3,a1
    0x44f000, 0x00007f,    // 04f  move x:>$7f,x0
    0x0c1ff8,              // 051  cmpu x0,a
    0x059797,              // 052  blt $29
    0x218e00,              // 053  move a1,a
    0x200044,              // 054  sub x0,a
    0x547000, 0x00007e,    // 055  move a1,x:>$7e
    0x44f400, 0x019e10,    // 057  move #>$19e10,x0
    0x0c1ff8,              // 059  cmpu x0,a
    0x05978f,              // 05a  blt $29
    0x050f8e,              // 05b  bra $29

    0x56f400, 0x000006,    // 05c  move #>$6,a
    0x0bf080, 0x000126,    // 05e  jsr >$126
    0x448400,              // 060  move x:<$4,x0
    0x56f400, 0x000000,    // 061  move #>$0,a
    0x200045,              // 063  cmp x0,a
    0x0d104a, 0x000039,    // 064  beq >$9d
    0x0a0480, 0x000084,    // 066  jclr #0,x:<$4,$84
    0x60f400, 0x000080,    // 068  move #>$80,r0
    0x44f400, 0x000f80,    // 06a  move #>$f80,x0
    0x0bf080, 0x000165,    // 06c  jsr >$165
    0x0bf080, 0x000169,    // 06e  jsr >$169
    0x05f420, 0xffffff,    // 070  movec #>$ffffff,m0
    0x0461a0,              // 072  movec m0,m1
    0x0462a0,              // 073  movec m0,m2
    0x0463a0,              // 074  movec m0,m3
    0x0464a0,              // 075  movec m0,m4
    0x0465a0,              // 076  movec m0,m5
    0x60f400, 0x000012,    // 077  move #>$12,r0
    0x61f400, 0x002971,    // 079  move #>$2971,r1
    0x62f400, 0x000818,    // 07b  move #>$818,r2
    0x638100,              // 07d  move x:<$1,r3
    0x0bf080, 0x0000db,    // 07e  jsr >$db
    0x56f400, 0x000012,    // 080  move #>$12,a
    0x0bf080, 0x000126,    // 082  jsr >$126
    0x0a0481, 0x00009d,    // 084  jclr #1,x:<$4,$9d
    0x60f400, 0x00000c,    // 086  move #>$c,r0
    0x56f400, 0x000080,    // 088  move #>$80,a
    0x448000,              // 08a  move x:<$0,x0
    0x200040,              // 08b  add x0,a
    0x21d100,              // 08c  move a,r1
    0x448200,              // 08d  move x:<$2,x0
    0x209200,              // 08e  move x0,r2
    0x638300,              // 08f  move x:<$3,r3
    0x0bf080, 0x0000db,    // 090  jsr >$db
    0x56f400, 0x00000c,    // 092  move #>$c,a
    0x0bf080, 0x000126,    // 094  jsr >$126
    0x44f400, 0x000000,    // 096  move #>$0,x0
    0x440400,              // 098  move x0,x:<$4
    0x56f400, 0x000018,    // 099  move #>$18,a
    0x0bf080, 0x000126,    // 09b  jsr >$126
    0x00000c,              // 09d  rts

    0x64f400, 0x000025,    // 09e  move #>$25,r4
    0x44f400, 0x008000,    // 0a0  move #>$8000,x0
    0x61f400, 0x000024,    // 0a2  move #>$24,r1
    0x446100,              // 0a4  move x0,x:(r1)
    0x56f400, 0x00002c,    // 0a5  move #>$2c,a
    0x62f400, 0x0000cc,    // 0a7  move #>$cc,r2
    0x060690, 0x000017,    // 0a9  dor #6,$c1
    0x565c00,              // 0ab  move a,x:(r4)+
    0x0140c0, 0x000007,    // 0ac  add #>$7,a
    0x44f400, 0x0059d2,    // 0ae  move #>$59d2,x0
    0x445c00,              // 0b0  move x0,x:(r4)+
    0x44f400, 0x000020,    // 0b1  move #>$20,x0
    0x445c00,              // 0b3  move x0,x:(r4)+
    0x07da84,              // 0b4  movem p:(r2)+,x0
    0x445c00,              // 0b5  move x0,x:(r4)+
    0x44f400, 0x000000,    // 0b6  move #>$0,x0
    0x445c00,              // 0b8  move x0,x:(r4)+
    0x57e100,              // 0b9  move x:(r1),b
    0x575c00,              // 0ba  move b,x:(r4)+
    0x0140c8, 0x000800,    // 0bb  add #>$800,b
    0x576100,              // 0bd  move b,x:(r1)
    0x44f400, 0x0007ff,    // 0be  move #>$7ff,x0
    0x445c00,              // 0c0  move x0,x:(r4)+
    0x56f400, 0x000025,    // 0c1  move #>$25,a
    0x0bf080, 0x0000d2,    // 0c3  jsr >$d2
    0x0140c0, 0x000023,    // 0c5  add #>$23,a
    0x21d400,              // 0c7  move a,r4
    0x44f400, 0x004000,    // 0c8  move #>$4000,x0
    0x445c00,              // 0ca  move x0,x:(r4)+
    0x00000c,              // 0cb  rts

    // 0cc  where six of the mixed channels lie in the memory of the mixer
    0x001400, 0x001440, 0x001420, 0x001480, 0x0014a0, 0x001460,

    0x0d1080, 0x000038,    // 0d2  bsr >$10a
    0x08f497, 0x000000,    // 0d4  movep #>$0,x:<<$ffffd7
    0x0140c6, 0x003fff,    // 0d6  and #>$3fff,a
    0x08ce15,              // 0d8  movep a,x:<<$ffffd5
    0x08ce14,              // 0d9  movep a,x:<<$ffffd4
    0x00000c,              // 0da  rts

    0x220e00,              // 0db  move r0,a
    0x0140c6, 0x003fff,    // 0dc  and #>$3fff,a
    0x0140c2, 0x004000,    // 0de  or #>$4000,a
    0x02008e,              // 0e0  move a,x:(r0+0)
    0x56f400, 0x0059e0,    // 0e1  move #>$59e0,a
    0x0200ce,              // 0e3  move a,x:(r0+1)
    0x0a7093, 0x000002,    // 0e4  move r3,x:(r0+$2)
    0x0a7091, 0x000003,    // 0e6  move r1,x:(r0+$3)
    0x0a7092, 0x000004,    // 0e8  move r2,x:(r0+$4)
    0x00000c,              // 0ea  rts

    0x220e00,              // 0eb  move r0,a
    0x0140c6, 0x003fff,    // 0ec  and #>$3fff,a
    0x0140c2, 0x004000,    // 0ee  or #>$4000,a
    0x02008e,              // 0f0  move a,x:(r0+0)
    0x56f400, 0x0059e2,    // 0f1  move #>$59e2,a
    0x0200ce,              // 0f3  move a,x:(r0+1)
    0x0a7093, 0x000002,    // 0f4  move r3,x:(r0+$2)
    0x0a7091, 0x000003,    // 0f6  move r1,x:(r0+$3)
    0x0a7092, 0x000004,    // 0f8  move r2,x:(r0+$4)
    0x00000c,              // 0fa  rts

    // 0fb  nothing in this program leads here
    0x08f496, 0x000001,    // 0fb  movep #>$1,x:<<$ffffd6
    0x0cd604, 0x000000,    // 0fd  brclr #4,x:<<$ffffd6,$fd
    0x00000c,              // 0ff  rts
    0x08f496, 0x000002,    // 100  movep #>$2,x:<<$ffffd6
    0x0cd624, 0x000000,    // 102  brset #4,x:<<$ffffd6,$102
    0x00000c,              // 104  rts
    0x08f496, 0x000003,    // 105  movep #>$3,x:<<$ffffd6
    0x0cd603, 0x000000,    // 107  brclr #3,x:<<$ffffd6,$107
    0x00000c,              // 109  rts

    0x08f496, 0x000002,    // 10a  movep #>$2,x:<<$ffffd6
    0x0cd624, 0x000000,    // 10c  brset #4,x:<<$ffffd6,$10c
    0x08f496, 0x000003,    // 10e  movep #>$3,x:<<$ffffd6
    0x0cd603, 0x000000,    // 110  brclr #3,x:<<$ffffd6,$110
    0x00000c,              // 112  rts

    // 113  nothing in this program leads here
    0x08f496, 0x000004,    // 113  movep #>$4,x:<<$ffffd6
    0x0cd623, 0x000000,    // 115  brset #3,x:<<$ffffd6,$115
    0x00000c,              // 117  rts

    0x08f496, 0x000004,    // 118  movep #>$4,x:<<$ffffd6
    0x0cd623, 0x000000,    // 11a  brset #3,x:<<$ffffd6,$11a
    0x08f496, 0x000001,    // 11c  movep #>$1,x:<<$ffffd6
    0x0cd604, 0x000000,    // 11e  brclr #4,x:<<$ffffd6,$11e
    0x00000c,              // 120  rts

    0x0cc507, 0x000000,    // 121  brclr #7,x:<<$ffffc5,$121
    0x08f485, 0x000080,    // 123  movep #>$80,x:<<$ffffc5
    0x00000c,              // 125  rts

    0x050bc4,              // 126  bsr $10a
    0x0140c6, 0xffdfff,    // 127  and #>$ffdfff,a
    0x08ce14,              // 129  movep a,x:<<$ffffd4
    0x050bce,              // 12a  bsr $118
    0x050bd6,              // 12b  bsr $121
    0x00000c,              // 12c  rts

    // 12d  nothing in this program leads here
    0x050b9d,              // 12d  bsr $10a
    0x0140c6, 0xffdfff,    // 12e  and #>$ffdfff,a
    0x08ce14,              // 130  movep a,x:<<$ffffd4
    0x050bc7,              // 131  bsr $118
    0x00000c,              // 132  rts
    0x220e00,              // 133  move r0,a
    0x0140c6, 0x003fff,    // 134  and #>$3fff,a
    0x0140c2, 0x004000,    // 136  or #>$4000,a
    0x02008e,              // 138  move a,x:(r0+0)
    0x56f400, 0x005be2,    // 139  move #>$5be2,a
    0x0200ce,              // 13b  move a,x:(r0+1)
    0x56f400, 0x000020,    // 13c  move #>$20,a
    0x02088e,              // 13e  move a,x:(r0+2)
    0x0a7091, 0x000003,    // 13f  move r1,x:(r0+$3)
    0x0a7092, 0x000004,    // 141  move r2,x:(r0+$4)
    0x00000c,              // 143  rts
    0x220e00,              // 144  move r0,a
    0x0140c6, 0x003fff,    // 145  and #>$3fff,a
    0x0140c2, 0x004000,    // 147  or #>$4000,a
    0x02008e,              // 149  move a,x:(r0+0)
    0x56f400, 0x005be0,    // 14a  move #>$5be0,a
    0x0200ce,              // 14c  move a,x:(r0+1)
    0x56f400, 0x000020,    // 14d  move #>$20,a
    0x02088e,              // 14f  move a,x:(r0+2)
    0x0a7091, 0x000003,    // 150  move r1,x:(r0+$3)
    0x0a7092, 0x000004,    // 152  move r2,x:(r0+$4)
    0x00000c,              // 154  rts

    0x08f485, 0x000fff,    // 155  movep #>$fff,x:<<$ffffc5
    0x60f400, 0x000000,    // 157  move #>$0,r0
    0x44f400, 0x001000,    // 159  move #>$1000,x0
    0x0bf080, 0x000165,    // 15b  jsr >$165
    0x0bf080, 0x000169,    // 15d  jsr >$169
    0x00000c,              // 15f  rts

    0x0a8581, 0x000160,    // 160  jclr #1,x:<<$ffffc5,$160
    0x08f485, 0x000002,    // 162  movep #>$2,x:<<$ffffc5
    0x00000c,              // 164  rts

    0x200013,              // 165  clr a
    0x06c420,              // 166  rep x0
    0x565800,              // 167  move a,x:(r0)+
    0x00000c,              // 168  rts

    0x60f400, 0x000000,    // 169  move #>$0,r0
    0x44f400, 0x000800,    // 16b  move #>$800,x0
    0x200013,              // 16d  clr a
    0x06c420,              // 16e  rep x0
    0x5e5800,              // 16f  move a,y:(r0)+
    0x00000c,              // 170  rts

    0x000000,              // 171  nop
    0x00000c,              // 172  rts
};

}
