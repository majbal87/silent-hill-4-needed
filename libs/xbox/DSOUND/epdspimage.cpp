/* DirectSound, the program of the sound chip's second processor (EP), which makes Dolby Digital (AC-3) out of the finished sound:
   the whole section DOLBY of the game's program. This is no x86 code but data: epdsp.cpp copies it to memory that the chip reads.
   The numbers are those of the owner's program; a script wrote this file. The names are ours.
   The processor is of the DSP56300 family: words of 24 bits, each kept here in four bytes. At the right stand the address in the
   chip's program memory and the instruction, as our reader of such code understands it (written from
   what is commonly known of that family; no manual was at hand, so a comment can be wrong, a number not). Every jump leads to the beginning of an instruction, and no word was left unread.
   #>n is a number in a word of its own, x:<<$n a register of the chip, dor a loop, jsr and bsr call, bra jumps.

   The parts, and where CMcpxEPDspManager::Initialize puts them in the memory it shares with the chip (in words, hexadecimal):
     g_adwEpLoader       at 0     starts first, calls the overlays one after the other, six rounds for each frame of sound
     g_adwEpProgram      at 180   stays there: fetches overlays and moves sound and tables. a says what to do: 0 begin, 1 to 6 fetch
                                  the overlay of that number, 7 to 15 and from 17 on move something
     g_adwEpOverlay0-5   from 300 on, one behind the other. The chip runs them in turns, each at 300 of its program memory; the door
                                  is at 304. Their numbers for the chip are one higher, 1 to 6
     g_adwEpState                 the state that the driver and the chip share (see the end of the file)
   Each round runs what is switched on in the values at bc1 to bc3: overlay 0; then 4 or 5; then 1, 2 and 3 one after the other.
   What they do, as far as their instructions and numbers were read: 0 filters and sets the volume. 4 and 5 make two channels out of
   five, in two ways (factors 1/2, 1/sqrt 2 and 1/(2 sqrt 2)), and measure how loud they are. 3 puts the finished frame together, with
   the words f872 4e1f 0001 in front that announce AC-3 on a digital line. 1 and 2 were not read closely. */
#include "segments.h"
#include "dsound.h"

#pragma const_seg("DOLBY")

extern "C" {

/* at 0 in the program memory: the beginning */
extern const DWORD g_adwEpLoader[200] = {
    0x050c08,              // 000  bra $8

    // 001  the loader's own variables: the round it is at (0 to 5), two marks "first time", how long the last round took, when it began, a mark (cccccc; bbbbbb when a round took too long), the rounds so far
    0x000000, 0x000001, 0x000001, 0x000000, 0x000000, 0xcccccc, 0x000000,

    0x240000,              // 008  move #<$0,x0
    0x077084, 0x000004,    // 009  movem x0,p:>$4
    0x077084, 0x000005,    // 00b  movem x0,p:>$5
    0x07f432, 0xffffff,    // 00d  movep #>$ffffff,x:<<$ffffb2
    0x07f430, 0x000001,    // 00f  movep #>$1,x:<<$ffffb0
    0x07f431, 0x000001,    // 011  movep #>$1,x:<<$ffffb1
    0x0500bb,              // 013  movec #<$0,sp
    0x05f42a, 0x000be0,    // 014  movec #>$be0,ep
    0x0520b8,              // 016  movec #<$20,sz
    0x0afa74,              // 017  bset #20,omr
    0x200013,              // 018  clr a
    0x077088, 0x000001,    // 019  movem a0,p:>$1
    0x000008,              // 01b  inc a
    0x077088, 0x000002,    // 01c  movem a0,p:>$2
    0x077088, 0x000003,    // 01e  movem a0,p:>$3
    0x56f400, 0x000000,    // 020  move #>$0,a
    0x0bf080, 0x000180,    // 022  jsr >$180
    0x200003,              // 024  tst a
    0x0d1042, 0x0000a2,    // 025  bne >$c7
    0x08f485, 0x000002,    // 027  movep #>$2,x:<<$ffffc5
    0x07f08e, 0x000007,    // 029  movem p:>$7,a
    0x014180,              // 02b  add #<$1,a
    0x07708e, 0x000007,    // 02c  movem a,p:>$7
    0x08f484, 0x000001,    // 02e  movep #>$1,x:<<$ffffc4
    0x200013,              // 030  clr a
    0x014180,              // 031  add #<$1,a
    0x0a8581, 0x000031,    // 032  jclr #1,x:<<$ffffc5,$31
    0x44f000, 0xffffb3,    // 034  move x:>$ffffb3,x0
    0x077084, 0x000005,    // 036  movem x0,p:>$5
    0x08f485, 0x000002,    // 038  movep #>$2,x:<<$ffffc5
    0x07f08e, 0x000001,    // 03a  movem p:>$1,a
    0x60f403, 0x000bc0,    // 03c  tst a #>$bc0,r0
    0x052409,              // 03e  bne $47
    0x56f400, 0x00000a,    // 03f  move #>$a,a
    0x382000,              // 041  move #<$20,n0
    0x0bf080, 0x000180,    // 042  jsr >$180
    0x200003,              // 044  tst a
    0x0d1042, 0x000082,    // 045  bne >$c7
    0x56f000, 0x000bc1,    // 047  move x:>$bc1,a
    0x60f403, 0x000300,    // 049  tst a #>$300,r0
    0x05a412,              // 04b  beq $5d
    0x56f400, 0x000001,    // 04c  move #>$1,a
    0x0bf080, 0x000180,    // 04e  jsr >$180
    0x200003,              // 050  tst a
    0x0d1042, 0x000076,    // 051  bne >$c7
    0x07f08f, 0x000002,    // 053  movem p:>$2,b
    0x60f400, 0x000bc0,    // 055  move #>$bc0,r0
    0x0bf080, 0x000304,    // 057  jsr >$304
    0x240000,              // 059  move #<$0,x0
    0x077084, 0x000002,    // 05a  movem x0,p:>$2
    0x050c1c,              // 05c  bra $78
    0x57f000, 0x000bc3,    // 05d  move x:>$bc3,b
    0x60f40b, 0x000300,    // 05f  tst b #>$300,r0
    0x05a417,              // 061  beq $78
    0x44f413, 0x000005,    // 062  clr a #>$5,x0
    0x0140cd, 0x000001,    // 064  cmp #>$1,b
    0x202a41,              // 066  tfr x0,a ifeq
    0x44f400, 0x000006,    // 067  move #>$6,x0
    0x0140cd, 0x000002,    // 069  cmp #>$2,b
    0x202a41,              // 06b  tfr x0,a ifeq
    0x200003,              // 06c  tst a
    0x05a40b,              // 06d  beq $78
    0x0bf080, 0x000180,    // 06e  jsr >$180
    0x200003,              // 070  tst a
    0x0d1042, 0x000056,    // 071  bne >$c7
    0x60f400, 0x000bc0,    // 073  move #>$bc0,r0
    0x0bf080, 0x000304,    // 075  jsr >$304
    0x050c01,              // 077  bra $78
    0x56f000, 0x000bc2,    // 078  move x:>$bc2,a
    0x60f403, 0x000300,    // 07a  tst a #>$300,r0
    0x05a44f,              // 07c  beq $ab
    0x56f400, 0x000002,    // 07d  move #>$2,a
    0x0bf080, 0x000180,    // 07f  jsr >$180
    0x200003,              // 081  tst a
    0x0d1042, 0x000045,    // 082  bne >$c7
    0x60f400, 0x000bc0,    // 084  move #>$bc0,r0
    0x07f08f, 0x000003,    // 086  movem p:>$3,b
    0x07f084, 0x000001,    // 088  movem p:>$1,x0
    0x0bf080, 0x000304,    // 08a  jsr >$304
    0x60f400, 0x000300,    // 08c  move #>$300,r0
    0x56f400, 0x000003,    // 08e  move #>$3,a
    0x0bf080, 0x000180,    // 090  jsr >$180
    0x200003,              // 092  tst a
    0x0d1042, 0x000034,    // 093  bne >$c7
    0x07f08f, 0x000003,    // 095  movem p:>$3,b
    0x0bf080, 0x000304,    // 097  jsr >$304
    0x60f400, 0x000300,    // 099  move #>$300,r0
    0x56f400, 0x000004,    // 09b  move #>$4,a
    0x0bf080, 0x000180,    // 09d  jsr >$180
    0x200003,              // 09f  tst a
    0x0d1042, 0x000027,    // 0a0  bne >$c7
    0x07f08f, 0x000003,    // 0a2  movem p:>$3,b
    0x07f084, 0x000001,    // 0a4  movem p:>$1,x0
    0x0bf080, 0x000304,    // 0a6  jsr >$304
    0x240000,              // 0a8  move #<$0,x0
    0x077084, 0x000003,    // 0a9  movem x0,p:>$3
    0x07f08e, 0x000001,    // 0ab  movem p:>$1,a
    0x014180,              // 0ad  add #<$1,a
    0x014685,              // 0ae  cmp #<$6,a
    0x202113,              // 0af  clr a ifge
    0x07708c, 0x000001,    // 0b0  movem a1,p:>$1
    0x56f400, 0x00000b,    // 0b2  move #>$b,a
    0x0bf080, 0x000180,    // 0b4  jsr >$180
    0x56f000, 0xffffb3,    // 0b6  move x:>$ffffb3,a
    0x07f084, 0x000005,    // 0b8  movem p:>$5,x0
    0x200044,              // 0ba  sub x0,a
    0x07708c, 0x000004,    // 0bb  movem a1,p:>$4
    0x44f400, 0x0acda0,    // 0bd  move #>$acda0,x0
    0x0c1ff8,              // 0bf  cmpu x0,a
    0x0596c9,              // 0c0  blt $29
    0x44f400, 0xbbbbbb,    // 0c1  move #>$bbbbbb,x0
    0x077084, 0x000006,    // 0c3  movem x0,p:>$6
    0x050c00,              // 0c5  bra $c5

    // 0c6  nothing in this program leads here
    0x050ec3,              // 0c6  bra $29

    0x050ec2,              // 0c7  bra $29
};

/* at 180: the part that always stays */
extern const DWORD g_adwEpProgram[383] = {
    0x62f400, 0x000100,    // 180  move #>$100,r2
    0x219a00,              // 182  move a1,n2
    0x3d0100,              // 183  move #<$1,n5
    0x014085,              // 184  cmp #<$0,a
    0x05a50f,              // 185  beq $214
    0x204a00,              // 186  move (r2)+n2
    0x204a00,              // 187  move (r2)+n2
    0x07da91,              // 188  movem p:(r2)+,r1
    0x015185,              // 189  cmp #<$11,a
    0x0514ce,              // 18a  bge $1f8
    0x014685,              // 18b  cmp #<$6,a
    0x05f454,              // 18c  ble $1c0
    0x014985,              // 18d  cmp #<$9,a
    0x05a48c,              // 18e  beq $1da
    0x014a85,              // 18f  cmp #<$a,a
    0x05a44b,              // 190  beq $1bb
    0x014b85,              // 191  cmp #<$b,a
    0x05a451,              // 192  beq $1c3
    0x014c85,              // 193  cmp #<$c,a
    0x05a495,              // 194  beq $1e9
    0x014d85,              // 195  cmp #<$d,a
    0x05a498,              // 196  beq $1ee
    0x014885,              // 197  cmp #<$8,a
    0x05a45b,              // 198  beq $1d3
    0x014e85,              // 199  cmp #<$e,a
    0x05a487,              // 19a  beq $1e1
    0x014f85,              // 19b  cmp #<$f,a
    0x05a482,              // 19c  beq $1de
    0x050c4c,              // 19d  bra $1c9

    // 19e  the free room: address, words; one unused; 1
    0x000000, 0x000000, 0x000000, 0x000001,

    // 1a2  the order for the memory mover
    0x000000, 0x000000, 0x000000, 0x000000, 0x000000,

    // 1a7  room for the values that the overlays hand on
    0x000000, 0x000000, 0x000000, 0x000000, 0x000000,
    0x000000, 0x000000, 0x000000, 0x000000, 0x000000,
    0x000000, 0x000000, 0x000000, 0x000000, 0x000000,
    0x000000, 0x000000, 0x000000, 0x000000, 0x000000,
    0x07da8e,              // 1bb  movem p:(r2)+,a
    0x230400,              // 1bc  move n0,x0
    0x219845,              // 1bd  cmp x0,a a1,n0
    0x0508c6,              // 1be  bsr $224
    0x050c90,              // 1bf  bra $20f
    0x07da98,              // 1c0  movem p:(r2)+,n0
    0x05091f,              // 1c1  bsr $260
    0x050c8d,              // 1c2  bra $20f
    0x07f084, 0x000116,    // 1c3  movem p:>$116,x0
    0x0bc448,              // 1c5  bchg #8,x0
    0x077084, 0x000116,    // 1c6  movem x0,p:>$116
    0x050c87,              // 1c8  bra $20f
    0x232f00,              // 1c9  move n1,b
    0x0c1d93,              // 1ca  asl #9,b,b
    0x222400,              // 1cb  move r1,x0
    0x200048,              // 1cc  add x0,b
    0x07f08e, 0x000116,    // 1cd  movem p:>$116,a
    0x200010,              // 1cf  add b,a
    0x219100,              // 1d0  move a1,r1
    0x050893,              // 1d1  bsr $224
    0x050c5d,              // 1d2  bra $20f
    0x232e00,              // 1d3  move n1,a
    0x014085,              // 1d4  cmp #<$0,a
    0x05245a,              // 1d5  bne $20f
    0x3a0100,              // 1d6  move #<$1,n2
    0x3c0000,              // 1d7  move #<$0,n4
    0x0508c0,              // 1d8  bsr $238
    0x050c56,              // 1d9  bra $20f
    0x3a0000,              // 1da  move #<$0,n2
    0x3c0000,              // 1db  move #<$0,n4
    0x05089c,              // 1dc  bsr $238
    0x050c52,              // 1dd  bra $20f
    0x61f400, 0x0001ab,    // 1de  move #>$1ab,r1
    0x050c03,              // 1e0  bra $1e3
    0x61f400, 0x0001af,    // 1e1  move #>$1af,r1
    0x06d810, 0x000004,    // 1e3  dor n0,$1e8
    0x44d800,              // 1e5  move x:(r0)+,x0
    0x075984,              // 1e6  movem x0,p:(r1)+
    0x000000,              // 1e7  nop
    0x050c47,              // 1e8  bra $20f
    0x3a0000,              // 1e9  move #<$0,n2
    0x3c0100,              // 1ea  move #<$1,n4
    0x3d0000,              // 1eb  move #<$0,n5
    0x05088c,              // 1ec  bsr $238
    0x050c42,              // 1ed  bra $20f
    0x3a0000,              // 1ee  move #<$0,n2
    0x3c0000,              // 1ef  move #<$0,n4
    0x050888,              // 1f0  bsr $238
    0x050c1e,              // 1f1  bra $20f

    // 1f2  the routines for the orders from 17 on, chosen by b (1 to 6)
    0x000224, 0x00022e, 0x00024a, 0x000255, 0x000260, 0x00026b,
    0x01408d,              // 1f8  cmp #<$0,b
    0x05a408,              // 1f9  beq $201
    0x21bc00,              // 1fa  move b1,n4
    0x64f400, 0x0001f1,    // 1fb  move #>$1f1,r4
    0x204900,              // 1fd  move (r1)+n1
    0x07ec96,              // 1fe  movem p:(r4+n4),r6
    0x0be680,              // 1ff  jsr (r6)
    0x050c0f,              // 200  bra $20f
    0x230f00,              // 201  move n0,b
    0x07f08e, 0x00019f,    // 202  movem p:>$19f,a
    0x07f084, 0x00019e,    // 204  movem p:>$19e,x0
    0x200014,              // 206  sub b,a
    0x05940a,              // 207  blt $211
    0x205248,              // 208  add x0,b (r2)-
    0x075a84,              // 209  movem x0,p:(r2)+
    0x075a98,              // 20a  movem n0,p:(r2)+
    0x07708c, 0x00019f,    // 20b  movem a1,p:>$19f
    0x07708d, 0x00019e,    // 20d  movem b1,p:>$19e
    0x200013,              // 20f  clr a
    0x00000c,              // 210  rts
    0x56f400, 0x000004,    // 211  move #>$4,a
    0x00000c,              // 213  rts
    0x07f084, 0x000122,    // 214  movem p:>$122,x0
    0x077084, 0x00019e,    // 216  movem x0,p:>$19e
    0x07f084, 0x000123,    // 218  movem p:>$123,x0
    0x077084, 0x00019f,    // 21a  movem x0,p:>$19f
    0x60f413, 0x000122,    // 21c  clr a #>$122,r0
    0x061e90, 0x000002,    // 21e  dor #30,$221
    0x07588e,              // 220  movem a,p:(r0)+
    0x0d1080, 0x0000ce,    // 221  bsr >$2ef
    0x050fcc,              // 223  bra $20f

    0x64f400, 0x0001a2,    // 224  move #>$1a2,r4
    0x220c00,              // 226  move r0,a1
    0x014080,              // 227  add #<$0,a
    0x219000,              // 228  move a1,r0
    0x0bf080, 0x000276,    // 229  jsr >$276
    0x0bf080, 0x0002e1,    // 22b  jsr >$2e1
    0x00000c,              // 22d  rts

    0x64f400, 0x0001a2,    // 22e  move #>$1a2,r4
    0x220c00,              // 230  move r0,a1
    0x014080,              // 231  add #<$0,a
    0x219000,              // 232  move a1,r0
    0x0bf080, 0x000288,    // 233  jsr >$288
    0x0bf080, 0x0002e1,    // 235  jsr >$2e1
    0x00000c,              // 237  rts

    0x64f400, 0x0001a2,    // 238  move #>$1a2,r4
    0x220c00,              // 23a  move r0,a1
    0x014080,              // 23b  add #<$0,a
    0x219000,              // 23c  move a1,r0
    0x234e00,              // 23d  move n2,a
    0x014085,              // 23e  cmp #<$0,a
    0x0d1042, 0x000006,    // 23f  bne >$245
    0x0bf080, 0x00029a,    // 241  jsr >$29a
    0x0d10c0, 0x000004,    // 243  bra >$247
    0x0bf080, 0x0002b1,    // 245  jsr >$2b1
    0x0bf080, 0x0002e1,    // 247  jsr >$2e1
    0x00000c,              // 249  rts

    0x64f400, 0x0001a2,    // 24a  move #>$1a2,r4
    0x220c00,              // 24c  move r0,a1
    0x0140c0, 0x001800,    // 24d  add #>$1800,a
    0x219000,              // 24f  move a1,r0
    0x0bf080, 0x000276,    // 250  jsr >$276
    0x0bf080, 0x0002e1,    // 252  jsr >$2e1
    0x00000c,              // 254  rts

    0x64f400, 0x0001a2,    // 255  move #>$1a2,r4
    0x220c00,              // 257  move r0,a1
    0x0140c0, 0x001800,    // 258  add #>$1800,a
    0x219000,              // 25a  move a1,r0
    0x0bf080, 0x000288,    // 25b  jsr >$288
    0x0bf080, 0x0002e1,    // 25d  jsr >$2e1
    0x00000c,              // 25f  rts

    0x64f400, 0x0001a2,    // 260  move #>$1a2,r4
    0x220c00,              // 262  move r0,a1
    0x0140c0, 0x002800,    // 263  add #>$2800,a
    0x219000,              // 265  move a1,r0
    0x0bf080, 0x000276,    // 266  jsr >$276
    0x0bf080, 0x0002e1,    // 268  jsr >$2e1
    0x00000c,              // 26a  rts

    0x64f400, 0x0001a2,    // 26b  move #>$1a2,r4
    0x220c00,              // 26d  move r0,a1
    0x0140c0, 0x002800,    // 26e  add #>$2800,a
    0x219000,              // 270  move a1,r0
    0x0bf080, 0x000288,    // 271  jsr >$288
    0x0bf080, 0x0002e1,    // 273  jsr >$2e1
    0x00000c,              // 275  rts

    0x0bf080, 0x0002d0,    // 276  jsr >$2d0
    0x229500,              // 278  move r4,r5
    0x228c00,              // 279  move r4,a1
    0x0140c6, 0x003fff,    // 27a  and #>$3fff,a
    0x0140c2, 0x004000,    // 27c  or #>$4000,a
    0x075d8c,              // 27e  movem a1,p:(r5)+
    0x54f400, 0x005be0,    // 27f  move #>$5be0,a1
    0x075d8c,              // 281  movem a1,p:(r5)+
    0x075d98,              // 282  movem n0,p:(r5)+
    0x075d90,              // 283  movem r0,p:(r5)+
    0x222e00,              // 284  move r1,a
    0x0c1e84,              // 285  lsl #2,a
    0x075d8c,              // 286  movem a1,p:(r5)+
    0x00000c,              // 287  rts

    0x0bf080, 0x0002d0,    // 288  jsr >$2d0
    0x229500,              // 28a  move r4,r5
    0x228c00,              // 28b  move r4,a1
    0x0140c6, 0x003fff,    // 28c  and #>$3fff,a
    0x0140c2, 0x004000,    // 28e  or #>$4000,a
    0x075d8c,              // 290  movem a1,p:(r5)+
    0x54f400, 0x005be2,    // 291  move #>$5be2,a1
    0x075d8c,              // 293  movem a1,p:(r5)+
    0x075d98,              // 294  movem n0,p:(r5)+
    0x075d90,              // 295  movem r0,p:(r5)+
    0x222e00,              // 296  move r1,a
    0x0c1e84,              // 297  lsl #2,a
    0x075d8c,              // 298  movem a1,p:(r5)+
    0x00000c,              // 299  rts

    0x0bf080, 0x0002d0,    // 29a  jsr >$2d0
    0x229500,              // 29c  move r4,r5
    0x228c00,              // 29d  move r4,a1
    0x0140c6, 0x003fff,    // 29e  and #>$3fff,a
    0x0140c2, 0x004000,    // 2a0  or #>$4000,a
    0x075d8c,              // 2a2  movem a1,p:(r5)+
    0x54f400, 0x004602,    // 2a3  move #>$4602,a1
    0x222f00,              // 2a5  move r1,b
    0x0c1e8b,              // 2a6  lsl #5,b
    0x21e500,              // 2a7  move b,x1
    0x200062,              // 2a8  or x1,a
    0x075d8c,              // 2a9  movem a1,p:(r5)+
    0x075d98,              // 2aa  movem n0,p:(r5)+
    0x238e00,              // 2ab  move n4,a
    0x0c1e9c,              // 2ac  lsl #14,a
    0x220400,              // 2ad  move r0,x0
    0x200040,              // 2ae  add x0,a
    0x075d8c,              // 2af  movem a1,p:(r5)+
    0x00000c,              // 2b0  rts

    0x0bf080, 0x0002d0,    // 2b1  jsr >$2d0
    0x229500,              // 2b3  move r4,r5
    0x228c00,              // 2b4  move r4,a1
    0x0140c6, 0x003fff,    // 2b5  and #>$3fff,a
    0x0140c2, 0x004000,    // 2b7  or #>$4000,a
    0x075d8c,              // 2b9  movem a1,p:(r5)+
    0x54f400, 0x000603,    // 2ba  move #>$603,a1
    0x222f00,              // 2bc  move r1,b
    0x0c1e8b,              // 2bd  lsl #5,b
    0x21e500,              // 2be  move b,x1
    0x200062,              // 2bf  or x1,a
    0x230f00,              // 2c0  move n0,b
    0x0c1e9d,              // 2c1  lsl #14,b
    0x21e500,              // 2c2  move b,x1
    0x200062,              // 2c3  or x1,a
    0x075d8c,              // 2c4  movem a1,p:(r5)+
    0x230f00,              // 2c5  move n0,b
    0x0c1e89,              // 2c6  lsl #4,b
    0x234500,              // 2c7  move n2,x1
    0x200068,              // 2c8  add x1,b
    0x075d8d,              // 2c9  movem b1,p:(r5)+
    0x238e00,              // 2ca  move n4,a
    0x0c1e9c,              // 2cb  lsl #14,a
    0x220400,              // 2cc  move r0,x0
    0x200040,              // 2cd  add x0,a
    0x075d8c,              // 2ce  movem a1,p:(r5)+
    0x00000c,              // 2cf  rts

    0x0a96a4, 0x0002d0,    // 2d0  jset #4,x:<<$ffffd6,$2d0
    0x08f485, 0x000080,    // 2d2  movep #>$80,x:<<$ffffc5
    0x00000c,              // 2d4  rts

    0x08f496, 0x000001,    // 2d5  movep #>$1,x:<<$ffffd6
    0x0a9684, 0x0002d7,    // 2d7  jclr #4,x:<<$ffffd6,$2d7
    0x00000c,              // 2d9  rts

    0x0a85aa, 0x0002fe,    // 2da  jset #10,x:<<$ffffc5,$2fe
    0x0a8587, 0x0002da,    // 2dc  jclr #7,x:<<$ffffc5,$2da
    0x08f485, 0x000080,    // 2de  movep #>$80,x:<<$ffffc5
    0x00000c,              // 2e0  rts

    0x228e00,              // 2e1  move r4,a
    0x0140c0, 0x002800,    // 2e2  add #>$2800,a
    0x08ce14,              // 2e4  movep a,x:<<$ffffd4
    0x0bf080, 0x0002d5,    // 2e5  jsr >$2d5
    0x20001b,              // 2e7  clr b
    0x23af00,              // 2e8  move n5,b
    0x01408d,              // 2e9  cmp #<$0,b
    0x0d104a, 0x000004,    // 2ea  beq >$2ee
    0x0bf080, 0x0002da,    // 2ec  jsr >$2da
    0x00000c,              // 2ee  rts

    0x08f485, 0x000fff,    // 2ef  movep #>$fff,x:<<$ffffc5
    0x08f484, 0x000001,    // 2f1  movep #>$1,x:<<$ffffc4
    0x08f48a, 0x000000,    // 2f3  movep #>$0,x:<<$ffffca
    0x44f400, 0x004000,    // 2f5  move #>$4000,x0
    0x447000, 0xffffd5,    // 2f7  move x0,x:>$ffffd5
    0x447000, 0xffffd4,    // 2f9  move x0,x:>$ffffd4
    0x08f497, 0x000000,    // 2fb  movep #>$0,x:<<$ffffd7
    0x00000c,              // 2fd  rts

    0x050c00,              // 2fe  bra $2fe
};

/* number 1: filters and volume of the channels */
extern const DWORD g_adwEpOverlay0[754] = {
    0xd01b40, 0x0002f2, 0x010172, 0xf7f511,  // the mark, words in all, number of the overlay and 0x172, checksum: all words together give 0 in 24 bits

    0x050c40,              // 304  bra $324

    // 305  volumes from -30 to 0 decibels, one apart: 10^((i - 30) / 20) as fractions of 800000, rounded; the last one is the largest fraction there is
    0x040c37, 0x048aa7, 0x051884, 0x05b7b1, 0x066a4a, 0x0732ae, 0x081385, 0x090fcc,
    0x0a2adb, 0x0b6873, 0x0ccccd, 0x0e5ca1, 0x101d3f, 0x12149a, 0x144961, 0x16c311,
    0x198a13, 0x1ca7d7, 0x2026f3, 0x241347, 0x287a27, 0x2d6a86, 0x32f52d, 0x392cee,
    0x4026e7, 0x47facd, 0x50c336, 0x5a9df8, 0x65ac8c, 0x721483, 0x7fffff,
    0x607000, 0x00062e,    // 324  move r0,x:>$62e
    0x20000b,              // 326  tst b
    0x05a406,              // 327  beq $32d
    0x44f400, 0x008002,    // 328  move #>$8002,x0
    0x447000, 0x000604,    // 32a  move x0,x:>$604
    0x050c05,              // 32c  bra $331
    0x44f400, 0x000002,    // 32d  move #>$2,x0
    0x447000, 0x000604,    // 32f  move x0,x:>$604
    0x44f400, 0x00000a,    // 331  move #>$a,x0
    0x447000, 0x000600,    // 333  move x0,x:>$600
    0x44f400, 0x00060a,    // 335  move #>$60a,x0
    0x447000, 0x000601,    // 337  move x0,x:>$601
    0x44f400, 0x000610,    // 339  move #>$610,x0
    0x447000, 0x000602,    // 33b  move x0,x:>$602
    0x44f400, 0x000616,    // 33d  move #>$616,x0
    0x447000, 0x000603,    // 33f  move x0,x:>$603
    0x44f400, 0x00061c,    // 341  move #>$61c,x0
    0x447000, 0x000605,    // 343  move x0,x:>$605
    0x44f400, 0x000622,    // 345  move #>$622,x0
    0x447000, 0x000606,    // 347  move x0,x:>$606
    0x44f400, 0x000628,    // 349  move #>$628,x0
    0x447000, 0x000607,    // 34b  move x0,x:>$607
    0x44f400, 0x000000,    // 34d  move #>$0,x0
    0x447000, 0x000608,    // 34f  move x0,x:>$608
    0x44f400, 0x000100,    // 351  move #>$100,x0
    0x447000, 0x000609,    // 353  move x0,x:>$609
    0x60f400, 0x00060a,    // 355  move #>$60a,r0
    0x44f400, 0x000000,    // 357  move #>$0,x0
    0x445800,              // 359  move x0,x:(r0)+
    0x44f400, 0x000100,    // 35a  move #>$100,x0
    0x445800,              // 35c  move x0,x:(r0)+
    0x44f400, 0x000200,    // 35d  move #>$200,x0
    0x445800,              // 35f  move x0,x:(r0)+
    0x44f400, 0x000300,    // 360  move #>$300,x0
    0x445800,              // 362  move x0,x:(r0)+
    0x44f400, 0x000400,    // 363  move #>$400,x0
    0x445800,              // 365  move x0,x:(r0)+
    0x44f400, 0xffffff,    // 366  move #>$ffffff,x0
    0x446000,              // 368  move x0,x:(r0)
    0x60f400, 0x000610,    // 369  move #>$610,r0
    0x44f400, 0x000001,    // 36b  move #>$1,x0
    0x445800,              // 36d  move x0,x:(r0)+
    0x445800,              // 36e  move x0,x:(r0)+
    0x445800,              // 36f  move x0,x:(r0)+
    0x445800,              // 370  move x0,x:(r0)+
    0x445800,              // 371  move x0,x:(r0)+
    0x240000,              // 372  move #<$0,x0
    0x446000,              // 373  move x0,x:(r0)
    0x60f400, 0x000616,    // 374  move #>$616,r0
    0x44f400, 0xffffff,    // 376  move #>$ffffff,x0
    0x445800,              // 378  move x0,x:(r0)+
    0x445800,              // 379  move x0,x:(r0)+
    0x445800,              // 37a  move x0,x:(r0)+
    0x445800,              // 37b  move x0,x:(r0)+
    0x445800,              // 37c  move x0,x:(r0)+
    0x446000,              // 37d  move x0,x:(r0)
    0x60f400, 0x00061c,    // 37e  move #>$61c,r0
    0x44f400, 0x000400,    // 380  move #>$400,x0
    0x445800,              // 382  move x0,x:(r0)+
    0x44f400, 0xffffff,    // 383  move #>$ffffff,x0
    0x445800,              // 385  move x0,x:(r0)+
    0x44f400, 0x000500,    // 386  move #>$500,x0
    0x445800,              // 388  move x0,x:(r0)+
    0x44f400, 0xffffff,    // 389  move #>$ffffff,x0
    0x445800,              // 38b  move x0,x:(r0)+
    0x44f400, 0xffffff,    // 38c  move #>$ffffff,x0
    0x445800,              // 38e  move x0,x:(r0)+
    0x44f400, 0xffffff,    // 38f  move #>$ffffff,x0
    0x445800,              // 391  move x0,x:(r0)+
    0x60f400, 0x000622,    // 392  move #>$622,r0
    0x44f400, 0x000001,    // 394  move #>$1,x0
    0x445800,              // 396  move x0,x:(r0)+
    0x240000,              // 397  move #<$0,x0
    0x445800,              // 398  move x0,x:(r0)+
    0x44f400, 0x000001,    // 399  move #>$1,x0
    0x445800,              // 39b  move x0,x:(r0)+
    0x240000,              // 39c  move #<$0,x0
    0x445800,              // 39d  move x0,x:(r0)+
    0x240000,              // 39e  move #<$0,x0
    0x445800,              // 39f  move x0,x:(r0)+
    0x240000,              // 3a0  move #<$0,x0
    0x445800,              // 3a1  move x0,x:(r0)+
    0x60f400, 0x000628,    // 3a2  move #>$628,r0
    0x44f400, 0xffffff,    // 3a4  move #>$ffffff,x0
    0x445800,              // 3a6  move x0,x:(r0)+
    0x445800,              // 3a7  move x0,x:(r0)+
    0x445800,              // 3a8  move x0,x:(r0)+
    0x445800,              // 3a9  move x0,x:(r0)+
    0x445800,              // 3aa  move x0,x:(r0)+
    0x445800,              // 3ab  move x0,x:(r0)+
    0x56f400, 0x000007,    // 3ac  move #>$7,a
    0x60f400, 0x000000,    // 3ae  move #>$0,r0
    0x70f400, 0x000100,    // 3b0  move #>$100,n0
    0x390000,              // 3b2  move #<$0,n1
    0x0d0180,              // 3b3  jsr $180
    0x56f400, 0x000007,    // 3b4  move #>$7,a
    0x60f400, 0x000100,    // 3b6  move #>$100,r0
    0x70f400, 0x000100,    // 3b8  move #>$100,n0
    0x390100,              // 3ba  move #<$1,n1
    0x0d0180,              // 3bb  jsr $180
    0x56f400, 0x000007,    // 3bc  move #>$7,a
    0x60f400, 0x000200,    // 3be  move #>$200,r0
    0x70f400, 0x000100,    // 3c0  move #>$100,n0
    0x390200,              // 3c2  move #<$2,n1
    0x0d0180,              // 3c3  jsr $180
    0x56f400, 0x000007,    // 3c4  move #>$7,a
    0x60f400, 0x000300,    // 3c6  move #>$300,r0
    0x70f400, 0x000100,    // 3c8  move #>$100,n0
    0x390300,              // 3ca  move #<$3,n1
    0x0d0180,              // 3cb  jsr $180
    0x56f400, 0x000007,    // 3cc  move #>$7,a
    0x60f400, 0x000400,    // 3ce  move #>$400,r0
    0x70f400, 0x000100,    // 3d0  move #>$100,n0
    0x390400,              // 3d2  move #<$4,n1
    0x0d0180,              // 3d3  jsr $180
    0x62f013, 0x00062e,    // 3d4  clr a x:>$62e,r2
    0x021adc,              // 3d6  move x:(r2+7),a1
    0x44f400, 0x000001,    // 3d7  move #>$1,x0
    0x200045,              // 3d9  cmp x0,a
    0x202941,              // 3da  tfr x0,a iflt
    0x44f400, 0x00001f,    // 3db  move #>$1f,x0
    0x200045,              // 3dd  cmp x0,a
    0x202741,              // 3de  tfr x0,a ifgt
    0x219800,              // 3df  move a1,n0
    0x60f400, 0x000305,    // 3e0  move #>$305,r0
    0x07e885,              // 3e2  movem p:(r0+n0),x1
    0x050897,              // 3e3  bsr $43a
    0x60f413, 0x000600,    // 3e4  clr a #>$600,r0
    0x57f400, 0x000016,    // 3e6  move #>$16,b
    0x0d1080, 0x00005b,    // 3e8  bsr >$443
    0x62f413, 0x000400,    // 3ea  clr a #>$400,r2
    0x20001b,              // 3ec  clr b
    0x060091, 0x000005,    // 3ed  dor #256,$3f3
    0x44da00,              // 3ef  move x:(r2)+,x0
    0x20008a,              // 3f0  mac x0,x0,b
    0x200047,              // 3f1  cmpm x0,a
    0x029040,              // 3f2  tlt x0,a
    0x200026,              // 3f3  abs a
    0x0c1c91,              // 3f4  asr #8,b,b
    0x567000, 0x00062f,    // 3f5  move a,x:>$62f
    0x21a700,              // 3f7  move b1,y1
    0x212600,              // 3f8  move b0,y0
    0x2f4013,              // 3f9  clr a #<$40,b
    0x061790, 0x000009,    // 3fa  dor #23,$404
    0x21c510,              // 3fc  add b,a a,x1
    0x000000,              // 3fd  nop
    0x21c400,              // 3fe  move a,x0
    0x200084,              // 3ff  mpy -x0,x0,a
    0x200030,              // 400  add y,a
    0x20ae00,              // 401  move x1,a
    0x202110,              // 402  add b,a ifge
    0x20002a,              // 403  asr b
    0x567000, 0x000631,    // 404  move a,x:>$631
    0x62f413, 0x000500,    // 406  clr a #>$500,r2
    0x20001b,              // 408  clr b
    0x060091, 0x000005,    // 409  dor #256,$40f
    0x44da00,              // 40b  move x:(r2)+,x0
    0x20008a,              // 40c  mac x0,x0,b
    0x200047,              // 40d  cmpm x0,a
    0x029040,              // 40e  tlt x0,a
    0x200026,              // 40f  abs a
    0x0c1c91,              // 410  asr #8,b,b
    0x567000, 0x000630,    // 411  move a,x:>$630
    0x21a700,              // 413  move b1,y1
    0x212600,              // 414  move b0,y0
    0x2f4013,              // 415  clr a #<$40,b
    0x061790, 0x000009,    // 416  dor #23,$420
    0x21c510,              // 418  add b,a a,x1
    0x000000,              // 419  nop
    0x21c400,              // 41a  move a,x0
    0x200084,              // 41b  mpy -x0,x0,a
    0x200030,              // 41c  add y,a
    0x20ae00,              // 41d  move x1,a
    0x202110,              // 41e  add b,a ifge
    0x20002a,              // 41f  asr b
    0x567000, 0x000632,    // 420  move a,x:>$632
    0x56f400, 0x000008,    // 422  move #>$8,a
    0x60f400, 0x000400,    // 424  move #>$400,r0
    0x70f400, 0x000100,    // 426  move #>$100,n0
    0x390000,              // 428  move #<$0,n1
    0x0d0180,              // 429  jsr $180
    0x56f400, 0x000008,    // 42a  move #>$8,a
    0x60f400, 0x000500,    // 42c  move #>$500,r0
    0x70f400, 0x000100,    // 42e  move #>$100,n0
    0x390100,              // 430  move #<$1,n1
    0x0d0180,              // 431  jsr $180
    0x56f400, 0x00000f,    // 432  move #>$f,a
    0x60f400, 0x00062f,    // 434  move #>$62f,r0
    0x380400,              // 436  move #<$4,n0
    0x390000,              // 437  move #<$0,n1
    0x0d0180,              // 438  jsr $180
    0x00000c,              // 439  rts

    0x60f400, 0x000000,    // 43a  move #>$0,r0
    0x068092, 0x000005,    // 43c  dor #640,$442
    0x44d800,              // 43e  move x:(r0)+,x0
    0x46d0a1,              // 43f  mpyr x1,x0,a x:(r0)-,y0
    0x5658e9,              // 440  mpyr x1,y0,b a,x:(r0)+
    0x575800,              // 441  move b,x:(r0)+
    0x00000c,              // 442  rts

    0x05f420, 0xffffff,    // 443  movec #>$ffffff,m0
    0x0461a0,              // 445  movec m0,m1
    0x0462a0,              // 446  movec m0,m2
    0x0464a0,              // 447  movec m0,m4
    0x0465a0,              // 448  movec m0,m5
    0x0466a0,              // 449  movec m0,m6
    0x00f3b8,              // 44a  andi #$f3,mr
    0x44f400, 0x000016,    // 44b  move #>$16,x0
    0x20004d,              // 44d  cmp x0,b
    0x0d104a, 0x000008,    // 44e  beq >$456
    0x300000,              // 450  move #<$0,r0
    0x56f400, 0x000000,    // 451  move #>$0,a
    0x57f400, 0xffffff,    // 453  move #>$ffffff,b
    0x00000c,              // 455  rts
    0x0d1080, 0x0000b8,    // 456  bsr >$50e
    0x56f000, 0x000636,    // 458  move x:>$636,a
    0x200003,              // 45a  tst a
    0x05a406,              // 45b  beq $461
    0x0d1080, 0x000150,    // 45c  bsr >$5ac
    0x0d1080, 0x00012f,    // 45e  bsr >$58d
    0x050c03,              // 460  bra $463
    0x0d1080, 0x000153,    // 461  bsr >$5b4
    0x0d1080, 0x000130,    // 463  bsr >$593
    0x56f000, 0x000637,    // 465  move x:>$637,a
    0x014085,              // 467  cmp #<$0,a
    0x05a417,              // 468  beq $47f
    0x66f000, 0x000633,    // 469  move x:>$633,r6
    0x3e0300,              // 46b  move #<$3,n6
    0x60ee00,              // 46c  move x:(r6+n6),r0
    0x3e0400,              // 46d  move #<$4,n6
    0x61ee00,              // 46e  move x:(r6+n6),r1
    0x66f000, 0x000634,    // 46f  move x:>$634,r6
    0x3e0300,              // 471  move #<$3,n6
    0x70ee00,              // 472  move x:(r6+n6),n0
    0x3e0400,              // 473  move #<$4,n6
    0x71ee00,              // 474  move x:(r6+n6),n1
    0x46f400, 0x5a827a,    // 475  move #>$5a827a,y0
    0x62f000, 0x00063c,    // 477  move x:>$63c,r2
    0x06d210, 0x000005,    // 479  dor r2,$47f
    0x44e000,              // 47b  move x:(r0),x0
    0x44c9d0,              // 47c  mpy y0,x0,a x:(r1)+n1,x0
    0x2000d3,              // 47d  macr y0,x0,a
    0x564800,              // 47e  move a,x:(r0)+n0
    0x66f000, 0x000633,    // 47f  move x:>$633,r6
    0x3e0000,              // 481  move #<$0,n6
    0x60ee00,              // 482  move x:(r6+n6),r0
    0x3e0200,              // 483  move #<$2,n6
    0x61ee00,              // 484  move x:(r6+n6),r1
    0x3e0100,              // 485  move #<$1,n6
    0x62ee00,              // 486  move x:(r6+n6),r2
    0x66f000, 0x000638,    // 487  move x:>$638,r6
    0x3e0000,              // 489  move #<$0,n6
    0x64ee00,              // 48a  move x:(r6+n6),r4
    0x3e0200,              // 48b  move #<$2,n6
    0x65ee00,              // 48c  move x:(r6+n6),r5
    0x66f000, 0x000634,    // 48d  move x:>$634,r6
    0x3e0000,              // 48f  move #<$0,n6
    0x70ee00,              // 490  move x:(r6+n6),n0
    0x3e0200,              // 491  move #<$2,n6
    0x71ee00,              // 492  move x:(r6+n6),n1
    0x3e0100,              // 493  move #<$1,n6
    0x72ee00,              // 494  move x:(r6+n6),n2
    0x66f000, 0x000639,    // 495  move x:>$639,r6
    0x3e0000,              // 497  move #<$0,n6
    0x74ee00,              // 498  move x:(r6+n6),n4
    0x76f400, 0x000002,    // 499  move #>$2,n6
    0x75ee00,              // 49b  move x:(r6+n6),n5
    0x45f400, 0x5a827a,    // 49c  move #>$5a827a,x1
    0x66f000, 0x00063c,    // 49e  move x:>$63c,r6
    0x06d600, 0x0004a6,    // 4a0  do r6,$4a7
    0x44ca00,              // 4a2  move x:(r2)+n2,x0
    0x56c800,              // 4a3  move x:(r0)+n0,a
    0x57c9a3,              // 4a4  macr x1,x0,a x:(r1)+n1,b
    0x564cab,              // 4a5  macr x1,x0,b a,x:(r4)+n4
    0x574d00,              // 4a6  move b,x:(r5)+n5
    0x61f400, 0x00063d,    // 4a7  move #>$63d,r1
    0x65f000, 0x00068b,    // 4a9  move x:>$68b,r5
    0x62f400, 0x000671,    // 4ab  move #>$671,r2
    0x66f000, 0x000638,    // 4ad  move x:>$638,r6
    0x3e0000,              // 4af  move #<$0,n6
    0x60ee00,              // 4b0  move x:(r6+n6),r0
    0x221400,              // 4b1  move r0,r4
    0x66f000, 0x000639,    // 4b2  move x:>$639,r6
    0x70ee00,              // 4b4  move x:(r6+n6),n0
    0x231c00,              // 4b5  move n0,n4
    0x50f000, 0x00063c,    // 4b6  move x:>$63c,a0
    0x00000a,              // 4b8  dec a
    0x211e00,              // 4b9  move a0,n6
    0x72f400, 0x000004,    // 4ba  move #>$4,n2
    0x0bf080, 0x0005ca,    // 4bc  jsr >$5ca
    0x61f400, 0x00064d,    // 4be  move #>$64d,r1
    0x65f000, 0x00068b,    // 4c0  move x:>$68b,r5
    0x62f400, 0x000679,    // 4c2  move #>$679,r2
    0x66f000, 0x000638,    // 4c4  move x:>$638,r6
    0x3e0200,              // 4c6  move #<$2,n6
    0x60ee00,              // 4c7  move x:(r6+n6),r0
    0x221400,              // 4c8  move r0,r4
    0x66f000, 0x000639,    // 4c9  move x:>$639,r6
    0x70ee00,              // 4cb  move x:(r6+n6),n0
    0x231c00,              // 4cc  move n0,n4
    0x50f000, 0x00063c,    // 4cd  move x:>$63c,a0
    0x00000a,              // 4cf  dec a
    0x211e00,              // 4d0  move a0,n6
    0x72f400, 0x000004,    // 4d1  move #>$4,n2
    0x0bf080, 0x0005ca,    // 4d3  jsr >$5ca
    0x61f400, 0x00065d,    // 4d5  move #>$65d,r1
    0x65f000, 0x00068c,    // 4d7  move x:>$68c,r5
    0x62f400, 0x000681,    // 4d9  move #>$681,r2
    0x66f000, 0x000633,    // 4db  move x:>$633,r6
    0x3e0300,              // 4dd  move #<$3,n6
    0x60ee00,              // 4de  move x:(r6+n6),r0
    0x221400,              // 4df  move r0,r4
    0x66f000, 0x000634,    // 4e0  move x:>$634,r6
    0x70ee00,              // 4e2  move x:(r6+n6),n0
    0x231c00,              // 4e3  move n0,n4
    0x50f000, 0x00063c,    // 4e4  move x:>$63c,a0
    0x00000a,              // 4e6  dec a
    0x211e00,              // 4e7  move a0,n6
    0x72f400, 0x000005,    // 4e8  move #>$5,n2
    0x0bf080, 0x0005ca,    // 4ea  jsr >$5ca
    0x66f000, 0x000638,    // 4ec  move x:>$638,r6
    0x3e0000,              // 4ee  move #<$0,n6
    0x60ee00,              // 4ef  move x:(r6+n6),r0
    0x3e0200,              // 4f0  move #<$2,n6
    0x61ee00,              // 4f1  move x:(r6+n6),r1
    0x66f000, 0x000633,    // 4f2  move x:>$633,r6
    0x3e0300,              // 4f4  move #<$3,n6
    0x62ee00,              // 4f5  move x:(r6+n6),r2
    0x66f000, 0x000639,    // 4f6  move x:>$639,r6
    0x3e0000,              // 4f8  move #<$0,n6
    0x70ee00,              // 4f9  move x:(r6+n6),n0
    0x3e0200,              // 4fa  move #<$2,n6
    0x71ee00,              // 4fb  move x:(r6+n6),n1
    0x66f000, 0x000634,    // 4fc  move x:>$634,r6
    0x3e0300,              // 4fe  move #<$3,n6
    0x72ee00,              // 4ff  move x:(r6+n6),n2
    0x45f400, 0x5a827a,    // 500  move #>$5a827a,x1
    0x64f000, 0x00063c,    // 502  move x:>$63c,r4
    0x06d400, 0x00050a,    // 504  do r4,$50b
    0x44ca00,              // 506  move x:(r2)+n2,x0
    0x56e000,              // 507  move x:(r0),a
    0x57e1a3,              // 508  macr x1,x0,a x:(r1),b
    0x5648af,              // 509  macr -x1,x0,b a,x:(r0)+n0
    0x574900,              // 50a  move b,x:(r1)+n1
    0x0d1080, 0x0000b4,    // 50b  bsr >$5bf
    0x00000c,              // 50d  rts

    0x205800,              // 50e  move (r0)+
    0x44d800,              // 50f  move x:(r0)+,x0
    0x447000, 0x000633,    // 510  move x0,x:>$633
    0x44d800,              // 512  move x:(r0)+,x0
    0x447000, 0x000634,    // 513  move x0,x:>$634
    0x44d800,              // 515  move x:(r0)+,x0
    0x447000, 0x000635,    // 516  move x0,x:>$635
    0x57d800,              // 518  move x:(r0)+,b
    0x0c1890, 0x001027,    // 519  extractu #>$1027,b,a
    0x507000, 0x000636,    // 51b  move a0,x:>$636
    0x0c1890, 0x001019,    // 51d  extractu #>$1019,b,a
    0x507000, 0x000637,    // 51f  move a0,x:>$637
    0x44d800,              // 521  move x:(r0)+,x0
    0x447000, 0x000638,    // 522  move x0,x:>$638
    0x44d800,              // 524  move x:(r0)+,x0
    0x447000, 0x000639,    // 525  move x0,x:>$639
    0x44d800,              // 527  move x:(r0)+,x0
    0x447000, 0x00063a,    // 528  move x0,x:>$63a
    0x57d800,              // 52a  move x:(r0)+,b
    0x0c1890, 0x002024,    // 52b  extractu #>$2024,b,a
    0x507000, 0x00063b,    // 52d  move a0,x:>$63b
    0x44d800,              // 52f  move x:(r0)+,x0
    0x447000, 0x00063c,    // 530  move x0,x:>$63c
    0x00000c,              // 532  rts

    // 533  filters, 18 sections of five factors as fractions with sign. Those of the form a b b a 1 look like all-pass sections: they turn the phase and leave the loudness
    0xc0958d, 0x000000, 0x7ed4e5, 0xc00000, 0x000000,
    0x4fe24a, 0x3f67cc, 0x3f67cc, 0x4fe24a, 0x7fffff,
    0x855be8, 0x756638, 0x756638, 0x855be8, 0x7fffff,
    0xea1f92, 0xe2404b, 0xe2404b, 0xea1f92, 0x7fffff,
    0x812b1b, 0x7dac85, 0x7ed594, 0x812a6c, 0x7ed594,
    0x4fe24a, 0x3f67cc, 0x579426, 0x55ff7f, 0x579426,
    0x4fe24a, 0x3f67cc, 0x579426, 0x55ff7f, 0x579426,
    0x823e22, 0x7b876d, 0x7b876d, 0x823e22, 0x7fffff,
    0xb23b5e, 0x27f74f, 0x27f74f, 0xb23b5e, 0x7fffff,
    0xc08974, 0x000000, 0x7eed19, 0xc00000, 0x000000,
    0x462af8, 0x378620, 0x378620, 0x462af8, 0x7fffff,
    0x84ef9e, 0x763a35, 0x763a35, 0x84ef9e, 0x7fffff,
    0xe648fe, 0xe4b78a, 0xe4b78a, 0xe648fe, 0x7fffff,
    0x8112e7, 0x7ddc7f, 0x7eedac, 0x811254, 0x7eedac,
    0x462af8, 0x378620, 0x511df3, 0x4ef590, 0x511df3,
    0x462af8, 0x378620, 0x511df3, 0x4ef590, 0x511df3,
    0x82101a, 0x7be2ed, 0x7be2ed, 0x82101a, 0x7fffff,
    0xaf2efc, 0x2c7800, 0x2c7800, 0xaf2efc, 0x7fffff,

    0x61f413, 0x00063d,    // 58d  clr a #>$63d,r1
    0x064e90, 0x000002,    // 58f  dor #78,$592
    0x565900,              // 591  move a,x:(r1)+
    0x00000c,              // 592  rts

    0x60f400, 0x000533,    // 593  move #>$533,r0
    0x61f400, 0x000000,    // 595  move #>$0,r1
    0x065a90, 0x000003,    // 597  dor #90,$59b
    0x07d884,              // 599  movem p:(r0)+,x0
    0x4c5900,              // 59a  move x0,y:(r1)+
    0x56f000, 0x00063b,    // 59b  move x:>$63b,a
    0x240000,              // 59d  move #<$0,x0
    0x60f400, 0x00002d,    // 59e  move #>$2d,r0
    0x61f445, 0x000041,    // 5a0  cmp x0,a #>$41,r1
    0x05a405,              // 5a2  beq $5a7
    0x60f400, 0x000000,    // 5a3  move #>$0,r0
    0x61f400, 0x000014,    // 5a5  move #>$14,r1
    0x607000, 0x00068b,    // 5a7  move r0,x:>$68b
    0x617000, 0x00068c,    // 5a9  move r1,x:>$68c
    0x00000c,              // 5ab  rts

    0x56f400, 0x000011,    // 5ac  move #>$11,a
    0x57f400, 0x000000,    // 5ae  move #>$0,b
    0x384e00,              // 5b0  move #<$4e,n0
    0x0bf080, 0x000180,    // 5b1  jsr >$180
    0x00000c,              // 5b3  rts

    0x56f400, 0x000011,    // 5b4  move #>$11,a
    0x57f400, 0x000001,    // 5b6  move #>$1,b
    0x60f400, 0x00063d,    // 5b8  move #>$63d,r0
    0x384e00,              // 5ba  move #<$4e,n0
    0x390000,              // 5bb  move #<$0,n1
    0x0bf080, 0x000180,    // 5bc  jsr >$180
    0x00000c,              // 5be  rts

    0x56f400, 0x000011,    // 5bf  move #>$11,a
    0x57f400, 0x000002,    // 5c1  move #>$2,b
    0x60f400, 0x00063d,    // 5c3  move #>$63d,r0
    0x384e00,              // 5c5  move #<$4e,n0
    0x390000,              // 5c6  move #<$0,n1
    0x0bf080, 0x000180,    // 5c7  jsr >$180
    0x00000c,              // 5c9  rts

    0x71f400, 0xfffffe,    // 5ca  move #>$fffffe,n1
    0x75f400, 0xfffffc,    // 5cc  move #>$fffffc,n5
    0x229600,              // 5ce  move r4,r6
    0x06da10, 0x000021,    // 5cf  dor n2,$5f1
    0x57da00,              // 5d1  move x:(r2)+,b
    0x51d200,              // 5d2  move x:(r2)-,b0
    0xf0b900,              // 5d3  move x:(r1)+,x0 y:(r5)+,y0
    0x06de10, 0x00000b,    // 5d4  dor n6,$5e0
    0x45e1d4,              // 5d6  mpy -y0,x0,a x:(r1),x1
    0xf039d6,              // 5d7  mac -y0,x0,a x0,x:(r1)+ y:(r5)+,y0
    0xf0a8e6,              // 5d8  mac -x1,y0,a x:(r0)+n0,x0 y:(r5)+,y0
    0xf4a1d2,              // 5d9  mac y0,x0,a x:(r1),x1 y:(r5)+,y0
    0x4459e2,              // 5da  mac x1,y0,a x0,x:(r1)+
    0xd0a1e2,              // 5db  mac x1,y0,a x:(r1),x0 y:(r5)+n5,y0
    0x4549d2,              // 5dc  mac y0,x0,a x1,x:(r1)+n1
    0x200010,              // 5dd  add b,a
    0x10dd09,              // 5de  tfr a,b a,x0 y:(r5)+,y0
    0x444c4c,              // 5df  sub x0,b x0,x:(r4)+n4
    0x45e1d4,              // 5e0  mpy -y0,x0,a x:(r1),x1
    0xf039d6,              // 5e1  mac -y0,x0,a x0,x:(r1)+ y:(r5)+,y0
    0xf0a8e6,              // 5e2  mac -x1,y0,a x:(r0)+n0,x0 y:(r5)+,y0
    0xf4a1d2,              // 5e3  mac y0,x0,a x:(r1),x1 y:(r5)+,y0
    0x4459e2,              // 5e4  mac x1,y0,a x0,x:(r1)+
    0xf0a1e2,              // 5e5  mac x1,y0,a x:(r1),x0 y:(r5)+,y0
    0x4559d2,              // 5e6  mac y0,x0,a x1,x:(r1)+
    0x200010,              // 5e7  add b,a
    0x21c409,              // 5e8  tfr a,b a,x0
    0x444c4c,              // 5e9  sub x0,b x0,x:(r4)+n4
    0x03f184,              // 5ea  move x0,x:(r1-4)
    0x555a00,              // 5eb  move b1,x:(r2)+
    0x515a00,              // 5ec  move b0,x:(r2)+
    0x22d400,              // 5ed  move r6,r4
    0x229000,              // 5ee  move r4,r0
    0x239800,              // 5ef  move n4,n0
    0x0460a4,              // 5f0  movec m4,m0
    0x00000c,              // 5f1  rts
};

/* number 2 */
extern const DWORD g_adwEpOverlay1[2146] = {
    0xd01b40, 0x000862, 0x020172, 0x686b56,  // the mark, words in all, number of the overlay and 0x172, checksum: all words together give 0 in 24 bits

    0x447000, 0x000965,    // 304  move x0,x:>$965
    0x607000, 0x000968,    // 306  move r0,x:>$968
    0x20000b,              // 308  tst b
    0x05a407,              // 309  beq $310
    0x0508df,              // 30a  bsr $389
    0x0d1080, 0x0007ce,    // 30b  bsr >$ad9
    0x0d1080, 0x00080b,    // 30d  bsr >$b18
    0x050c05,              // 30f  bra $314
    0x0d1080, 0x0007d4,    // 310  bsr >$ae4
    0x0d1080, 0x0007f8,    // 312  bsr >$b0a
    0x0508d9,              // 314  bsr $38d
    0x62f000, 0x000968,    // 315  move x:>$968,r2
    0x60f400, 0x000fc2,    // 317  move #>$fc2,r0
    0x0a72d8, 0x000005,    // 319  move x:(r2+$5),n0
    0x240000,              // 31b  move #<$0,x0
    0x447000, 0x000966,    // 31c  move x0,x:>$966
    0x5ee800,              // 31e  move y:(r0+n0),a
    0x021a9f,              // 31f  move x:(r2+6),b
    0x20000b,              // 320  tst b
    0x05a402,              // 321  beq $323
    0x014180,              // 322  add #<$1,a
    0x547000, 0x000967,    // 323  move a1,x:>$967
    0x44f000, 0x000966,    // 325  move x:>$966,x0
    0x050952,              // 327  bsr $3d9
    0x050811,              // 328  bsr $339
    0x44f000, 0x000966,    // 329  move x:>$966,x0
    0x0d1080, 0x000802,    // 32b  bsr >$b2d
    0x56f000, 0x000966,    // 32d  move x:>$966,a
    0x014180,              // 32f  add #<$1,a
    0x44f000, 0x000967,    // 330  move x:>$967,x0
    0x547000, 0x000966,    // 332  move a1,x:>$966
    0x200045,              // 334  cmp x0,a
    0x0597d0,              // 335  blt $325
    0x0d1080, 0x0007bc,    // 336  bsr >$af2
    0x00000c,              // 338  rts

    0x56f000, 0x000966,    // 339  move x:>$966,a
    0x44f000, 0x000965,    // 33b  move x:>$965,x0
    0x0c1940, 0x008020,    // 33d  insert #>$8020,x0,a
    0x547000, 0x000943,    // 33f  move a1,x:>$943
    0x56f000, 0x000966,    // 341  move x:>$966,a
    0x200003,              // 343  tst a
    0x05245a,              // 344  bne $37e
    0x62f000, 0x000968,    // 345  move x:>$968,r2
    0x60f400, 0x000953,    // 347  move #>$953,r0
    0x44f400, 0x000080,    // 349  move #>$80,x0
    0x060690, 0x000002,    // 34b  dor #6,$34e
    0x445800,              // 34d  move x0,x:(r0)+
    0x0212de,              // 34e  move x:(r2+5),a
    0x021a94,              // 34f  move x:(r2+6),x0
    0x0c1940, 0x00101b,    // 350  insert #>$101b,x0,a
    0x547000, 0x000936,    // 352  move a1,x:>$936
    0x44f413, 0x000012,    // 354  clr a #>$12,x0
    0x0c1940, 0x005021,    // 356  insert #>$5021,x0,a
    0x547000, 0x00093a,    // 358  move a1,x:>$93a
    0x02229e,              // 35a  move x:(r2+8),a
    0x022ad4,              // 35b  move x:(r2+11),x0
    0x0c1940, 0x001021,    // 35c  insert #>$1021,x0,a
    0x022a94,              // 35e  move x:(r2+10),x0
    0x0c1940, 0x001022,    // 35f  insert #>$1022,x0,a
    0x0222d4,              // 361  move x:(r2+9),x0
    0x0c1940, 0x001023,    // 362  insert #>$1023,x0,a
    0x547000, 0x00093b,    // 364  move a1,x:>$93b
    0x200013,              // 366  clr a
    0x024a94,              // 367  move x:(r2+18),x0
    0x0c1940, 0x00201a,    // 368  insert #>$201a,x0,a
    0x547000, 0x000947,    // 36a  move a1,x:>$947
    0x021ad4,              // 36c  move x:(r2+7),x0
    0x447000, 0x000948,    // 36d  move x0,x:>$948
    0x200013,              // 36f  clr a
    0x023a94,              // 370  move x:(r2+14),x0
    0x0c1940, 0x001018,    // 371  insert #>$1018,x0,a
    0x023294,              // 373  move x:(r2+12),x0
    0x0c1940, 0x001019,    // 374  insert #>$1019,x0,a
    0x547000, 0x000944,    // 376  move a1,x:>$944
    0x023ad4,              // 378  move x:(r2+15),x0
    0x447000, 0x000946,    // 379  move x0,x:>$946
    0x0232d4,              // 37b  move x:(r2+13),x0
    0x447000, 0x000945,    // 37c  move x0,x:>$945
    0x60f413, 0x000932,    // 37e  clr a #>$932,r0
    0x57f400, 0x000010,    // 380  move #>$10,b
    0x0d1080, 0x0002a9,    // 382  bsr >$62b
    0x44f400, 0x000000,    // 384  move #>$0,x0
    0x200045,              // 386  cmp x0,a
    0x057400,              // 387  bgt $387
    0x00000c,              // 388  rts

    0x30001b,              // 389  clr b #<$0,r0
    0x0d1080, 0x0002a1,    // 38a  bsr >$62b
    0x00000c,              // 38c  rts

    0x44f400, 0x000015,    // 38d  move #>$15,x0
    0x447000, 0x000932,    // 38f  move x0,x:>$932
    0x44f400, 0x000953,    // 391  move #>$953,x0
    0x447000, 0x000933,    // 393  move x0,x:>$933
    0x44f400, 0x00095f,    // 395  move #>$95f,x0
    0x447000, 0x000934,    // 397  move x0,x:>$934
    0x44f400, 0x000959,    // 399  move #>$959,x0
    0x447000, 0x000935,    // 39b  move x0,x:>$935
    0x44f400, 0x00ffff,    // 39d  move #>$ffff,x0
    0x447000, 0x000939,    // 39f  move x0,x:>$939
    0x44f400, 0x000947,    // 3a1  move #>$947,x0
    0x447000, 0x00093c,    // 3a3  move x0,x:>$93c
    0x240000,              // 3a5  move #<$0,x0
    0x447000, 0x000937,    // 3a6  move x0,x:>$937
    0x447000, 0x000938,    // 3a8  move x0,x:>$938
    0x447000, 0x00093d,    // 3aa  move x0,x:>$93d
    0x447000, 0x00093e,    // 3ac  move x0,x:>$93e
    0x447000, 0x00093f,    // 3ae  move x0,x:>$93f
    0x447000, 0x000940,    // 3b0  move x0,x:>$940
    0x447000, 0x000941,    // 3b2  move x0,x:>$941
    0x447000, 0x000942,    // 3b4  move x0,x:>$942
    0x60f400, 0x00094d,    // 3b6  move #>$94d,r0
    0x44f400, 0x000000,    // 3b8  move #>$0,x0
    0x445800,              // 3ba  move x0,x:(r0)+
    0x44f400, 0x000002,    // 3bb  move #>$2,x0
    0x445800,              // 3bd  move x0,x:(r0)+
    0x44f400, 0x000003,    // 3be  move #>$3,x0
    0x445800,              // 3c0  move x0,x:(r0)+
    0x44f400, 0x000004,    // 3c1  move #>$4,x0
    0x445800,              // 3c3  move x0,x:(r0)+
    0x44f400, 0x000001,    // 3c4  move #>$1,x0
    0x445800,              // 3c6  move x0,x:(r0)+
    0x44f400, 0x000005,    // 3c7  move #>$5,x0
    0x445800,              // 3c9  move x0,x:(r0)+
    0x60f400, 0x00095f,    // 3ca  move #>$95f,r0
    0x44f400, 0x000001,    // 3cc  move #>$1,x0
    0x060690, 0x000002,    // 3ce  dor #6,$3d1
    0x445800,              // 3d0  move x0,x:(r0)+
    0x60f400, 0x000959,    // 3d1  move #>$959,r0
    0x44f400, 0x00ffff,    // 3d3  move #>$ffff,x0
    0x060690, 0x000002,    // 3d5  dor #6,$3d8
    0x445800,              // 3d7  move x0,x:(r0)+
    0x00000c,              // 3d8  rts

    0x62f000, 0x000968,    // 3d9  move x:>$968,r2
    0x45f400, 0x000003,    // 3db  move #>$3,x1
    0x0212d6,              // 3dd  move x:(r2+5),y0
    0x2000e0,              // 3de  mpy x1,y0,a
    0x62f400, 0x000f92,    // 3df  move #>$f92,r2
    0x210e00,              // 3e1  move a0,a
    0x200040,              // 3e2  add x0,a
    0x60f400, 0x000080,    // 3e3  move #>$80,r0
    0x219a00,              // 3e5  move a1,n2
    0x70f400, 0x000100,    // 3e6  move #>$100,n0
    0x56f400, 0x000007,    // 3e8  move #>$7,a
    0x79ea00,              // 3ea  move y:(r2+n2),n1
    0x0d0180,              // 3eb  jsr $180
    0x200003,              // 3ec  tst a
    0x052400,              // 3ed  bne $3ed
    0x00000c,              // 3ee  rts

    0x230800,              // 3ef  move n0,a0
    0x00000a,              // 3f0  dec a
    0x04c8a0,              // 3f1  movec a0,m0
    0x0461a0,              // 3f2  movec m0,m1
    0x0464a0,              // 3f3  movec m0,m4
    0x0465a0,              // 3f4  movec m0,m5
    0x0004f8,              // 3f5  ori #$4,mr
    0x230e00,              // 3f6  move n0,a
    0x200022,              // 3f7  asr a
    0x219800,              // 3f8  move a1,n0
    0x221400,              // 3f9  move r0,r4
    0x044811,              // 3fa  lua (r0)+n0,r1
    0x223500,              // 3fb  move r1,r5
    0x5fe000,              // 3fc  move y:(r0),b
    0x4fe100,              // 3fd  move y:(r1),y1
    0x5ee078,              // 3fe  add y1,b y:(r0),a
    0x06d810, 0x000009,    // 3ff  dor n0,$409
    0x45d919,              // 401  rnd b x:(r1)+,x1
    0x200016,              // 402  subl b,a
    0x8f8000,              // 403  move x:(r0),b b,y:(r4)
    0x8ab868,              // 404  add x1,b x:(r0)+,a a,y:(r5)
    0x4fe119,              // 405  rnd b y:(r1),y1
    0x200016,              // 406  subl b,a
    0xcf1c00,              // 407  move b,x:(r4)+ y:(r0),b
    0xca1d78,              // 408  add y1,b a,x:(r5)+ y:(r0),a
    0x230e00,              // 409  move n0,a
    0x223022,              // 40a  asr a r1,r0
    0x219800,              // 40b  move a1,n0
    0x221400,              // 40c  move r0,r4
    0x044811,              // 40d  lua (r0)+n0,r1
    0x223500,              // 40e  move r1,r5
    0x5fe000,              // 40f  move y:(r0),b
    0x4fe100,              // 410  move y:(r1),y1
    0x5ee078,              // 411  add y1,b y:(r0),a
    0x06d810, 0x000009,    // 412  dor n0,$41c
    0x45d919,              // 414  rnd b x:(r1)+,x1
    0x200016,              // 415  subl b,a
    0x8f8000,              // 416  move x:(r0),b b,y:(r4)
    0x8ab868,              // 417  add x1,b x:(r0)+,a a,y:(r5)
    0x4fe119,              // 418  rnd b y:(r1),y1
    0x200016,              // 419  subl b,a
    0xcf1c00,              // 41a  move b,x:(r4)+ y:(r0),b
    0xca1d78,              // 41b  add y1,b a,x:(r5)+ y:(r0),a
    0x223000,              // 41c  move r1,r0
    0x221400,              // 41d  move r0,r4
    0x044811,              // 41e  lua (r0)+n0,r1
    0x223500,              // 41f  move r1,r5
    0x5fe000,              // 420  move y:(r0),b
    0x45e100,              // 421  move x:(r1),x1
    0x5ee06c,              // 422  sub x1,b y:(r0),a
    0x06d810, 0x000009,    // 423  dor n0,$42d
    0x4fd919,              // 425  rnd b y:(r1)+,y1
    0x200016,              // 426  subl b,a
    0x8f8000,              // 427  move x:(r0),b b,y:(r4)
    0x8ab878,              // 428  add y1,b x:(r0)+,a a,y:(r5)
    0x45e119,              // 429  rnd b x:(r1),x1
    0x200016,              // 42a  subl b,a
    0xcf1c00,              // 42b  move b,x:(r4)+ y:(r0),b
    0xca1d6c,              // 42c  sub x1,b a,x:(r5)+ y:(r0),a
    0x230e00,              // 42d  move n0,a
    0x3a0222,              // 42e  asr a #<$2,n2
    0x223000,              // 42f  move r1,r0
    0x219900,              // 430  move a1,n1
    0x221100,              // 431  move r0,r1
    0x233200,              // 432  move n1,r2
    0x221400,              // 433  move r0,r4
    0x66f400, 0x000f52,    // 434  move #>$f52,r6
    0x204900,              // 436  move (r1)+n1
    0x223500,              // 437  move r1,r5
    0x045a18,              // 438  lua (r2)+,n0
    0x231c00,              // 439  move n0,n4
    0x231d00,              // 43a  move n0,n5
    0x205200,              // 43b  move (r2)-
    0x5fe000,              // 43c  move y:(r0),b
    0xf4c100,              // 43d  move x:(r1),x1 y:(r6)+,y0
    0x4cde00,              // 43e  move y:(r6)+,x0
    0x4fd9ae,              // 43f  mac -x1,x0,b y:(r1)+,y1
    0x5ee0bf,              // 440  macr -y1,y0,b y:(r0),a
    0x06da10, 0x000020,    // 441  dor n2,$462
    0x06d210, 0x000007,    // 443  dor r2,$44b
    0x8f8016,              // 445  subl b,a x:(r0),b b,y:(r4)
    0x45e1ee,              // 446  mac -x1,y0,b x:(r1),x1
    0x8ab8cb,              // 447  macr x0,y1,b x:(r0)+,a a,y:(r5)
    0xcf1c16,              // 448  subl b,a b,x:(r4)+ y:(r0),b
    0x4fd9ae,              // 449  mac -x1,x0,b y:(r1)+,y1
    0xca1dbf,              // 44a  macr -y1,y0,b a,x:(r5)+ y:(r0),a
    0x204900,              // 44b  move (r1)+n1
    0x8f8016,              // 44c  subl b,a x:(r0),b b,y:(r4)
    0x8aa8ee,              // 44d  mac -x1,y0,b x:(r0)+n0,a a,y:(r5)
    0x45e1cb,              // 44e  macr x0,y1,b x:(r1),x1
    0xcf0c16,              // 44f  subl b,a b,x:(r4)+n4 y:(r0),b
    0x4fd9ea,              // 450  mac x1,y0,b y:(r1)+,y1
    0xca0dcf,              // 451  macr -x0,y1,b a,x:(r5)+n5 y:(r0),a
    0x06d210, 0x000007,    // 452  dor r2,$45a
    0x8f8016,              // 454  subl b,a x:(r0),b b,y:(r4)
    0x45e1ae,              // 455  mac -x1,x0,b x:(r1),x1
    0x8ab8bf,              // 456  macr -y1,y0,b x:(r0)+,a a,y:(r5)
    0xcf1c16,              // 457  subl b,a b,x:(r4)+ y:(r0),b
    0x4fd9ea,              // 458  mac x1,y0,b y:(r1)+,y1
    0xca1dcf,              // 459  macr -x0,y1,b a,x:(r5)+ y:(r0),a
    0x204900,              // 45a  move (r1)+n1
    0x8f8016,              // 45b  subl b,a x:(r0),b b,y:(r4)
    0x8aa8ae,              // 45c  mac -x1,x0,b x:(r0)+n0,a a,y:(r5)
    0xf4c1bf,              // 45d  macr -y1,y0,b x:(r1),x1 y:(r6)+,y0
    0x4cde00,              // 45e  move y:(r6)+,x0
    0xcf0c16,              // 45f  subl b,a b,x:(r4)+n4 y:(r0),b
    0x4fd9ae,              // 460  mac -x1,x0,b y:(r1)+,y1
    0xca0dbf,              // 461  macr -y1,y0,b a,x:(r5)+n5 y:(r0),a
    0x232f00,              // 462  move n1,b
    0x234e2a,              // 463  asr b n2,a
    0x200032,              // 464  asl a
    0x21b900,              // 465  move b1,n1
    0x219a00,              // 466  move a1,n2
    0x0ccd80, 0xffffca,    // 467  brclr #0,b1,$431
    0x380200,              // 469  move #<$2,n0
    0x221400,              // 46a  move r0,r4
    0x231c00,              // 46b  move n0,n4
    0x235200,              // 46c  move n2,r2
    0x66f400, 0x000f52,    // 46d  move #>$f52,r6
    0x045811,              // 46f  lua (r0)+,r1
    0x231900,              // 470  move n0,n1
    0x223500,              // 471  move r1,r5
    0x231d00,              // 472  move n0,n5
    0x205200,              // 473  move (r2)-
    0x5fe000,              // 474  move y:(r0),b
    0xf4c100,              // 475  move x:(r1),x1 y:(r6)+,y0
    0x4cde00,              // 476  move y:(r6)+,x0
    0x4fc9ae,              // 477  mac -x1,x0,b y:(r1)+n1,y1
    0x5ee0bf,              // 478  macr -y1,y0,b y:(r0),a
    0x200016,              // 479  subl b,a
    0x8f8000,              // 47a  move x:(r0),b b,y:(r4)
    0x8aa8ee,              // 47b  mac -x1,y0,b x:(r0)+n0,a a,y:(r5)
    0x45e1cb,              // 47c  macr x0,y1,b x:(r1),x1
    0xcf0c16,              // 47d  subl b,a b,x:(r4)+n4 y:(r0),b
    0x06d210, 0x000010,    // 47e  dor r2,$48f
    0x4fc9ea,              // 480  mac x1,y0,b y:(r1)+n1,y1
    0xca0dcf,              // 481  macr -x0,y1,b a,x:(r5)+n5 y:(r0),a
    0x200016,              // 482  subl b,a
    0x8f8000,              // 483  move x:(r0),b b,y:(r4)
    0x8aa8ae,              // 484  mac -x1,x0,b x:(r0)+n0,a a,y:(r5)
    0xf4c1bf,              // 485  macr -y1,y0,b x:(r1),x1 y:(r6)+,y0
    0x4cde00,              // 486  move y:(r6)+,x0
    0xcf0c16,              // 487  subl b,a b,x:(r4)+n4 y:(r0),b
    0x4fc9ae,              // 488  mac -x1,x0,b y:(r1)+n1,y1
    0xca0dbf,              // 489  macr -y1,y0,b a,x:(r5)+n5 y:(r0),a
    0x200016,              // 48a  subl b,a
    0x8f8000,              // 48b  move x:(r0),b b,y:(r4)
    0x8aa8ee,              // 48c  mac -x1,y0,b x:(r0)+n0,a a,y:(r5)
    0x45e1cb,              // 48d  macr x0,y1,b x:(r1),x1
    0xcf0c16,              // 48e  subl b,a b,x:(r4)+n4 y:(r0),b
    0x4fc9ea,              // 48f  mac x1,y0,b y:(r1)+n1,y1
    0xca0dcf,              // 490  macr -x0,y1,b a,x:(r5)+n5 y:(r0),a
    0x200016,              // 491  subl b,a
    0x8f8000,              // 492  move x:(r0),b b,y:(r4)
    0x8aa8ae,              // 493  mac -x1,x0,b x:(r0)+n0,a a,y:(r5)
    0x2000bf,              // 494  macr -y1,y0,b
    0x05f420, 0x00ffff,    // 495  movec #>$ffff,m0
    0x574c16,              // 497  subl b,a b,x:(r4)+n4
    0x0461a0,              // 498  movec m0,m1
    0x564d00,              // 499  move a,x:(r5)+n5
    0x0464a0,              // 49a  movec m0,m4
    0x0465a0,              // 49b  movec m0,m5
    0x00f3b8,              // 49c  andi #$f3,mr
    0x00000c,              // 49d  rts

    0x71f400, 0xfffffe,    // 49e  move #>$fffffe,n1
    0x75f400, 0xfffffc,    // 4a0  move #>$fffffc,n5
    0x229600,              // 4a2  move r4,r6
    0x06da10, 0x00001a,    // 4a3  dor n2,$4be
    0xf0b900,              // 4a5  move x:(r1)+,x0 y:(r5)+,y0
    0x06de10, 0x00000a,    // 4a6  dor n6,$4b1
    0x45e1d4,              // 4a8  mpy -y0,x0,a x:(r1),x1
    0xf039d6,              // 4a9  mac -y0,x0,a x0,x:(r1)+ y:(r5)+,y0
    0xf0a8e6,              // 4aa  mac -x1,y0,a x:(r0)+n0,x0 y:(r5)+,y0
    0xf4a1d2,              // 4ab  mac y0,x0,a x:(r1),x1 y:(r5)+,y0
    0x4459e2,              // 4ac  mac x1,y0,a x0,x:(r1)+
    0xd0a1e2,              // 4ad  mac x1,y0,a x:(r1),x0 y:(r5)+n5,y0
    0x4549d3,              // 4ae  macr y0,x0,a x1,x:(r1)+n1
    0x10dd00,              // 4af  move a,x0 y:(r5)+,y0
    0x444c00,              // 4b0  move x0,x:(r4)+n4
    0x45e1d4,              // 4b1  mpy -y0,x0,a x:(r1),x1
    0xf039d6,              // 4b2  mac -y0,x0,a x0,x:(r1)+ y:(r5)+,y0
    0xf0a8e6,              // 4b3  mac -x1,y0,a x:(r0)+n0,x0 y:(r5)+,y0
    0xf4a1d2,              // 4b4  mac y0,x0,a x:(r1),x1 y:(r5)+,y0
    0x4459e2,              // 4b5  mac x1,y0,a x0,x:(r1)+
    0xf0a1e2,              // 4b6  mac x1,y0,a x:(r1),x0 y:(r5)+,y0
    0x4559d3,              // 4b7  macr y0,x0,a x1,x:(r1)+
    0x564c00,              // 4b8  move a,x:(r4)+n4
    0x03f18e,              // 4b9  move a,x:(r1-4)
    0x22d400,              // 4ba  move r6,r4
    0x229000,              // 4bb  move r4,r0
    0x239800,              // 4bc  move n4,n0
    0x0460a4,              // 4bd  movec m4,m0
    0x00000c,              // 4be  rts

    0x71f400, 0xfffffe,    // 4bf  move #>$fffffe,n1
    0x75f400, 0xfffffc,    // 4c1  move #>$fffffc,n5
    0x229600,              // 4c3  move r4,r6
    0x06da10, 0x000021,    // 4c4  dor n2,$4e6
    0x57da00,              // 4c6  move x:(r2)+,b
    0x51d200,              // 4c7  move x:(r2)-,b0
    0xf0b900,              // 4c8  move x:(r1)+,x0 y:(r5)+,y0
    0x06de10, 0x00000b,    // 4c9  dor n6,$4d5
    0x45e1d4,              // 4cb  mpy -y0,x0,a x:(r1),x1
    0xf039d6,              // 4cc  mac -y0,x0,a x0,x:(r1)+ y:(r5)+,y0
    0xf0a8e6,              // 4cd  mac -x1,y0,a x:(r0)+n0,x0 y:(r5)+,y0
    0xf4a1d2,              // 4ce  mac y0,x0,a x:(r1),x1 y:(r5)+,y0
    0x4459e2,              // 4cf  mac x1,y0,a x0,x:(r1)+
    0xd0a1e2,              // 4d0  mac x1,y0,a x:(r1),x0 y:(r5)+n5,y0
    0x4549d2,              // 4d1  mac y0,x0,a x1,x:(r1)+n1
    0x200010,              // 4d2  add b,a
    0x10dd09,              // 4d3  tfr a,b a,x0 y:(r5)+,y0
    0x444c4c,              // 4d4  sub x0,b x0,x:(r4)+n4
    0x45e1d4,              // 4d5  mpy -y0,x0,a x:(r1),x1
    0xf039d6,              // 4d6  mac -y0,x0,a x0,x:(r1)+ y:(r5)+,y0
    0xf0a8e6,              // 4d7  mac -x1,y0,a x:(r0)+n0,x0 y:(r5)+,y0
    0xf4a1d2,              // 4d8  mac y0,x0,a x:(r1),x1 y:(r5)+,y0
    0x4459e2,              // 4d9  mac x1,y0,a x0,x:(r1)+
    0xf0a1e2,              // 4da  mac x1,y0,a x:(r1),x0 y:(r5)+,y0
    0x4559d2,              // 4db  mac y0,x0,a x1,x:(r1)+
    0x200010,              // 4dc  add b,a
    0x21c409,              // 4dd  tfr a,b a,x0
    0x444c4c,              // 4de  sub x0,b x0,x:(r4)+n4
    0x03f184,              // 4df  move x0,x:(r1-4)
    0x555a00,              // 4e0  move b1,x:(r2)+
    0x515a00,              // 4e1  move b0,x:(r2)+
    0x22d400,              // 4e2  move r6,r4
    0x229000,              // 4e3  move r4,r0
    0x239800,              // 4e4  move n4,n0
    0x0460a4,              // 4e5  movec m4,m0
    0x00000c,              // 4e6  rts

    0x44c800,              // 4e7  move x:(r0)+n0,x0
    0x2000a0,              // 4e8  mpy x1,x0,a
    0x44c814,              // 4e9  sub b,a x:(r0)+n0,x0
    0x200011,              // 4ea  rnd a
    0x06de10, 0x000005,    // 4eb  dor n6,$4f1
    0x180ca0,              // 4ed  mpy x1,x0,a a,x:(r4)+n4 a,y0
    0x44c8ba,              // 4ee  mac y1,y0,b x:(r0)+n0,x0
    0x200014,              // 4ef  sub b,a
    0x200011,              // 4f0  rnd a
    0x182400,              // 4f1  move a,x:(r4) a,y0
    0x2000ba,              // 4f2  mac y1,y0,b
    0x00000c,              // 4f3  rts

    0x46c813,              // 4f4  clr a x:(r0)+n0,y0
    0x2000e1,              // 4f5  mpyr x1,y0,a
    0x06de10, 0x000003,    // 4f6  dor n6,$4fa
    0x46c800,              // 4f8  move x:(r0)+n0,y0
    0x564ce1,              // 4f9  mpyr x1,y0,a a,x:(r4)+n4
    0x566400,              // 4fa  move a,x:(r4)
    0x00000c,              // 4fb  rts

    0x394000,              // 4fc  move #<$40,n1
    0x233d00,              // 4fd  move n1,n5
    0x204900,              // 4fe  move (r1)+n1
    0x204d00,              // 4ff  move (r5)+n5
    0x045112,              // 500  lua (r1)-,r2
    0x045516,              // 501  lua (r5)-,r6
    0x06d910, 0x000004,    // 502  dor n1,$507
    0x46d900,              // 504  move x:(r1)+,y0
    0xb0b200,              // 505  move x:(r2)-,x0 y0,y:(r5)+
    0x445600,              // 506  move x0,x:(r6)-
    0x38ff00,              // 507  move #<$ff,n0
    0x231c00,              // 508  move n0,n4
    0x204100,              // 509  move (r1)-n1
    0x204500,              // 50a  move (r5)-n5
    0x044812,              // 50b  lua (r0)+n0,r2
    0x044c16,              // 50c  lua (r4)+n4,r6
    0x380200,              // 50d  move #<$2,n0
    0x72f400, 0xfffffe,    // 50e  move #>$fffffe,n2
    0x3c0200,              // 510  move #<$2,n4
    0x76f400, 0xfffffe,    // 511  move #>$fffffe,n6
    0xd08800,              // 513  move x:(r0)+n0,x0 y:(r4)+n4,y0
    0xd5cad4,              // 514  mpy -y0,x0,a x:(r2)+n2,x1 y:(r6)+n6,y1
    0x2000f3,              // 515  macr y1,x1,a
    0x5659c8,              // 516  mpy x0,y1,b a,x:(r1)+
    0xd088eb,              // 517  macr x1,y0,b x:(r0)+n0,x0 y:(r4)+n4,y0
    0x063f90, 0x000005,    // 518  dor #63,$51e
    0xd5cad4,              // 51a  mpy -y0,x0,a x:(r2)+n2,x1 y:(r6)+n6,y1
    0x575df3,              // 51b  macr y1,x1,a b,x:(r5)+
    0x5659c8,              // 51c  mpy x0,y1,b a,x:(r1)+
    0xd088eb,              // 51d  macr x1,y0,b x:(r0)+n0,x0 y:(r4)+n4,y0
    0x575d00,              // 51e  move b,x:(r5)+
    0x204000,              // 51f  move (r0)-n0
    0x204400,              // 520  move (r4)-n4
    0x387f00,              // 521  move #<$7f,n0
    0x231a00,              // 522  move n0,n2
    0x231c00,              // 523  move n0,n4
    0x231e00,              // 524  move n0,n6
    0x204100,              // 525  move (r1)-n1
    0x204500,              // 526  move (r5)-n5
    0x204000,              // 527  move (r0)-n0
    0x204a00,              // 528  move (r2)+n2
    0x204400,              // 529  move (r4)-n4
    0x204e00,              // 52a  move (r6)+n6
    0x380200,              // 52b  move #<$2,n0
    0x72f400, 0xfffffe,    // 52c  move #>$fffffe,n2
    0x3c0200,              // 52e  move #<$2,n4
    0x76f400, 0xfffffe,    // 52f  move #>$fffffe,n6
    0xd08800,              // 531  move x:(r0)+n0,x0 y:(r4)+n4,y0
    0xd5cad4,              // 532  mpy -y0,x0,a x:(r2)+n2,x1 y:(r6)+n6,y1
    0x2000f3,              // 533  macr y1,x1,a
    0x5679c8,              // 534  mpy x0,y1,b a,x:-(r1)
    0xd088eb,              // 535  macr x1,y0,b x:(r0)+n0,x0 y:(r4)+n4,y0
    0x063f90, 0x000005,    // 536  dor #63,$53c
    0xd5cad4,              // 538  mpy -y0,x0,a x:(r2)+n2,x1 y:(r6)+n6,y1
    0x5f7df3,              // 539  macr y1,x1,a b,y:-(r5)
    0x5679c8,              // 53a  mpy x0,y1,b a,x:-(r1)
    0xd088eb,              // 53b  macr x1,y0,b x:(r0)+n0,x0 y:(r4)+n4,y0
    0x5f7d00,              // 53c  move b,y:-(r5)
    0x00000c,              // 53d  rts

    0xf1c000,              // 53e  move x:(r0),x0 y:(r6)+,y1
    0x4dda00,              // 53f  move y:(r2)+,x1
    0x4ed8c8,              // 540  mpy x0,y1,b y:(r0)+,y0
    0x2000eb,              // 541  macr x1,y0,b
    0x5f64b0,              // 542  mpy y1,y0,a b,y:(r4)
    0x06da10, 0x000006,    // 543  dor n2,$54a
    0xf1c0a7,              // 545  macr -x1,x0,a x:(r0),x0 y:(r6)+,y1
    0x4dda00,              // 546  move y:(r2)+,x1
    0x4ed8c8,              // 547  mpy x0,y1,b y:(r0)+,y0
    0x565ceb,              // 548  macr x1,y0,b a,x:(r4)+
    0x5f64b0,              // 549  mpy y1,y0,a b,y:(r4)
    0x2000a7,              // 54a  macr -x1,x0,a
    0x565c00,              // 54b  move a,x:(r4)+
    0x00000c,              // 54c  rts

    0xf1c000,              // 54d  move x:(r0),x0 y:(r6)+,y1
    0x4dda00,              // 54e  move y:(r2)+,x1
    0x4ee1c8,              // 54f  mpy x0,y1,b y:(r1),y0
    0x2000eb,              // 550  macr x1,y0,b
    0x4ed8b0,              // 551  mpy y1,y0,a y:(r0)+,y0
    0x44d9a7,              // 552  macr -x1,x0,a x:(r1)+,x0
    0x5f64c8,              // 553  mpy x0,y1,b b,y:(r4)
    0x565ceb,              // 554  macr x1,y0,b a,x:(r4)+
    0x5f65b0,              // 555  mpy y1,y0,a b,y:(r5)
    0x06da10, 0x00000a,    // 556  dor n2,$561
    0xf1c0a7,              // 558  macr -x1,x0,a x:(r0),x0 y:(r6)+,y1
    0x4dda00,              // 559  move y:(r2)+,x1
    0x4ee1c8,              // 55a  mpy x0,y1,b y:(r1),y0
    0x565deb,              // 55b  macr x1,y0,b a,x:(r5)+
    0x4ed8b0,              // 55c  mpy y1,y0,a y:(r0)+,y0
    0x44d9a7,              // 55d  macr -x1,x0,a x:(r1)+,x0
    0x5f64c8,              // 55e  mpy x0,y1,b b,y:(r4)
    0x565ceb,              // 55f  macr x1,y0,b a,x:(r4)+
    0x5f65b0,              // 560  mpy y1,y0,a b,y:(r5)
    0x2000a7,              // 561  macr -x1,x0,a
    0x565d00,              // 562  move a,x:(r5)+
    0x00000c,              // 563  rts

    0xf1c000,              // 564  move x:(r0),x0 y:(r6)+,y1
    0x4dda00,              // 565  move y:(r2)+,x1
    0x4ec8a8,              // 566  mpy x1,x0,b y:(r0)+n0,y0
    0x2000bb,              // 567  macr y1,y0,b
    0x574de0,              // 568  mpy x1,y0,a b,x:(r5)+n5
    0x06da10, 0x000006,    // 569  dor n2,$570
    0xf1c0c7,              // 56b  macr -x0,y1,a x:(r0),x0 y:(r6)+,y1
    0x4dda00,              // 56c  move y:(r2)+,x1
    0x4ec8a8,              // 56d  mpy x1,x0,b y:(r0)+n0,y0
    0x564cbb,              // 56e  macr y1,y0,b a,x:(r4)+n4
    0x574de0,              // 56f  mpy x1,y0,a b,x:(r5)+n5
    0x2000c7,              // 570  macr -x0,y1,a
    0x564c00,              // 571  move a,x:(r4)+n4
    0x00000c,              // 572  rts

    0xf1c100,              // 573  move x:(r1),x0 y:(r6)+,y1
    0x4dda00,              // 574  move y:(r2)+,x1
    0x4ee1a8,              // 575  mpy x1,x0,b y:(r1),y0
    0x4ee0bb,              // 576  macr y1,y0,b y:(r0),y0
    0x44c8e0,              // 577  mpy x1,y0,a x:(r0)+n0,x0
    0x5755c7,              // 578  macr -x0,y1,a b,x:(r5)-
    0x4ee1b8,              // 579  mpy y1,y0,b y:(r1),y0
    0x565cab,              // 57a  macr x1,x0,b a,x:(r4)+
    0x44c9e0,              // 57b  mpy x1,y0,a x:(r1)+n1,x0
    0x574dc7,              // 57c  macr -x0,y1,a b,x:(r5)+n5
    0x06da10, 0x00000b,    // 57d  dor n2,$589
    0xf1c100,              // 57f  move x:(r1),x0 y:(r6)+,y1
    0x4dda00,              // 580  move y:(r2)+,x1
    0x4ee1a8,              // 581  mpy x1,x0,b y:(r1),y0
    0xc80cbb,              // 582  macr y1,y0,b a,x:(r4)+n4 y:(r0),y0
    0x44c8e0,              // 583  mpy x1,y0,a x:(r0)+n0,x0
    0x5755c7,              // 584  macr -x0,y1,a b,x:(r5)-
    0x4ee1b8,              // 585  mpy y1,y0,b y:(r1),y0
    0x565cab,              // 586  macr x1,x0,b a,x:(r4)+
    0x44c9e0,              // 587  mpy x1,y0,a x:(r1)+n1,x0
    0x574dc7,              // 588  macr -x0,y1,a b,x:(r5)+n5
    0x564c00,              // 589  move a,x:(r4)+n4
    0x00000c,              // 58a  rts

    0x56d800,              // 58b  move x:(r0)+,a
    0x06d910, 0x000007,    // 58c  dor n1,$594
    0x0c1e01,              // 58e  clb a,b
    0x20003e,              // 58f  neg b
    0x23a403,              // 590  tst a n5,x0
    0x02a048,              // 591  teq x0,b
    0x56d800,              // 592  move x:(r0)+,a
    0x575900,              // 593  move b,x:(r1)+
    0x205000,              // 594  move (r0)-
    0x00000c,              // 595  rts

    0x46f400, 0x000001,    // 596  move #>$1,y0
    0x23ae00,              // 598  move n5,a
    0x223555,              // 599  cmp y0,a r1,r5
    0x05a40d,              // 59a  beq $5a7
    0x22b400,              // 59b  move r5,r4
    0x06dc10, 0x000009,    // 59c  dor n4,$5a6
    0x56f400, 0x7fffff,    // 59e  move #>$7fffff,a
    0x06dd10, 0x000004,    // 5a0  dor n5,$5a5
    0x44dc00,              // 5a2  move x:(r4)+,x0
    0x200045,              // 5a3  cmp x0,a
    0x027040,              // 5a4  tgt x0,a
    0x544d00,              // 5a5  move a1,x:(r5)+n5
    0x223500,              // 5a6  move r1,r5
    0x234f00,              // 5a7  move n2,b
    0x56e20b,              // 5a8  tst b x:(r2),a
    0x052406,              // 5a9  bne $5af
    0x44f400, 0x00000f,    // 5aa  move #>$f,x0
    0x200045,              // 5ac  cmp x0,a
    0x027040,              // 5ad  tgt x0,a
    0x546200,              // 5ae  move a1,x:(r2)
    0x218500,              // 5af  move a1,x1
    0x06dc10, 0x000004,    // 5b0  dor n4,$5b5
    0x56e500,              // 5b2  move x:(r5),a
    0x218564,              // 5b3  sub x1,a a1,x1
    0x544d00,              // 5b4  move a1,x:(r5)+n5
    0x223500,              // 5b5  move r1,r5
    0x238759,              // 5b6  tfr y0,b n4,y1
    0x45f400, 0x000002,    // 5b7  move #>$2,x1
    0x56e500,              // 5b9  move x:(r5),a
    0x45f465, 0xfffffe,    // 5ba  cmp x1,a #>$fffffe,x1
    0x057417,              // 5bc  bgt $5d3
    0x45f465, 0x000002,    // 5bd  cmp x1,a #>$2,x1
    0x059411,              // 5bf  blt $5d0
    0x204d58,              // 5c0  add y0,b (r5)+n5
    0x20007d,              // 5c1  cmp y1,b
    0x05744d,              // 5c2  bgt $5ef
    0x0597d6,              // 5c3  blt $5b9
    0x56e500,              // 5c4  move x:(r5),a
    0x45f465, 0xfffffe,    // 5c5  cmp x1,a #>$fffffe,x1
    0x057413,              // 5c7  bgt $5da
    0x45f465, 0x000002,    // 5c8  cmp x1,a #>$2,x1
    0x059406,              // 5ca  blt $5d0
    0x204d58,              // 5cb  add y0,b (r5)+n5
    0x20007d,              // 5cc  cmp y1,b
    0x057442,              // 5cd  bgt $5ef
    0x0597cb,              // 5ce  blt $5b9
    0x05a7d5,              // 5cf  beq $5c4
    0x20455c,              // 5d0  sub y0,b (r5)-n5
    0x05a40d,              // 5d1  beq $5de
    0x56e500,              // 5d2  move x:(r5),a
    0x200054,              // 5d3  sub y0,a
    0x544d00,              // 5d4  move a1,x:(r5)+n5
    0x56e500,              // 5d5  move x:(r5),a
    0x45f450, 0x000002,    // 5d6  add y0,a #>$2,x1
    0x544500,              // 5d8  move a1,x:(r5)-n5
    0x050fc0,              // 5d9  bra $5b9
    0x45f454, 0x000002,    // 5da  sub y0,a #>$2,x1
    0x546500,              // 5dc  move a1,x:(r5)
    0x050fc7,              // 5dd  bra $5c4
    0x234e00,              // 5de  move n2,a
    0x204d03,              // 5df  tst a (r5)+n5
    0x05a407,              // 5e0  beq $5e7
    0x56e200,              // 5e1  move x:(r2),a
    0x200054,              // 5e2  sub y0,a
    0x546200,              // 5e3  move a1,x:(r2)
    0x56e500,              // 5e4  move x:(r5),a
    0x200050,              // 5e5  add y0,a
    0x546500,              // 5e6  move a1,x:(r5)
    0x56e200,              // 5e7  move x:(r2),a
    0x200054,              // 5e8  sub y0,a
    0x546200,              // 5e9  move a1,x:(r2)
    0x56e500,              // 5ea  move x:(r5),a
    0x45f450, 0x000002,    // 5eb  add y0,a #>$2,x1
    0x546558,              // 5ed  add y0,b a1,x:(r5)
    0x050f8b,              // 5ee  bra $5b9
    0x223500,              // 5ef  move r1,r5
    0x45e200,              // 5f0  move x:(r2),x1
    0x06dc10, 0x000005,    // 5f1  dor n4,$5f7
    0x56e500,              // 5f3  move x:(r5),a
    0x200060,              // 5f4  add x1,a
    0x218500,              // 5f5  move a1,x1
    0x544d00,              // 5f6  move a1,x:(r5)+n5
    0x23ae00,              // 5f7  move n5,a
    0x223555,              // 5f8  cmp y0,a r1,r5
    0x05a409,              // 5f9  beq $602
    0x22b400,              // 5fa  move r5,r4
    0x06dc10, 0x000006,    // 5fb  dor n4,$602
    0x44cd00,              // 5fd  move x:(r5)+n5,x0
    0x06dd10, 0x000002,    // 5fe  dor n5,$601
    0x445c00,              // 600  move x0,x:(r4)+
    0x000000,              // 601  nop
    0x00000c,              // 602  rts

    0x44f000, 0x000b41,    // 603  move x:>$b41,x0
    0x56f000, 0x000b97,    // 605  move x:>$b97,a
    0x200045,              // 607  cmp x0,a
    0x05a413,              // 608  beq $61b
    0x209600,              // 609  move x0,r6
    0x60f400, 0x000180,    // 60a  move #>$180,r0
    0x61f400, 0x000241,    // 60c  move #>$241,r1
    0x56f400, 0x000ba5,    // 60e  move #>$ba5,a
    0x22c400,              // 610  move r6,x0
    0x200040,              // 611  add x0,a
    0x219200,              // 612  move a1,r2
    0x71e200,              // 613  move x:(r2),n1
    0x06d910, 0x000005,    // 614  dor n1,$61a
    0x44d900,              // 616  move x:(r1)+,x0
    0x56e000,              // 617  move x:(r0),a
    0x0c1e48,              // 618  asl x0,a,a
    0x545800,              // 619  move a1,x:(r0)+
    0x050c10,              // 61a  bra $62a
    0x56f000, 0x000b7e,    // 61b  move x:>$b7e,a
    0x200003,              // 61d  tst a
    0x05a40c,              // 61e  beq $62a
    0x60f400, 0x000235,    // 61f  move #>$235,r0
    0x61f400, 0x0002f6,    // 621  move #>$2f6,r1
    0x390700,              // 623  move #<$7,n1
    0x06d910, 0x000005,    // 624  dor n1,$62a
    0x44d900,              // 626  move x:(r1)+,x0
    0x56e000,              // 627  move x:(r0),a
    0x0c1e48,              // 628  asl x0,a,a
    0x545800,              // 629  move a1,x:(r0)+
    0x00000c,              // 62a  rts

    0x05f420, 0xffffff,    // 62b  movec #>$ffffff,m0
    0x0461a0,              // 62d  movec m0,m1
    0x0462a0,              // 62e  movec m0,m2
    0x0464a0,              // 62f  movec m0,m4
    0x0465a0,              // 630  movec m0,m5
    0x0466a0,              // 631  movec m0,m6
    0x00f3b8,              // 632  andi #$f3,mr
    0x44f400, 0x000000,    // 633  move #>$0,x0
    0x20004d,              // 635  cmp x0,b
    0x05a40c,              // 636  beq $642
    0x44f400, 0x000010,    // 637  move #>$10,x0
    0x20004d,              // 639  cmp x0,b
    0x0d104a, 0x000011,    // 63a  beq >$64b
    0x300000,              // 63c  move #<$0,r0
    0x56f400, 0x000000,    // 63d  move #>$0,a
    0x57f400, 0xffffff,    // 63f  move #>$ffffff,b
    0x00000c,              // 641  rts
    0x200013,              // 642  clr a
    0x567000, 0x000912,    // 643  move a,x:>$912
    0x300000,              // 645  move #<$0,r0
    0x56f400, 0x000000,    // 646  move #>$0,a
    0x57f400, 0x000608,    // 648  move #>$608,b
    0x00000c,              // 64a  rts
    0x05085c,              // 64b  bsr $687
    0x0d1080, 0x000096,    // 64c  bsr >$6e2
    0x56f000, 0x000b96,    // 64e  move x:>$b96,a
    0x200003,              // 650  tst a
    0x057453,              // 651  bgt $684
    0x0d1080, 0x0000c4,    // 652  bsr >$716
    0x56f000, 0x000b96,    // 654  move x:>$b96,a
    0x200003,              // 656  tst a
    0x05744d,              // 657  bgt $684
    0x0d1080, 0x00016e,    // 658  bsr >$7c6
    0x0d1080, 0x0001b1,    // 65a  bsr >$80b
    0x0d1080, 0x0001f4,    // 65c  bsr >$850
    0x240000,              // 65e  move #<$0,x0
    0x447000, 0x000931,    // 65f  move x0,x:>$931
    0x56f000, 0x000b41,    // 661  move x:>$b41,a
    0x44f000, 0x000b97,    // 663  move x:>$b97,x0
    0x200045,              // 665  cmp x0,a
    0x05a409,              // 666  beq $66f
    0x0d1080, 0x000146,    // 667  bsr >$7ad
    0x0d1080, 0x00022f,    // 669  bsr >$898
    0x557000, 0x000931,    // 66b  move b1,x:>$931
    0x0d1080, 0x000317,    // 66d  bsr >$984
    0x0d1080, 0x00032f,    // 66f  bsr >$99e
    0x0d1080, 0x00033e,    // 671  bsr >$9af
    0x0d1080, 0x000399,    // 673  bsr >$a0c
    0x0d1080, 0x000355,    // 675  bsr >$9ca
    0x56f000, 0x000b41,    // 677  move x:>$b41,a
    0x200003,              // 679  tst a
    0x0d100a, 0x000440,    // 67a  bseq >$aba
    0x0d1080, 0x0003a2,    // 67c  bsr >$a1e
    0x0d1080, 0x0003cf,    // 67e  bsr >$a4d
    0x0d1080, 0x0003ea,    // 680  bsr >$a6a
    0x0d1080, 0xffff81,    // 682  bsr >$603
    0x200013,              // 684  clr a
    0x21101b,              // 685  clr b a0,r0
    0x00000c,              // 686  rts

    0x205800,              // 687  move (r0)+
    0x44d800,              // 688  move x:(r0)+,x0
    0x447000, 0x000b42,    // 689  move x0,x:>$b42
    0x44d800,              // 68b  move x:(r0)+,x0
    0x447000, 0x000b43,    // 68c  move x0,x:>$b43
    0x44d800,              // 68e  move x:(r0)+,x0
    0x447000, 0x000b44,    // 68f  move x0,x:>$b44
    0x57d800,              // 691  move x:(r0)+,b
    0x0c1890, 0x002024,    // 692  extractu #>$2024,b,a
    0x507000, 0x000b7b,    // 694  move a0,x:>$b7b
    0x0c1890, 0x00101b,    // 696  extractu #>$101b,b,a
    0x507000, 0x000b7e,    // 698  move a0,x:>$b7e
    0x0c1890, 0x003018,    // 69a  extractu #>$3018,b,a
    0x507000, 0x000b7d,    // 69c  move a0,x:>$b7d
    0x44d800,              // 69e  move x:(r0)+,x0
    0x447000, 0x000b45,    // 69f  move x0,x:>$b45
    0x44d800,              // 6a1  move x:(r0)+,x0
    0x447000, 0x000b46,    // 6a2  move x0,x:>$b46
    0x44d800,              // 6a4  move x:(r0)+,x0
    0x447000, 0x000b47,    // 6a5  move x0,x:>$b47
    0x57d800,              // 6a7  move x:(r0)+,b
    0x0c1890, 0x006020,    // 6a8  extractu #>$6020,b,a
    0x507000, 0x000b7c,    // 6aa  move a0,x:>$b7c
    0x57d800,              // 6ac  move x:(r0)+,b
    0x0c1890, 0x001023,    // 6ad  extractu #>$1023,b,a
    0x507000, 0x00023d,    // 6af  move a0,x:>$23d
    0x0c1890, 0x001022,    // 6b1  extractu #>$1022,b,a
    0x507000, 0x00023e,    // 6b3  move a0,x:>$23e
    0x0c1890, 0x001021,    // 6b5  extractu #>$1021,b,a
    0x507000, 0x00023f,    // 6b7  move a0,x:>$23f
    0x0c1890, 0x004018,    // 6b9  extractu #>$4018,b,a
    0x507000, 0x000240,    // 6bb  move a0,x:>$240
    0x61d800,              // 6bd  move x:(r0)+,r1
    0x380600,              // 6be  move #<$6,n0
    0x204800,              // 6bf  move (r0)+n0
    0x57d900,              // 6c0  move x:(r1)+,b
    0x0c1890, 0x00201a,    // 6c1  extractu #>$201a,b,a
    0x507000, 0x000b4e,    // 6c3  move a0,x:>$b4e
    0x57d900,              // 6c5  move x:(r1)+,b
    0x015f8e,              // 6c6  and #<$1f,b
    0x577000, 0x000b49,    // 6c7  move b,x:>$b49
    0x57d800,              // 6c9  move x:(r0)+,b
    0x0c1890, 0x008018,    // 6ca  extractu #>$8018,b,a
    0x507000, 0x000b41,    // 6cc  move a0,x:>$b41
    0x0c1890, 0x008020,    // 6ce  extractu #>$8020,b,a
    0x507000, 0x000b40,    // 6d0  move a0,x:>$b40
    0x57d800,              // 6d2  move x:(r0)+,b
    0x0c1890, 0x001018,    // 6d3  extractu #>$1018,b,a
    0x507000, 0x000b4c,    // 6d5  move a0,x:>$b4c
    0x0c1890, 0x001019,    // 6d7  extractu #>$1019,b,a
    0x507000, 0x000b4a,    // 6d9  move a0,x:>$b4a
    0x57d800,              // 6db  move x:(r0)+,b
    0x577000, 0x000b4b,    // 6dc  move b,x:>$b4b
    0x57e000,              // 6de  move x:(r0),b
    0x577000, 0x000b4d,    // 6df  move b,x:>$b4d
    0x00000c,              // 6e1  rts

    0x44f400, 0x000000,    // 6e2  move #>$0,x0
    0x447000, 0x000b96,    // 6e4  move x0,x:>$b96
    0x56f000, 0x000240,    // 6e6  move x:>$240,a
    0x44f400, 0x000009,    // 6e8  move #>$9,x0
    0x200045,              // 6ea  cmp x0,a
    0x202741,              // 6eb  tfr x0,a ifgt
    0x547000, 0x000240,    // 6ec  move a1,x:>$240
    0x56f000, 0x000b49,    // 6ee  move x:>$b49,a
    0x44f400, 0x00001f,    // 6f0  move #>$1f,x0
    0x45f445, 0x000000,    // 6f2  cmp x0,a #>$0,x1
    0x202741,              // 6f4  tfr x0,a ifgt
    0x200065,              // 6f5  cmp x1,a
    0x202961,              // 6f6  tfr x1,a iflt
    0x547000, 0x000b49,    // 6f7  move a1,x:>$b49
    0x56f000, 0x000b7d,    // 6f9  move x:>$b7d,a
    0x44f400, 0x000007,    // 6fb  move #>$7,x0
    0x45f445, 0x000006,    // 6fd  cmp x0,a #>$6,x1
    0x05a414,              // 6ff  beq $713
    0x44f465, 0x000003,    // 700  cmp x1,a #>$3,x0
    0x05a411,              // 702  beq $713
    0x45f445, 0x000002,    // 703  cmp x0,a #>$2,x1
    0x05a40e,              // 705  beq $713
    0x44f465, 0x000004,    // 706  cmp x1,a #>$4,x0
    0x05a40b,              // 708  beq $713
    0x45f445, 0x000005,    // 709  cmp x0,a #>$5,x1
    0x05a408,              // 70b  beq $713
    0x44f465, 0x000001,    // 70c  cmp x1,a #>$1,x0
    0x05a405,              // 70e  beq $713
    0x44f400, 0x000002,    // 70f  move #>$2,x0
    0x447000, 0x000b96,    // 711  move x0,x:>$b96
    0x547000, 0x000b7d,    // 713  move a1,x:>$b7d
    0x00000c,              // 715  rts

    0x56f000, 0x000912,    // 716  move x:>$912,a
    0x44f400, 0x020765,    // 718  move #>$20765,x0
    0x200045,              // 71a  cmp x0,a
    0x052406,              // 71b  bne $721
    0x56f000, 0x000b40,    // 71c  move x:>$b40,a
    0x200003,              // 71e  tst a
    0x05a45e,              // 71f  beq $75d
    0x00000c,              // 720  rts
    0x60f413, 0x0004fd,    // 721  clr a #>$4fd,r0
    0x060690, 0x000003,    // 723  dor #6,$727
    0x545800,              // 725  move a1,x:(r0)+
    0x545800,              // 726  move a1,x:(r0)+
    0x60f413, 0x0005a8,    // 727  clr a #>$5a8,r0
    0x060590, 0x000002,    // 729  dor #5,$72c
    0x545800,              // 72b  move a1,x:(r0)+
    0x60f413, 0x00057b,    // 72c  clr a #>$57b,r0
    0x062890, 0x000002,    // 72e  dor #40,$731
    0x545800,              // 730  move a1,x:(r0)+
    0x60f413, 0x0005ae,    // 731  clr a #>$5ae,r0
    0x065a90, 0x000002,    // 733  dor #90,$736
    0x545800,              // 735  move a1,x:(r0)+
    0x60f413, 0x000608,    // 736  clr a #>$608,r0
    0x060590, 0x000002,    // 738  dor #5,$73b
    0x545800,              // 73a  move a1,x:(r0)+
    0x60f413, 0x00060d,    // 73b  clr a #>$60d,r0
    0x060590, 0x000002,    // 73d  dor #5,$740
    0x545800,              // 73f  move a1,x:(r0)+
    0x60f413, 0x000509,    // 740  clr a #>$509,r0
    0x061090, 0x000002,    // 742  dor #16,$745
    0x545800,              // 744  move a1,x:(r0)+
    0x60f413, 0x000519,    // 745  clr a #>$519,r0
    0x060890, 0x000002,    // 747  dor #8,$74a
    0x545800,              // 749  move a1,x:(r0)+
    0x60f413, 0x000521,    // 74a  clr a #>$521,r0
    0x063c90, 0x000002,    // 74c  dor #60,$74f
    0x545800,              // 74e  move a1,x:(r0)+
    0x60f413, 0x00055d,    // 74f  clr a #>$55d,r0
    0x061e90, 0x000002,    // 751  dor #30,$754
    0x545800,              // 753  move a1,x:(r0)+
    0x60f413, 0x000612,    // 754  clr a #>$612,r0
    0x060093, 0x000002,    // 756  dor #768,$759
    0x545800,              // 758  move a1,x:(r0)+
    0x44f400, 0x020765,    // 759  move #>$20765,x0
    0x447000, 0x000912,    // 75b  move x0,x:>$912
    0x44f400, 0x000000,    // 75d  move #>$0,x0
    0x447000, 0x000b96,    // 75f  move x0,x:>$b96
    0x61f400, 0x000fc2,    // 761  move #>$fc2,r1
    0x71f000, 0x000b7d,    // 763  move x:>$b7d,n1
    0x44f000, 0x000b7e,    // 765  move x:>$b7e,x0
    0x5ee900,              // 767  move y:(r1+n1),a
    0x547040, 0x000b97,    // 768  add x0,a a1,x:>$b97
    0x547000, 0x000b98,    // 76a  move a1,x:>$b98
    0x44f01b, 0x000b97,    // 76c  clr b x:>$b97,x0
    0x2d0513,              // 76e  clr a #<$5,b1
    0x2c024d,              // 76f  cmp x0,b #<$2,a1
    0x05945a,              // 770  blt $7aa
    0x44f01b, 0x000b98,    // 771  clr b x:>$b98,x0
    0x2d0613,              // 773  clr a #<$6,b1
    0x2c024d,              // 774  cmp x0,b #<$2,a1
    0x059455,              // 775  blt $7aa
    0x56f000, 0x000b7c,    // 776  move x:>$b7c,a
    0x200023,              // 778  lsr a
    0x547000, 0x000b99,    // 779  move a1,x:>$b99
    0x44f01b, 0x000b7b,    // 77b  clr b x:>$b7b,x0
    0x2d0313,              // 77d  clr a #<$3,b1
    0x2c044d,              // 77e  cmp x0,b #<$4,a1
    0x05944b,              // 77f  blt $7aa
    0x44f01b, 0x000b99,    // 780  clr b x:>$b99,x0
    0x2d1313,              // 782  clr a #<$13,b1
    0x2c034d,              // 783  cmp x0,b #<$3,a1
    0x059446,              // 784  blt $7aa
    0x56f000, 0x000b7c,    // 785  move x:>$b7c,a
    0x0140c4, 0x000024,    // 787  sub #>$24,a
    0x21da00,              // 789  move a,n2
    0x44f000, 0x000b7b,    // 78a  move x:>$b7b,x0
    0x46f400, 0x000006,    // 78c  move #>$6,y0
    0x2344d0,              // 78e  mpy y0,x0,a n2,x0
    0x0c1d2e,              // 78f  asl #23,a,a
    0x44f440, 0x000f4c,    // 790  add x0,a #>$f4c,x0
    0x200040,              // 792  add x0,a
    0x219100,              // 793  move a1,r1
    0x5ee100,              // 794  move y:(r1),a
    0x21cf22,              // 795  asr a a,b
    0x218422,              // 796  asr a a1,x0
    0x200022,              // 797  asr a
    0x577040, 0x000b9a,    // 798  add x0,a b,x:>$b9a
    0x218500,              // 79a  move a1,x1
    0x21e46c,              // 79b  sub x1,b b,x0
    0x46f400, 0x000008,    // 79c  move #>$8,y0
    0x21a7d0,              // 79e  mpy y0,x0,a b1,y1
    0x5070e8, 0x000b9d,    // 79f  mpy x1,y0,b a0,x:>$b9d
    0x457000, 0x000b9b,    // 7a1  move x1,x:>$b9b
    0x5170b0, 0x000b9e,    // 7a3  mpy y1,y0,a b0,x:>$b9e
    0x477000, 0x000b9c,    // 7a5  move y1,x:>$b9c
    0x507000, 0x000b9f,    // 7a7  move a0,x:>$b9f
    0x050c03,              // 7a9  bra $7ac
    0x547000, 0x000b96,    // 7aa  move a1,x:>$b96
    0x00000c,              // 7ac  rts

    0x56f400, 0x000914,    // 7ad  move #>$914,a
    0x44f000, 0x000b41,    // 7af  move x:>$b41,x0
    0x200040,              // 7b1  add x0,a
    0x219100,              // 7b2  move a1,r1
    0x56e100,              // 7b3  move x:(r1),a
    0x0c1e01,              // 7b4  clb a,b
    0x44f43e, 0x000001,    // 7b5  neg b #>$1,x0
    0x20004c,              // 7b7  sub x0,b
    0x20291b,              // 7b8  clr b iflt
    0x45f403, 0x000003,    // 7b9  tst a #>$3,x1
    0x02a068,              // 7bb  teq x1,b
    0x20006d,              // 7bc  cmp x1,b
    0x027068,              // 7bd  tgt x1,b
    0x56f400, 0x000b61,    // 7be  move #>$b61,a
    0x44f000, 0x000b41,    // 7c0  move x:>$b41,x0
    0x200040,              // 7c2  add x0,a
    0x219000,              // 7c3  move a1,r0
    0x556000,              // 7c4  move b1,x:(r0)
    0x00000c,              // 7c5  rts

    0x44f000, 0x000b7d,    // 7c6  move x:>$b7d,x0
    0x46f400, 0x000006,    // 7c8  move #>$6,y0
    0x44f0d0, 0x000b41,    // 7ca  mpy y0,x0,a x:>$b41,x0
    0x0c1d2e,              // 7cc  asl #23,a,a
    0x44f440, 0x000f92,    // 7cd  add x0,a #>$f92,x0
    0x200040,              // 7cf  add x0,a
    0x219400,              // 7d0  move a1,r4
    0x56f000, 0x000b44,    // 7d1  move x:>$b44,a
    0x4ce400,              // 7d3  move y:(r4),x0
    0x200040,              // 7d4  add x0,a
    0x219100,              // 7d5  move a1,r1
    0x05e120,              // 7d6  movec x:(r1),m0
    0x56f000, 0x000b42,    // 7d7  move x:>$b42,a
    0x4ce400,              // 7d9  move y:(r4),x0
    0x200040,              // 7da  add x0,a
    0x219100,              // 7db  move a1,r1
    0x56f000, 0x000b43,    // 7dc  move x:>$b43,a
    0x4ce400,              // 7de  move y:(r4),x0
    0x200040,              // 7df  add x0,a
    0x219200,              // 7e0  move a1,r2
    0x44f400, 0x000100,    // 7e1  move #>$100,x0
    0x46e200,              // 7e3  move x:(r2),y0
    0x2000d0,              // 7e4  mpy y0,x0,a
    0x240022,              // 7e5  asr a #<$0,x0
    0x210600,              // 7e6  move a0,y0
    0x2400d0,              // 7e7  mpy y0,x0,a #<$0,x0
    0x46e200,              // 7e8  move x:(r2),y0
    0x2400d2,              // 7e9  mac y0,x0,a #<$0,x0
    0x0c1d2e,              // 7ea  asl #23,a,a
    0x44e140,              // 7eb  add x0,a x:(r1),x0
    0x200040,              // 7ec  add x0,a
    0x219000,              // 7ed  move a1,r0
    0x70e200,              // 7ee  move x:(r2),n0
    0x64f400, 0x0002fd,    // 7ef  move #>$2fd,r4
    0x3c0100,              // 7f1  move #<$1,n4
    0x3eff00,              // 7f2  move #<$ff,n6
    0x45f400, 0x3ff7cf,    // 7f3  move #>$3ff7cf,x1
    0x56f000, 0x00023f,    // 7f5  move x:>$23f,a
    0x200003,              // 7f7  tst a
    0x05a40f,              // 7f8  beq $807
    0x56f000, 0x000b41,    // 7f9  move x:>$b41,a
    0x44f432, 0x0004fd,    // 7fb  asl a #>$4fd,x0
    0x200040,              // 7fd  add x0,a
    0x219100,              // 7fe  move a1,r1
    0x47f400, 0x000347,    // 7ff  move #>$347,y1
    0x57d900,              // 801  move x:(r1)+,b
    0x51d100,              // 802  move x:(r1)-,b0
    0x0d04e7,              // 803  jsr $4e7
    0x555900,              // 804  move b1,x:(r1)+
    0x516100,              // 805  move b0,x:(r1)
    0x050c02,              // 806  bra $808
    0x0d04f4,              // 807  jsr $4f4
    0x05f420, 0x00ffff,    // 808  movec #>$ffff,m0
    0x00000c,              // 80a  rts

    0x56f000, 0x000b41,    // 80b  move x:>$b41,a
    0x44f000, 0x000b97,    // 80d  move x:>$b97,x0
    0x200045,              // 80f  cmp x0,a
    0x05a44d,              // 810  beq $83d
    0x56f000, 0x00023d,    // 811  move x:>$23d,a
    0x200003,              // 813  tst a
    0x05a45b,              // 814  beq $84f
    0x60f400, 0x0002fd,    // 815  move #>$2fd,r0
    0x221400,              // 817  move r0,r4
    0x380100,              // 818  move #<$1,n0
    0x231c00,              // 819  move n0,n4
    0x44f000, 0x000b41,    // 81a  move x:>$b41,x0
    0x46f400, 0x00000c,    // 81c  move #>$c,y0
    0x44f4d0, 0x000521,    // 81e  mpy y0,x0,a #>$521,x0
    0x0c1d2e,              // 820  asl #23,a,a
    0x200040,              // 821  add x0,a
    0x219100,              // 822  move a1,r1
    0x44f000, 0x000b41,    // 823  move x:>$b41,x0
    0x46f400, 0x000006,    // 825  move #>$6,y0
    0x44f4d0, 0x00055d,    // 827  mpy y0,x0,a #>$55d,x0
    0x0c1d2e,              // 829  asl #23,a,a
    0x200040,              // 82a  add x0,a
    0x219200,              // 82b  move a1,r2
    0x56f000, 0x000240,    // 82c  move x:>$240,a
    0x0140c4, 0x000007,    // 82e  sub #>$7,a
    0x21da00,              // 830  move a,n2
    0x234400,              // 831  move n2,x0
    0x46f400, 0x00000f,    // 832  move #>$f,y0
    0x44f4d0, 0x000814,    // 834  mpy y0,x0,a #>$814,x0
    0x0c1d2e,              // 836  asl #23,a,a
    0x200040,              // 837  add x0,a
    0x219500,              // 838  move a1,r5
    0x3a0300,              // 839  move #<$3,n2
    0x3eff00,              // 83a  move #<$ff,n6
    0x0d049e,              // 83b  jsr $49e
    0x050c13,              // 83c  bra $84f
    0x56f000, 0x00023e,    // 83d  move x:>$23e,a
    0x200003,              // 83f  tst a
    0x05a40f,              // 840  beq $84f
    0x60f400, 0x0002fd,    // 841  move #>$2fd,r0
    0x221400,              // 843  move r0,r4
    0x380100,              // 844  move #<$1,n0
    0x231c00,              // 845  move n0,n4
    0x61f400, 0x000509,    // 846  move #>$509,r1
    0x62f400, 0x000519,    // 848  move #>$519,r2
    0x65f400, 0x000800,    // 84a  move #>$800,r5
    0x3a0400,              // 84c  move #<$4,n2
    0x3eff00,              // 84d  move #<$ff,n6
    0x0d04bf,              // 84e  jsr $4bf
    0x00000c,              // 84f  rts

    0x44f000, 0x000b7d,    // 850  move x:>$b7d,x0
    0x46f400, 0x000006,    // 852  move #>$6,y0
    0x44f0d0, 0x000b41,    // 854  mpy y0,x0,a x:>$b41,x0
    0x0c1d2e,              // 856  asl #23,a,a
    0x44f440, 0x000f92,    // 857  add x0,a #>$f92,x0
    0x200040,              // 859  add x0,a
    0x219100,              // 85a  move a1,r1
    0x4ce100,              // 85b  move y:(r1),x0
    0x447000, 0x000913,    // 85c  move x0,x:>$913
    0x61f400, 0x0002fd,    // 85e  move #>$2fd,r1
    0x200013,              // 860  clr a
    0x44d91b,              // 861  clr b x:(r1)+,x0
    0x060091, 0x000004,    // 862  dor #256,$867
    0x200047,              // 864  cmpm x0,a
    0x029040,              // 865  tlt x0,a
    0x44d98a,              // 866  mac x0,x0,b x:(r1)+,x0
    0x60f400, 0x0005a8,    // 867  move #>$5a8,r0
    0x70f000, 0x000b41,    // 869  move x:>$b41,n0
    0x200032,              // 86b  asl a
    0x44e826,              // 86c  abs a x:(r0+n0),x0
    0x566847,              // 86d  cmpm x0,a a,x:(r0+n0)
    0x029040,              // 86e  tlt x0,a
    0x21c700,              // 86f  move a,y1
    0x56f400, 0x000914,    // 870  move #>$914,a
    0x44f000, 0x000b41,    // 872  move x:>$b41,x0
    0x200040,              // 874  add x0,a
    0x219000,              // 875  move a1,r0
    0x476000,              // 876  move y1,x:(r0)
    0x0c1c91,              // 877  asr #8,b,b
    0x44f000, 0x000b41,    // 878  move x:>$b41,x0
    0x46f400, 0x000002,    // 87a  move #>$2,y0
    0x44f4d0, 0x000920,    // 87c  mpy y0,x0,a #>$920,x0
    0x0c1d2e,              // 87e  asl #23,a,a
    0x200040,              // 87f  add x0,a
    0x219000,              // 880  move a1,r0
    0x555800,              // 881  move b1,x:(r0)+
    0x516000,              // 882  move b0,x:(r0)
    0x56f400, 0x00091a,    // 883  move #>$91a,a
    0x44f000, 0x000b41,    // 885  move x:>$b41,x0
    0x200040,              // 887  add x0,a
    0x219000,              // 888  move a1,r0
    0x21a700,              // 889  move b1,y1
    0x212600,              // 88a  move b0,y0
    0x2f4013,              // 88b  clr a #<$40,b
    0x061790, 0x000008,    // 88c  dor #23,$895
    0x21c510,              // 88e  add b,a a,x1
    0x21c400,              // 88f  move a,x0
    0x200084,              // 890  mpy -x0,x0,a
    0x200030,              // 891  add y,a
    0x20ae00,              // 892  move x1,a
    0x202110,              // 893  add b,a ifge
    0x20002a,              // 894  asr b
    0x200032,              // 895  asl a
    0x566000,              // 896  move a,x:(r0)
    0x00000c,              // 897  rts

    0x60f400, 0x0002fd,    // 898  move #>$2fd,r0
    0x64f400, 0x0003fd,    // 89a  move #>$3fd,r4
    0x380100,              // 89c  move #<$1,n0
    0x231c00,              // 89d  move n0,n4
    0x44f000, 0x000b41,    // 89e  move x:>$b41,x0
    0x46f400, 0x000008,    // 8a0  move #>$8,y0
    0x44f4d0, 0x00057b,    // 8a2  mpy y0,x0,a #>$57b,x0
    0x0c1d2e,              // 8a4  asl #23,a,a
    0x200040,              // 8a5  add x0,a
    0x219100,              // 8a6  move a1,r1
    0x65f400, 0x0008a2,    // 8a7  move #>$8a2,r5
    0x3a0200,              // 8a9  move #<$2,n2
    0x3eff00,              // 8aa  move #<$ff,n6
    0x0d049e,              // 8ab  jsr $49e
    0x44f000, 0x000b41,    // 8ac  move x:>$b41,x0
    0x46f400, 0x000012,    // 8ae  move #>$12,y0
    0x44f4d0, 0x0005ae,    // 8b0  mpy y0,x0,a #>$5ae,x0
    0x0c1d2e,              // 8b2  asl #23,a,a
    0x200040,              // 8b3  add x0,a
    0x219000,              // 8b4  move a1,r0
    0x380e00,              // 8b5  move #<$e,n0
    0x61f400, 0x0003fd,    // 8b6  move #>$3fd,r1
    0x204800,              // 8b8  move (r0)+n0
    0x060490, 0x000009,    // 8b9  dor #4,$8c3
    0x200013,              // 8bb  clr a
    0x064090, 0x000004,    // 8bc  dor #64,$8c1
    0x44d900,              // 8be  move x:(r1)+,x0
    0x200047,              // 8bf  cmpm x0,a
    0x029040,              // 8c0  tlt x0,a
    0x200026,              // 8c1  abs a
    0x565800,              // 8c2  move a,x:(r0)+
    0x44f000, 0x000b41,    // 8c3  move x:>$b41,x0
    0x46f400, 0x000012,    // 8c5  move #>$12,y0
    0x44f4d0, 0x0005ae,    // 8c7  mpy y0,x0,a #>$5ae,x0
    0x0c1d2e,              // 8c9  asl #23,a,a
    0x200040,              // 8ca  add x0,a
    0x219000,              // 8cb  move a1,r0
    0x380800,              // 8cc  move #<$8,n0
    0x57f400, 0x000002,    // 8cd  move #>$2,b
    0x204800,              // 8cf  move (r0)+n0
    0x380600,              // 8d0  move #<$6,n0
    0x060290, 0x00000b,    // 8d1  dor #2,$8dd
    0x221100,              // 8d3  move r0,r1
    0x044812,              // 8d4  lua (r0)+n0,r2
    0x06cd10, 0x000006,    // 8d5  dor b1,$8dc
    0x44da00,              // 8d7  move x:(r2)+,x0
    0x56da00,              // 8d8  move x:(r2)+,a
    0x200045,              // 8d9  cmp x0,a
    0x029040,              // 8da  tlt x0,a
    0x565900,              // 8db  move a,x:(r1)+
    0x20402a,              // 8dc  asr b (r0)-n0
    0x44f000, 0x000b41,    // 8dd  move x:>$b41,x0
    0x46f400, 0x000012,    // 8df  move #>$12,y0
    0x44f4d0, 0x0005ae,    // 8e1  mpy y0,x0,a #>$5ae,x0
    0x0c1d2e,              // 8e3  asl #23,a,a
    0x200040,              // 8e4  add x0,a
    0x219000,              // 8e5  move a1,r0
    0x380600,              // 8e6  move #<$6,n0
    0x62f400, 0x0008af,    // 8e7  move #>$8af,r2
    0x390200,              // 8e9  move #<$2,n1
    0x45f41b, 0x000001,    // 8ea  clr b #>$1,x1
    0x20a600,              // 8ec  move x1,y0
    0x060390, 0x00000d,    // 8ed  dor #3,$8fb
    0x221100,              // 8ef  move r0,r1
    0x4fda00,              // 8f0  move y:(r2)+,y1
    0x204900,              // 8f1  move (r1)+n1
    0x44d100,              // 8f2  move x:(r1)-,x0
    0x06c610, 0x000004,    // 8f3  dor y0,$8f8
    0x44c9c0,              // 8f5  mpy x0,y1,a x:(r1)+n1,x0
    0x44d145,              // 8f6  cmp x0,a x:(r1)-,x0
    0x027068,              // 8f7  tgt x1,b
    0x20ce00,              // 8f8  move y0,a
    0x204832,              // 8f9  asl a (r0)+n0
    0x218600,              // 8fa  move a1,y0
    0x44f000, 0x000b41,    // 8fb  move x:>$b41,x0
    0x46f400, 0x000012,    // 8fd  move #>$12,y0
    0x44f4d0, 0x0005ae,    // 8ff  mpy y0,x0,a #>$5ae,x0
    0x0c1d2e,              // 901  asl #23,a,a
    0x200040,              // 902  add x0,a
    0x219000,              // 903  move a1,r0
    0x380200,              // 904  move #<$2,n0
    0x44f400, 0x003200,    // 905  move #>$3200,x0
    0x56e800,              // 907  move x:(r0+n0),a
    0x200045,              // 908  cmp x0,a
    0x20291b,              // 909  clr b iflt
    0x44f000, 0x000b41,    // 90a  move x:>$b41,x0
    0x46f400, 0x000002,    // 90c  move #>$2,y0
    0x44f4d0, 0x000920,    // 90e  mpy y0,x0,a #>$920,x0
    0x0c1d2e,              // 910  asl #23,a,a
    0x200040,              // 911  add x0,a
    0x219100,              // 912  move a1,r1
    0x56f400, 0x000608,    // 913  move #>$608,a
    0x44f000, 0x000b41,    // 915  move x:>$b41,x0
    0x200040,              // 917  add x0,a
    0x219000,              // 918  move a1,r0
    0x44e100,              // 919  move x:(r1),x0
    0x46f400, 0x7fffff,    // 91a  move #>$7fffff,y0
    0x44e0d0,              // 91c  mpy y0,x0,a x:(r0),x0
    0x200045,              // 91d  cmp x0,a
    0x20291b,              // 91e  clr b iflt
    0x56f400, 0x00092c,    // 91f  move #>$92c,a
    0x44f000, 0x000b41,    // 921  move x:>$b41,x0
    0x200040,              // 923  add x0,a
    0x219000,              // 924  move a1,r0
    0x556000,              // 925  move b1,x:(r0)
    0x44f000, 0x000b41,    // 926  move x:>$b41,x0
    0x46f400, 0x000012,    // 928  move #>$12,y0
    0x44f4d0, 0x0005ae,    // 92a  mpy y0,x0,a #>$5ae,x0
    0x0c1d2e,              // 92c  asl #23,a,a
    0x200040,              // 92d  add x0,a
    0x219000,              // 92e  move a1,r0
    0x380600,              // 92f  move #<$6,n0
    0x62f400, 0x0008ac,    // 930  move #>$8ac,r2
    0x390200,              // 932  move #<$2,n1
    0x20a61b,              // 933  clr b x1,y0
    0x060390, 0x00000d,    // 934  dor #3,$942
    0x221100,              // 936  move r0,r1
    0x4fda00,              // 937  move y:(r2)+,y1
    0x204900,              // 938  move (r1)+n1
    0x44d100,              // 939  move x:(r1)-,x0
    0x06c610, 0x000004,    // 93a  dor y0,$93f
    0x44c9c0,              // 93c  mpy x0,y1,a x:(r1)+n1,x0
    0x44d145,              // 93d  cmp x0,a x:(r1)-,x0
    0x027068,              // 93e  tgt x1,b
    0x20ce00,              // 93f  move y0,a
    0x204832,              // 940  asl a (r0)+n0
    0x218600,              // 941  move a1,y0
    0x44f000, 0x000b41,    // 942  move x:>$b41,x0
    0x46f400, 0x000012,    // 944  move #>$12,y0
    0x44f4d0, 0x0005ae,    // 946  mpy y0,x0,a #>$5ae,x0
    0x0c1d2e,              // 948  asl #23,a,a
    0x200040,              // 949  add x0,a
    0x219000,              // 94a  move a1,r0
    0x380200,              // 94b  move #<$2,n0
    0x44f400, 0x003200,    // 94c  move #>$3200,x0
    0x56e800,              // 94e  move x:(r0+n0),a
    0x200045,              // 94f  cmp x0,a
    0x20291b,              // 950  clr b iflt
    0x44f000, 0x000b41,    // 951  move x:>$b41,x0
    0x46f400, 0x000002,    // 953  move #>$2,y0
    0x44f4d0, 0x000920,    // 955  mpy y0,x0,a #>$920,x0
    0x0c1d2e,              // 957  asl #23,a,a
    0x200040,              // 958  add x0,a
    0x219100,              // 959  move a1,r1
    0x56f400, 0x000608,    // 95a  move #>$608,a
    0x44f000, 0x000b41,    // 95c  move x:>$b41,x0
    0x200040,              // 95e  add x0,a
    0x219000,              // 95f  move a1,r0
    0x44e100,              // 960  move x:(r1),x0
    0x46f400, 0x400000,    // 961  move #>$400000,y0
    0x46e0d0,              // 963  mpy y0,x0,a x:(r0),y0
    0x446055,              // 964  cmp y0,a x0,x:(r0)
    0x20291b,              // 965  clr b iflt
    0x56f400, 0x000b7f,    // 966  move #>$b7f,a
    0x44f000, 0x000b41,    // 968  move x:>$b41,x0
    0x200040,              // 96a  add x0,a
    0x219000,              // 96b  move a1,r0
    0x556000,              // 96c  move b1,x:(r0)
    0x44f000, 0x000b41,    // 96d  move x:>$b41,x0
    0x46f400, 0x000012,    // 96f  move #>$12,y0
    0x44f4d0, 0x0005ae,    // 971  mpy y0,x0,a #>$5ae,x0
    0x0c1d2e,              // 973  asl #23,a,a
    0x200040,              // 974  add x0,a
    0x219000,              // 975  move a1,r0
    0x380600,              // 976  move #<$6,n0
    0x20ae00,              // 977  move x1,a
    0x060390, 0x00000a,    // 978  dor #3,$983
    0x221100,              // 97a  move r0,r1
    0x219900,              // 97b  move a1,n1
    0x221200,              // 97c  move r0,r2
    0x204900,              // 97d  move (r1)+n1
    0x44d900,              // 97e  move x:(r1)+,x0
    0x445a00,              // 97f  move x0,x:(r2)+
    0x44d900,              // 980  move x:(r1)+,x0
    0x445a00,              // 981  move x0,x:(r2)+
    0x204832,              // 982  asl a (r0)+n0
    0x00000c,              // 983  rts

    0x56f400, 0x000b7f,    // 984  move #>$b7f,a
    0x44f000, 0x000b41,    // 986  move x:>$b41,x0
    0x200040,              // 988  add x0,a
    0x219000,              // 989  move a1,r0
    0x56f400, 0x00060d,    // 98a  move #>$60d,a
    0x44f000, 0x000b41,    // 98c  move x:>$b41,x0
    0x200040,              // 98e  add x0,a
    0x219100,              // 98f  move a1,r1
    0x56f400, 0x000b84,    // 990  move #>$b84,a
    0x44f000, 0x000b41,    // 992  move x:>$b41,x0
    0x200040,              // 994  add x0,a
    0x219200,              // 995  move a1,r2
    0x44e01b,              // 996  clr b x:(r0),x0
    0x56e100,              // 997  move x:(r1),a
    0x45f442, 0x000001,    // 998  or x0,a #>$1,x1
    0x02a068,              // 99a  teq x1,b
    0x576200,              // 99b  move b,x:(r2)
    0x446100,              // 99c  move x0,x:(r1)
    0x00000c,              // 99d  rts

    0x60f400, 0x0002fd,    // 99e  move #>$2fd,r0
    0x44f000, 0x000b41,    // 9a0  move x:>$b41,x0
    0x46f400, 0x000080,    // 9a2  move #>$80,y0
    0x44f4d0, 0x000612,    // 9a4  mpy y0,x0,a #>$612,x0
    0x0c1d2e,              // 9a6  asl #23,a,a
    0x200040,              // 9a7  add x0,a
    0x219100,              // 9a8  move a1,r1
    0x64f400, 0x0008b2,    // 9a9  move #>$8b2,r4
    0x65f400, 0x000000,    // 9ab  move #>$0,r5
    0x0d04fc,              // 9ad  jsr $4fc
    0x00000c,              // 9ae  rts

    0x56f000, 0x000931,    // 9af  move x:>$931,a
    0x200003,              // 9b1  tst a
    0x05a40e,              // 9b2  beq $9c0
    0x60f400, 0x000000,    // 9b3  move #>$0,r0
    0x61f400, 0x000040,    // 9b5  move #>$40,r1
    0x221400,              // 9b7  move r0,r4
    0x223500,              // 9b8  move r1,r5
    0x62f400, 0x000ab2,    // 9b9  move #>$ab2,r2
    0x66f400, 0x000af2,    // 9bb  move #>$af2,r6
    0x3a3f00,              // 9bd  move #<$3f,n2
    0x0d054d,              // 9be  jsr $54d
    0x050c0a,              // 9bf  bra $9c9
    0x60f400, 0x000000,    // 9c0  move #>$0,r0
    0x221400,              // 9c2  move r0,r4
    0x62f400, 0x0009b2,    // 9c3  move #>$9b2,r2
    0x66f400, 0x000a32,    // 9c5  move #>$a32,r6
    0x3a7f00,              // 9c7  move #<$7f,n2
    0x0d053e,              // 9c8  jsr $53e
    0x00000c,              // 9c9  rts

    0x0500a0,              // 9ca  movec #<$0,m0
    0x0461a0,              // 9cb  movec m0,m1
    0x56f000, 0x000931,    // 9cc  move x:>$931,a
    0x200003,              // 9ce  tst a
    0x05a415,              // 9cf  beq $9e4
    0x60f400, 0x000000,    // 9d0  move #>$0,r0
    0x61f400, 0x000040,    // 9d2  move #>$40,r1
    0x64f400, 0x0003fd,    // 9d4  move #>$3fd,r4
    0x65f400, 0x0004fc,    // 9d6  move #>$4fc,r5
    0x62f400, 0x000ab2,    // 9d8  move #>$ab2,r2
    0x66f400, 0x000af2,    // 9da  move #>$af2,r6
    0x382000,              // 9dc  move #<$20,n0
    0x231900,              // 9dd  move n0,n1
    0x3a3f00,              // 9de  move #<$3f,n2
    0x3c0300,              // 9df  move #<$3,n4
    0x75f400, 0xfffffd,    // 9e0  move #>$fffffd,n5
    0x0d0573,              // 9e2  jsr $573
    0x050c11,              // 9e3  bra $9f4
    0x60f400, 0x000000,    // 9e4  move #>$0,r0
    0x64f400, 0x0003fd,    // 9e6  move #>$3fd,r4
    0x65f400, 0x0004fc,    // 9e8  move #>$4fc,r5
    0x62f400, 0x0009b2,    // 9ea  move #>$9b2,r2
    0x66f400, 0x000a32,    // 9ec  move #>$a32,r6
    0x384000,              // 9ee  move #<$40,n0
    0x3a7f00,              // 9ef  move #<$7f,n2
    0x3c0200,              // 9f0  move #<$2,n4
    0x75f400, 0xfffffe,    // 9f1  move #>$fffffe,n5
    0x0d0564,              // 9f3  jsr $564
    0x05f420, 0x00ffff,    // 9f4  movec #>$ffff,m0
    0x0461a0,              // 9f6  movec m0,m1
    0x56f000, 0x000b41,    // 9f7  move x:>$b41,a
    0x44f000, 0x000b97,    // 9f9  move x:>$b97,x0
    0x60f445, 0x0003fd,    // 9fb  cmp x0,a #>$3fd,r0
    0x05a408,              // 9fd  beq $a05
    0x61f400, 0x000180,    // 9fe  move #>$180,r1
    0x06b590, 0x000003,    // a00  dor #181,$a04
    0x44d800,              // a02  move x:(r0)+,x0
    0x445900,              // a03  move x0,x:(r1)+
    0x050c07,              // a04  bra $a0b
    0x61f400, 0x000235,    // a05  move #>$235,r1
    0x060790, 0x000003,    // a07  dor #7,$a0b
    0x44d800,              // a09  move x:(r0)+,x0
    0x445900,              // a0a  move x0,x:(r1)+
    0x00000c,              // a0b  rts

    0x56f000, 0x000931,    // a0c  move x:>$931,a
    0x200003,              // a0e  tst a
    0x05a40a,              // a0f  beq $a19
    0x60f400, 0x000000,    // a10  move #>$0,r0
    0x384000,              // a12  move #<$40,n0
    0x0d03ef,              // a13  jsr $3ef
    0x60f400, 0x000040,    // a14  move #>$40,r0
    0x384000,              // a16  move #<$40,n0
    0x0d03ef,              // a17  jsr $3ef
    0x050c05,              // a18  bra $a1d
    0x60f400, 0x000000,    // a19  move #>$0,r0
    0x388000,              // a1b  move #<$80,n0
    0x0d03ef,              // a1c  jsr $3ef
    0x00000c,              // a1d  rts

    0x56f000, 0x000b97,    // a1e  move x:>$b97,a
    0x44f000, 0x000b41,    // a20  move x:>$b41,x0
    0x45f445, 0x000001,    // a22  cmp x0,a #>$1,x1
    0x05a403,              // a24  beq $a27
    0x05080d,              // a25  bsr $a32
    0x050c03,              // a26  bra $a29
    0x457000, 0x000b8f,    // a27  move x1,x:>$b8f
    0x60f400, 0x000b7f,    // a29  move #>$b7f,r0
    0x61f400, 0x0005a3,    // a2b  move #>$5a3,r1
    0x060590, 0x000003,    // a2d  dor #5,$a31
    0x44d800,              // a2f  move x:(r0)+,x0
    0x445900,              // a30  move x0,x:(r1)+
    0x00000c,              // a31  rts

    0x290300,              // a32  move #<$3,b0
    0x70f000, 0x000b41,    // a33  move x:>$b41,n0
    0x60f400, 0x000b7f,    // a35  move #>$b7f,r0
    0x56e800,              // a37  move x:(r0+n0),a
    0x014185,              // a38  cmp #<$1,a
    0x05a410,              // a39  beq $a49
    0x60f400, 0x00092c,    // a3a  move #>$92c,r0
    0x56e800,              // a3c  move x:(r0+n0),a
    0x014185,              // a3d  cmp #<$1,a
    0x05a40b,              // a3e  beq $a49
    0x56f000, 0x000b40,    // a3f  move x:>$b40,a
    0x014085,              // a41  cmp #<$0,a
    0x05a406,              // a42  beq $a48
    0x60f400, 0x0005a3,    // a43  move #>$5a3,r0
    0x56e800,              // a45  move x:(r0+n0),a
    0x014185,              // a46  cmp #<$1,a
    0x05a402,              // a47  beq $a49
    0x290200,              // a48  move #<$2,b0
    0x60f400, 0x000b8a,    // a49  move #>$b8a,r0
    0x516800,              // a4b  move b0,x:(r0+n0)
    0x00000c,              // a4c  rts

    0x3d1800,              // a4d  move #<$18,n5
    0x44f000, 0x000b41,    // a4e  move x:>$b41,x0
    0x56f000, 0x000b97,    // a50  move x:>$b97,a
    0x60f445, 0x000180,    // a52  cmp x0,a #>$180,r0
    0x05a40c,              // a54  beq $a60
    0x209600,              // a55  move x0,r6
    0x61f400, 0x000241,    // a56  move #>$241,r1
    0x56f400, 0x000ba5,    // a58  move #>$ba5,a
    0x22c400,              // a5a  move r6,x0
    0x200040,              // a5b  add x0,a
    0x219200,              // a5c  move a1,r2
    0x71e200,              // a5d  move x:(r2),n1
    0x0d058b,              // a5e  jsr $58b
    0x050c0a,              // a5f  bra $a69
    0x56f000, 0x000b7e,    // a60  move x:>$b7e,a
    0x60f403, 0x000235,    // a62  tst a #>$235,r0
    0x05a405,              // a64  beq $a69
    0x61f400, 0x0002f6,    // a65  move #>$2f6,r1
    0x390700,              // a67  move #<$7,n1
    0x0d058b,              // a68  jsr $58b
    0x00000c,              // a69  rts

    0x44f000, 0x000b41,    // a6a  move x:>$b41,x0
    0x56f000, 0x000b97,    // a6c  move x:>$b97,a
    0x61f445, 0x000241,    // a6e  cmp x0,a #>$241,r1
    0x05a459,              // a70  beq $aa9
    0x56f400, 0x000b8a,    // a71  move #>$b8a,a
    0x44f000, 0x000b41,    // a73  move x:>$b41,x0
    0x200040,              // a75  add x0,a
    0x219000,              // a76  move a1,r0
    0x56f400, 0x000ba5,    // a77  move #>$ba5,a
    0x44f000, 0x000b41,    // a79  move x:>$b41,x0
    0x200040,              // a7b  add x0,a
    0x219200,              // a7c  move a1,r2
    0x56e000,              // a7d  move x:(r0),a
    0x71e200,              // a7e  move x:(r2),n1
    0x219400,              // a7f  move a1,r4
    0x223600,              // a80  move r1,r6
    0x56f400, 0x000b5c,    // a81  move #>$b5c,a
    0x44f000, 0x000b41,    // a83  move x:>$b41,x0
    0x200040,              // a85  add x0,a
    0x219000,              // a86  move a1,r0
    0x56f400, 0x000b91,    // a87  move #>$b91,a
    0x44f000, 0x000b41,    // a89  move x:>$b41,x0
    0x200040,              // a8b  add x0,a
    0x219200,              // a8c  move a1,r2
    0x232e00,              // a8d  move n1,a
    0x014184,              // a8e  sub #<$1,a
    0x0b74c4, 0x000f16,    // a8f  move y:(r4+$f16),x0
    0x218500,              // a91  move a1,x1
    0x47f4ad, 0x000001,    // a92  mpyr -x1,x0,b #>$1,y1
    0x0b74c4, 0x000f12,    // a94  move y:(r4+$f12),x0
    0x21e600,              // a96  move b,y0
    0x209dd0,              // a97  mpy y0,x0,a x0,n5
    0x0c1d2e,              // a98  asl #23,a,a
    0x46f465, 0x2aaaab,    // a99  cmp x1,a #>$2aaaab,y0
    0x202978,              // a9b  add y1,b iflt
    0x556000,              // a9c  move b1,x:(r0)
    0x21a500,              // a9d  move b1,x1
    0x21bce9,              // a9e  mpyr x1,y0,b b1,n4
    0x0c1d82,              // a9f  asl #1,b,a
    0x200010,              // aa0  add b,a
    0x200065,              // aa1  cmp x1,a
    0x202978,              // aa2  add y1,b iflt
    0x556200,              // aa3  move b1,x:(r2)
    0x223200,              // aa4  move r1,r2
    0x205900,              // aa5  move (r1)+
    0x3a0000,              // aa6  move #<$0,n2
    0x0d0596,              // aa7  jsr $596
    0x050c11,              // aa8  bra $ab9
    0x56f000, 0x000b7e,    // aa9  move x:>$b7e,a
    0x60f403, 0x000b8f,    // aab  tst a #>$b8f,r0
    0x05a40c,              // aad  beq $ab9
    0x61f400, 0x0002f6,    // aae  move #>$2f6,r1
    0x390700,              // ab0  move #<$7,n1
    0x223600,              // ab1  move r1,r6
    0x223200,              // ab2  move r1,r2
    0x205900,              // ab3  move (r1)+
    0x3a0000,              // ab4  move #<$0,n2
    0x3c0600,              // ab5  move #<$6,n4
    0x7df000, 0x000f13,    // ab6  move y:>$f13,n5
    0x0d0596,              // ab8  jsr $596
    0x00000c,              // ab9  rts

    0x56f000, 0x000240,    // aba  move x:>$240,a
    0x0c1d04,              // abc  asl #2,a,a
    0x21c700,              // abd  move a,y1
    0x46f400, 0x000003,    // abe  move #>$3,y0
    0x2000b0,              // ac0  mpy y1,y0,a
    0x0c1d2e,              // ac1  asl #23,a,a
    0x0140c0, 0x000049,    // ac2  add #>$49,a
    0x21c600,              // ac4  move a,y0
    0x61f400, 0x000ba0,    // ac5  move #>$ba0,r1
    0x62f400, 0x000ba5,    // ac7  move #>$ba5,r2
    0x45f000, 0x000b97,    // ac9  move x:>$b97,x1
    0x06c510, 0x000003,    // acb  dor x1,$acf
    0x475900,              // acd  move y1,x:(r1)+
    0x465a00,              // ace  move y0,x:(r2)+
    0x57f400, 0x000001,    // acf  move #>$1,b
    0x56f000, 0x000b40,    // ad1  move x:>$b40,a
    0x200003,              // ad3  tst a
    0x05a402,              // ad4  beq $ad6
    0x20001b,              // ad5  clr b
    0x577000, 0x000b90,    // ad6  move b,x:>$b90
    0x00000c,              // ad8  rts

    0x56f400, 0x000012,    // ad9  move #>$12,a
    0x57f400, 0x000000,    // adb  move #>$0,b
    0x70f400, 0x000416,    // add  move #>$416,n0
    0x0bf080, 0x000180,    // adf  jsr >$180
    0x200003,              // ae1  tst a
    0x052400,              // ae2  bne $ae2
    0x00000c,              // ae3  rts

    0x56f400, 0x000012,    // ae4  move #>$12,a
    0x57f400, 0x000001,    // ae6  move #>$1,b
    0x60f400, 0x0004fd,    // ae8  move #>$4fd,r0
    0x70f400, 0x000416,    // aea  move #>$416,n0
    0x390000,              // aec  move #<$0,n1
    0x0bf080, 0x000180,    // aed  jsr >$180
    0x200003,              // aef  tst a
    0x052400,              // af0  bne $af0
    0x00000c,              // af1  rts

    0x56f400, 0x000012,    // af2  move #>$12,a
    0x57f400, 0x000002,    // af4  move #>$2,b
    0x60f400, 0x0004fd,    // af6  move #>$4fd,r0
    0x70f400, 0x000416,    // af8  move #>$416,n0
    0x390000,              // afa  move #<$0,n1
    0x0bf080, 0x000180,    // afb  jsr >$180
    0x200003,              // afd  tst a
    0x052400,              // afe  bne $afe
    0x56f400, 0x00000e,    // aff  move #>$e,a
    0x60f400, 0x000914,    // b01  move #>$914,r0
    0x380c00,              // b03  move #<$c,n0
    0x390000,              // b04  move #<$0,n1
    0x0bf080, 0x000180,    // b05  jsr >$180
    0x200003,              // b07  tst a
    0x052400,              // b08  bne $b08
    0x00000c,              // b09  rts

    0x56f400, 0x000019,    // b0a  move #>$19,a
    0x57f400, 0x000001,    // b0c  move #>$1,b
    0x390000,              // b0e  move #<$0,n1
    0x70f400, 0x000080,    // b0f  move #>$80,n0
    0x60f400, 0x000b40,    // b11  move #>$b40,r0
    0x0bf080, 0x000180,    // b13  jsr >$180
    0x200003,              // b15  tst a
    0x052400,              // b16  bne $b16
    0x00000c,              // b17  rts

    0x56f400, 0x000015,    // b18  move #>$15,a
    0x57f400, 0x000000,    // b1a  move #>$0,b
    0x70f400, 0x000390,    // b1c  move #>$390,n0
    0x0bf080, 0x000180,    // b1e  jsr >$180
    0x200003,              // b20  tst a
    0x052400,              // b21  bne $b21
    0x56f400, 0x000016,    // b22  move #>$16,a
    0x57f400, 0x000000,    // b24  move #>$0,b
    0x70f400, 0x000390,    // b26  move #>$390,n0
    0x0bf080, 0x000180,    // b28  jsr >$180
    0x200003,              // b2a  tst a
    0x052400,              // b2b  bne $b2b
    0x00000c,              // b2c  rts

    0x447000, 0x000969,    // b2d  move x0,x:>$969
    0x56f000, 0x000b97,    // b2f  move x:>$b97,a
    0x200045,              // b31  cmp x0,a
    0x052407,              // b32  bne $b39
    0x71f400, 0x000389,    // b33  move #>$389,n1
    0x380700,              // b35  move #<$7,n0
    0x60f400, 0x000235,    // b36  move #>$235,r0
    0x050c07,              // b38  bra $b3f
    0x46f400, 0x0000b5,    // b39  move #>$b5,y0
    0x20d8d0,              // b3b  mpy y0,x0,a y0,n0
    0x60f422, 0x000180,    // b3c  asr a #>$180,r0
    0x211900,              // b3e  move a0,n1
    0x56f400, 0x000015,    // b3f  move #>$15,a
    0x57f400, 0x000002,    // b41  move #>$2,b
    0x0bf080, 0x000180,    // b43  jsr >$180
    0x200003,              // b45  tst a
    0x052400,              // b46  bne $b46
    0x44f000, 0x000969,    // b47  move x:>$969,x0
    0x56f000, 0x000b97,    // b49  move x:>$b97,a
    0x200045,              // b4b  cmp x0,a
    0x052407,              // b4c  bne $b53
    0x71f400, 0x000389,    // b4d  move #>$389,n1
    0x380700,              // b4f  move #<$7,n0
    0x60f400, 0x0002f6,    // b50  move #>$2f6,r0
    0x050c07,              // b52  bra $b59
    0x46f400, 0x0000b5,    // b53  move #>$b5,y0
    0x20d8d0,              // b55  mpy y0,x0,a y0,n0
    0x60f422, 0x000241,    // b56  asr a #>$241,r0
    0x211900,              // b58  move a0,n1
    0x56f400, 0x000016,    // b59  move #>$16,a
    0x57f400, 0x000002,    // b5b  move #>$2,b
    0x0bf080, 0x000180,    // b5d  jsr >$180
    0x200003,              // b5f  tst a
    0x052400,              // b60  bne $b60
    0x00000c,              // b61  rts
};

/* number 3 */
extern const DWORD g_adwEpOverlay2[1618] = {
    0xd01b40, 0x000652, 0x030172, 0x8c0b50,  // the mark, words in all, number of the overlay and 0x172, checksum: all words together give 0 in 24 bits

    0x20000b,              // 304  tst b
    0x0d1002, 0x00064b,    // 305  bsne >$950
    0x0d1080, 0x00063b,    // 307  bsr >$942
    0x57f400, 0x000010,    // 309  move #>$10,b
    0x300000,              // 30b  move #<$0,r0
    0x0d1080, 0x000233,    // 30c  bsr >$53f
    0x44f400, 0x000000,    // 30e  move #>$0,x0
    0x200045,              // 310  cmp x0,a
    0x057400,              // 311  bgt $311
    0x0d1080, 0x00063f,    // 312  bsr >$951
    0x00000c,              // 314  rts

    // 315  nothing in this program leads here
    0x46f461, 0x000010,    // 315  tfr x1,a #>$10,y0
    0x230700,              // 317  move n0,y1
    0x06d910, 0x00000a,    // 318  dor n1,$323
    0x50d97c,              // 31a  sub y1,b x:(r1)+,a0
    0x057407,              // 31b  bgt $322
    0x21e478,              // 31c  add y1,b b,x0
    0x0c1e46,              // 31d  asl b1,a,a
    0x0c1e90,              // 31e  lsl #8,a
    0x21e449,              // 31f  tfr x0,b b,x0
    0x545a58,              // 320  add y0,b a1,x:(r2)+
    0x0c1e68,              // 321  asr x0,a,a
    0x0c1e4e,              // 322  asl y1,a,a
    0x218500,              // 323  move a1,x1
    0x00000c,              // 324  rts
    0x46f461, 0x000010,    // 325  tfr x1,a #>$10,y0
    0x230700,              // 327  move n0,y1
    0x50d97c,              // 328  sub y1,b x:(r1)+,a0
    0x057407,              // 329  bgt $330
    0x21e478,              // 32a  add y1,b b,x0
    0x0c1e46,              // 32b  asl b1,a,a
    0x0c1e90,              // 32c  lsl #8,a
    0x21e449,              // 32d  tfr x0,b b,x0
    0x545a58,              // 32e  add y0,b a1,x:(r2)+
    0x0c1e68,              // 32f  asr x0,a,a
    0x0c1e4e,              // 330  asl y1,a,a
    0x218500,              // 331  move a1,x1
    0x00000c,              // 332  rts
    0x46f400, 0x000010,    // 333  move #>$10,y0
    0x230700,              // 335  move n0,y1
    0x06d910, 0x00000d,    // 336  dor n1,$344
    0x56d900,              // 338  move x:(r1)+,a
    0x0c1e6e,              // 339  asr y1,a,a
    0x20ac7c,              // 33a  sub y1,b x1,a1
    0x057407,              // 33b  bgt $342
    0x21e478,              // 33c  add y1,b b,x0
    0x0c1e46,              // 33d  asl b1,a,a
    0x0c1e90,              // 33e  lsl #8,a
    0x21e449,              // 33f  tfr x0,b b,x0
    0x545a58,              // 340  add y0,b a1,x:(r2)+
    0x0c1e68,              // 341  asr x0,a,a
    0x0c1e4e,              // 342  asl y1,a,a
    0x218500,              // 343  move a1,x1
    0x00000c,              // 344  rts
    0x46f400, 0x000010,    // 345  move #>$10,y0
    0x230700,              // 347  move n0,y1
    0x06d910, 0x00000d,    // 348  dor n1,$356
    0x5ed900,              // 34a  move y:(r1)+,a
    0x0c1e6e,              // 34b  asr y1,a,a
    0x20ac7c,              // 34c  sub y1,b x1,a1
    0x057407,              // 34d  bgt $354
    0x21e478,              // 34e  add y1,b b,x0
    0x0c1e46,              // 34f  asl b1,a,a
    0x0c1e90,              // 350  lsl #8,a
    0x21e449,              // 351  tfr x0,b b,x0
    0x545a58,              // 352  add y0,b a1,x:(r2)+
    0x0c1e68,              // 353  asr x0,a,a
    0x0c1e4e,              // 354  asl y1,a,a
    0x218500,              // 355  move a1,x1
    0x00000c,              // 356  rts
    0x46f400, 0x000010,    // 357  move #>$10,y0
    0x230700,              // 359  move n0,y1
    0x56d900,              // 35a  move x:(r1)+,a
    0x0c1e6e,              // 35b  asr y1,a,a
    0x20ac7c,              // 35c  sub y1,b x1,a1
    0x057407,              // 35d  bgt $364
    0x21e478,              // 35e  add y1,b b,x0
    0x0c1e46,              // 35f  asl b1,a,a
    0x0c1e90,              // 360  lsl #8,a
    0x21e449,              // 361  tfr x0,b b,x0
    0x545a58,              // 362  add y0,b a1,x:(r2)+
    0x0c1e68,              // 363  asr x0,a,a
    0x0c1e4e,              // 364  asl y1,a,a
    0x218500,              // 365  move a1,x1
    0x00000c,              // 366  rts
    0x46f400, 0x000010,    // 367  move #>$10,y0
    0x230700,              // 369  move n0,y1
    0x5ed900,              // 36a  move y:(r1)+,a
    0x0c1e6e,              // 36b  asr y1,a,a
    0x20ac7c,              // 36c  sub y1,b x1,a1
    0x057407,              // 36d  bgt $374
    0x21e478,              // 36e  add y1,b b,x0
    0x0c1e46,              // 36f  asl b1,a,a
    0x0c1e90,              // 370  lsl #8,a
    0x21e449,              // 371  tfr x0,b b,x0
    0x545a58,              // 372  add y0,b a1,x:(r2)+
    0x0c1e68,              // 373  asr x0,a,a
    0x0c1e4e,              // 374  asl y1,a,a
    0x218500,              // 375  move a1,x1
    0x00000c,              // 376  rts
    0x61f400, 0x000d12,    // 377  move #>$d12,r1
    0x46f400, 0x0000ff,    // 379  move #>$ff,y0
    0x06d810, 0x00000e,    // 37b  dor n0,$38a
    0x0c1c90,              // 37d  asr #8,b,a
    0x200056,              // 37e  and y0,a
    0x51d800,              // 37f  move x:(r0)+,b0
    0x219900,              // 380  move a1,n1
    0x0c1d91,              // 381  asl #8,b,b
    0x4ce900,              // 382  move y:(r1+n1),x0
    0x20004b,              // 383  eor x0,b
    0x0c1c90,              // 384  asr #8,b,a
    0x200056,              // 385  and y0,a
    0x219900,              // 386  move a1,n1
    0x0c1d91,              // 387  asl #8,b,b
    0x4ce900,              // 388  move y:(r1+n1),x0
    0x20004b,              // 389  eor x0,b
    0x0c1e91,              // 38a  lsl #8,b
    0x21ae00,              // 38b  move b1,a
    0x0c1c11,              // 38c  asr #8,a,b
    0x00000c,              // 38d  rts
    0x61f41b, 0x000e12,    // 38e  clr b #>$e12,r1
    0x46f400, 0x0000ff,    // 390  move #>$ff,y0
    0x204800,              // 392  move (r0)+n0
    0x06d810, 0x00000d,    // 393  dor n0,$3a1
    0x21ae5e,              // 395  and y0,b b1,a
    0x44f800,              // 396  move x:-(r0),x0
    0x21b900,              // 397  move b1,n1
    0x0c1ed0,              // 398  lsr #8,a
    0x200042,              // 399  or x0,a
    0x4ce900,              // 39a  move y:(r1+n1),x0
    0x200043,              // 39b  eor x0,a
    0x218f56,              // 39c  and y0,a a1,b
    0x219900,              // 39d  move a1,n1
    0x0c1ed1,              // 39e  lsr #8,b
    0x4ce900,              // 39f  move y:(r1+n1),x0
    0x20004b,              // 3a0  eor x0,b
    0x0c1e91,              // 3a1  lsl #8,b
    0x21ae00,              // 3a2  move b1,a
    0x0c1c11,              // 3a3  asr #8,a,b
    0x00000c,              // 3a4  rts

    // 3a5  a routine for each of 50 values
    0x000418, 0x000418, 0x000418, 0x00042a, 0x00042a, 0x00042a, 0x000425, 0x000442, 0x000442, 0x000442,
    0x000442, 0x000442, 0x000442, 0x000442, 0x000442, 0x000442, 0x000442, 0x000442, 0x000442, 0x000442,
    0x00044e, 0x00044e, 0x00044e, 0x00045f, 0x00045f, 0x00045f, 0x00045f, 0x00045f, 0x00045f, 0x00045f,
    0x00045f, 0x00045f, 0x00045f, 0x00045f, 0x00045f, 0x00045f, 0x00045f, 0x00045f, 0x00045f, 0x00045f,
    0x00045f, 0x00045f, 0x00045f, 0x00045f, 0x00045f, 0x00045f, 0x00045f, 0x00045f, 0x00045f, 0x00045f,

    0x22b100,              // 3d7  move r5,r1
    0x231900,              // 3d8  move n0,n1
    0x204800,              // 3d9  move (r0)+n0
    0x204900,              // 3da  move (r1)+n1
    0x45f41b, 0x000040,    // 3db  clr b #>$40,x1
    0x51f400, 0x000c00,    // 3dd  move #>$c00,b0
    0x44d801,              // 3df  tfr b,a x:(r0)+,x0
    0x06dc10, 0x000003,    // 3e0  dor n4,$3e4
    0x44d8a6,              // 3e2  mac -x1,x0,a x:(r0)+,x0
    0x505901,              // 3e3  tfr b,a a0,x:(r1)+
    0x240000,              // 3e4  move #<$0,x0
    0x447000, 0x000492,    // 3e5  move x0,x:>$492
    0x240000,              // 3e7  move #<$0,x0
    0x447000, 0x000491,    // 3e8  move x0,x:>$491
    0x231000,              // 3ea  move n0,r0
    0x22b800,              // 3eb  move r5,n0
    0x74f400, 0x0003a5,    // 3ec  move #>$3a5,n4
    0x65f400, 0x000b32,    // 3ee  move #>$b32,r5
    0x44f000, 0x000b7b,    // 3f0  move x:>$b7b,x0
    0x46f400, 0x000032,    // 3f2  move #>$32,y0
    0x2244d0,              // 3f4  mpy y0,x0,a r2,x0
    0x0c1d2e,              // 3f5  asl #23,a,a
    0x44f440, 0x000c1c,    // 3f6  add x0,a #>$c1c,x0
    0x200040,              // 3f8  add x0,a
    0x219600,              // 3f9  move a1,r6
    0x390100,              // 3fa  move #<$1,n1
    0x0b72ce, 0x000f1a,    // 3fb  move y:(r2+$f1a),a
    0x23c400,              // 3fd  move n6,x0
    0x220745,              // 3fe  cmp x0,a r0,y1
    0x027040,              // 3ff  tgt x0,a
    0x232474,              // 400  sub y1,a n1,x0
    0x57e844,              // 401  sub x0,a x:(r0+n0),b
    0x205800,              // 402  move (r0)+
    0x45e800,              // 403  move x:(r0+n0),x1
    0x05a40d,              // 404  beq $411
    0x47f400, 0x0000d1,    // 405  move #>$d1,y1
    0x06cc10, 0x000009,    // 407  dor a1,$411
    0x21ee6c,              // 409  sub x1,b b,a
    0x029060,              // 40a  tlt x1,a
    0x20582e,              // 40b  abs b (r0)+
    0x45e82b,              // 40c  lsr b x:(r0+n0),x1
    0x21bd7d,              // 40d  cmp y1,b b1,n5
    0x4ced00,              // 40e  move y:(r5+n5),x0
    0x202f40,              // 40f  add x0,a ifle
    0x21cf00,              // 410  move a,b
    0x225400,              // 411  move r2,r4
    0x44f461, 0x000100,    // 412  tfr x1,a #>$100,x0
    0x07ec94,              // 414  movem p:(r4+n4),r4
    0x47f044, 0x000491,    // 415  sub x0,a x:>$491,y1
    0x0ae480,              // 417  jmp (r4)

    0x57700d, 0x000493,    // 418  cmp a,b b,x:>$493
    0x05f408,              // 41a  ble $422
    0x20ee6d,              // 41b  cmp x1,b y1,a
    0x05f458,              // 41c  ble $454
    0x0140c4, 0x000040,    // 41d  sub #>$40,a
    0x202913,              // 41f  clr a iflt
    0x218700,              // 420  move a1,y1
    0x050c53,              // 421  bra $454
    0x47f400, 0x000180,    // 422  move #>$180,y1
    0x050c50,              // 424  bra $454

    0x218600,              // 425  move a1,y0
    0x23ce00,              // 426  move n6,a
    0x014785,              // 427  cmp #<$7,a
    0x05a40d,              // 428  beq $435
    0x20ce00,              // 429  move y0,a

    0x20000d,              // 42a  cmp a,b
    0x05f408,              // 42b  ble $433
    0x20ee6d,              // 42c  cmp x1,b y1,a
    0x05f408,              // 42d  ble $435
    0x0140c4, 0x000040,    // 42e  sub #>$40,a
    0x202913,              // 430  clr a iflt
    0x218700,              // 431  move a1,y1
    0x050c03,              // 432  bra $435
    0x47f400, 0x000180,    // 433  move #>$180,y1
    0x44f000, 0x000493,    // 435  move x:>$493,x0
    0x56f04d, 0x000492,    // 437  cmp x0,b x:>$492,a
    0x557000, 0x000493,    // 439  move b1,x:>$493
    0x059404,              // 43b  blt $43f
    0x232e00,              // 43c  move n1,a
    0x717000, 0x000492,    // 43d  move n1,x:>$492
    0x200003,              // 43f  tst a
    0x05a414,              // 440  beq $454
    0x050c1e,              // 441  bra $45f

    0x20000d,              // 442  cmp a,b
    0x05f408,              // 443  ble $44b
    0x20ee6d,              // 444  cmp x1,b y1,a
    0x05f41a,              // 445  ble $45f
    0x0140c4, 0x000040,    // 446  sub #>$40,a
    0x202913,              // 448  clr a iflt
    0x218700,              // 449  move a1,y1
    0x050c15,              // 44a  bra $45f
    0x47f400, 0x000140,    // 44b  move #>$140,y1
    0x050c12,              // 44d  bra $45f

    0x200071,              // 44e  tfr y1,a
    0x0140c4, 0x000080,    // 44f  sub #>$80,a
    0x202913,              // 451  clr a iflt
    0x218700,              // 452  move a1,y1
    0x050c0c,              // 453  bra $45f
    0x44f001, 0x00048f,    // 454  tfr b,a x:>$48f,x0
    0x44f044, 0x00048e,    // 456  sub x0,a x:>$48e,x0
    0x547001, 0x00048b,    // 458  tfr b,a a1,x:>$48b
    0x477044, 0x000491,    // 45a  sub x0,a y1,x:>$491
    0x547074, 0x00048a,    // 45c  sub y1,a a1,x:>$48a
    0x050c1b,              // 45e  bra $479

    0x56f000, 0x00048b,    // 45f  move x:>$48b,a
    0x44f000, 0x00048d,    // 461  move x:>$48d,x0
    0x44f044, 0x00048f,    // 463  sub x0,a x:>$48f,x0
    0x218601,              // 465  tfr b,a a1,y0
    0x45f044, 0x00048a,    // 466  sub x0,a x:>$48a,x1
    0x44f055, 0x00048c,    // 468  cmp y0,a x:>$48c,x0
    0x029050,              // 46a  tlt y0,a
    0x547061, 0x00048b,    // 46b  tfr x1,a a1,x:>$48b
    0x44f044, 0x00048e,    // 46d  sub x0,a x:>$48e,x0
    0x218601,              // 46f  tfr b,a a1,y0
    0x477044, 0x000491,    // 470  sub x0,a y1,x:>$491
    0x44f055, 0x00048b,    // 472  cmp y0,a x:>$48b,x0
    0x029050,              // 474  tlt y0,a
    0x547074, 0x00048a,    // 475  sub y1,a a1,x:>$48a
    0x200045,              // 477  cmp x0,a
    0x029040,              // 478  tlt x0,a
    0x44f000, 0x000490,    // 479  move x:>$490,x0
    0x4ede4c,              // 47b  sub x0,b y:(r6)+,y0
    0x0c1c85,              // 47c  asr #2,b,b
    0x202914,              // 47d  sub b,a iflt
    0x200055,              // 47e  cmp y0,a
    0x029050,              // 47f  tlt y0,a
    0x546a00,              // 480  move a1,x:(r2+n2)
    0x220e00,              // 481  move r0,a
    0x23c400,              // 482  move n6,x0
    0x205a45,              // 483  cmp x0,a (r2)+
    0x0596d7,              // 484  blt $3fb
    0x00000c,              // 485  rts

    0x56f000, 0x0004b7,    // 486  move x:>$4b7,a
    0x44f003, 0x0004a2,    // 488  tst a x:>$4a2,x0
    0x05a407,              // 48a  beq $491
    0x20ee00,              // 48b  move y1,a
    0x240064,              // 48c  sub x1,a #<$0,x0
    0x06cc10, 0x000002,    // 48d  dor a1,$490
    0x445900,              // 48f  move x0,x:(r1)+
    0x050c4d,              // 490  bra $4bd
    0x64f400, 0x000cba,    // 491  move #>$cba,r4
    0x66f400, 0x0004a5,    // 493  move #>$4a5,r6
    0x57da00,              // 495  move x:(r2)+,b
    0x46f04c, 0x0004bf,    // 496  sub x0,b x:>$4bf,y0
    0x20005c,              // 498  sub y0,b
    0x20291b,              // 499  clr b iflt
    0x0140ce, 0x001fe0,    // 49a  and #>$1fe0,b
    0x5edd58,              // 49c  add y0,b y:(r5)+,a
    0x200075,              // 49d  cmp y1,a
    0x027070,              // 49e  tgt y1,a
    0x21c564,              // 49f  sub x1,a a,x1
    0x014184,              // 4a0  sub #<$1,a
    0x219e00,              // 4a1  move a1,n6
    0x56d800,              // 4a2  move x:(r0)+,a
    0x46f414, 0x00003f,    // 4a3  sub b,a #>$3f,y0
    0x202913,              // 4a5  clr a iflt
    0x0c1eca,              // 4a6  lsr #5,a
    0x200055,              // 4a7  cmp y0,a
    0x027050,              // 4a8  tgt y0,a
    0x219c00,              // 4a9  move a1,n4
    0x06de10, 0x00000b,    // 4aa  dor n6,$4b6
    0x56d800,              // 4ac  move x:(r0)+,a
    0x7eec14,              // 4ad  sub b,a y:(r4+n4),n6
    0x202913,              // 4ae  clr a iflt
    0x0c1eca,              // 4af  lsr #5,a
    0x765955,              // 4b0  cmp y0,a n6,x:(r1)+
    0x027050,              // 4b1  tgt y0,a
    0x219c00,              // 4b2  move a1,n4
    0x56ee00,              // 4b3  move x:(r6+n6),a
    0x014180,              // 4b4  add #<$1,a
    0x546e00,              // 4b5  move a1,x:(r6+n6)
    0x7eec00,              // 4b6  move y:(r4+n4),n6
    0x765900,              // 4b7  move n6,x:(r1)+
    0x56ee00,              // 4b8  move x:(r6+n6),a
    0x014180,              // 4b9  add #<$1,a
    0x546e71,              // 4ba  tfr y1,a a1,x:(r6+n6)
    0x200065,              // 4bb  cmp x1,a
    0x057799,              // 4bc  bgt $495
    0x00000c,              // 4bd  rts

    0x60f400, 0x000b68,    // 4be  move #>$b68,r0
    0x70f000, 0x000b40,    // 4c0  move x:>$b40,n0
    0x57e800,              // 4c2  move x:(r0+n0),b
    0x44f000, 0x000b7a,    // 4c3  move x:>$b7a,x0
    0x20004c,              // 4c5  sub x0,b
    0x20000b,              // 4c6  tst b
    0x05140c,              // 4c7  bge $4d3
    0x200013,              // 4c8  clr a
    0x567000, 0x000b66,    // 4c9  move a,x:>$b66
    0x567000, 0x000b67,    // 4cb  move a,x:>$b67
    0x567000, 0x0004a4,    // 4cd  move a,x:>$4a4
    0x567000, 0x000b6e,    // 4cf  move a,x:>$b6e
    0x0d10c0, 0x000027,    // 4d1  bra >$4f8
    0x200013,              // 4d3  clr a
    0x21d800,              // 4d4  move a,n0
    0x44f000, 0x000b70,    // 4d5  move x:>$b70,x0
    0x200045,              // 4d7  cmp x0,a
    0x059404,              // 4d8  blt $4dc
    0x56f400, 0x000009,    // 4d9  move #>$9,a
    0x21d800,              // 4db  move a,n0
    0x200005,              // 4dc  cmp b,a
    0x05f409,              // 4dd  ble $4e6
    0x200013,              // 4de  clr a
    0x567000, 0x000b66,    // 4df  move a,x:>$b66
    0x567000, 0x000b67,    // 4e1  move a,x:>$b67
    0x567000, 0x0004a4,    // 4e3  move a,x:>$4a4
    0x050c13,              // 4e5  bra $4f8
    0x56f400, 0x000001,    // 4e6  move #>$1,a
    0x567000, 0x000b66,    // 4e8  move a,x:>$b66
    0x21ee00,              // 4ea  move b,a
    0x230400,              // 4eb  move n0,x0
    0x200044,              // 4ec  sub x0,a
    0x0c1c06,              // 4ed  asr #3,a,a
    0x280000,              // 4ee  move #<$0,a0
    0x567000, 0x000b67,    // 4ef  move a,x:>$b67
    0x0c1d06,              // 4f1  asl #3,a,a
    0x230400,              // 4f2  move n0,x0
    0x200040,              // 4f3  add x0,a
    0x567000, 0x0004a4,    // 4f4  move a,x:>$4a4
    0x21c400,              // 4f6  move a,x0
    0x20004c,              // 4f7  sub x0,b
    0x56f000, 0x000b40,    // 4f8  move x:>$b40,a
    0x44f400, 0x000005,    // 4fa  move #>$5,x0
    0x200045,              // 4fc  cmp x0,a
    0x052413,              // 4fd  bne $510
    0x56f000, 0x000b9f,    // 4fe  move x:>$b9f,a
    0x44f000, 0x000b7a,    // 500  move x:>$b7a,x0
    0x200044,              // 502  sub x0,a
    0x44f000, 0x000b53,    // 503  move x:>$b53,x0
    0x200044,              // 505  sub x0,a
    0x21d900,              // 506  move a,n1
    0x577000, 0x000b6e,    // 507  move b,x:>$b6e
    0x200003,              // 509  tst a
    0x059404,              // 50a  blt $50e
    0x200005,              // 50b  cmp b,a
    0x05f402,              // 50c  ble $50e
    0x050c03,              // 50d  bra $510
    0x232400,              // 50e  move n1,x0
    0x208f00,              // 50f  move x0,b
    0x56f000, 0x000b70,    // 510  move x:>$b70,a
    0x200003,              // 512  tst a
    0x05f40a,              // 513  ble $51d
    0x44f400, 0x000001,    // 514  move #>$1,x0
    0x447000, 0x000b66,    // 516  move x0,x:>$b66
    0x44f000, 0x000b67,    // 518  move x:>$b67,x0
    0x200040,              // 51a  add x0,a
    0x567000, 0x000b67,    // 51b  move a,x:>$b67
    0x00000c,              // 51d  rts

    0x221100,              // 51e  move r0,r1
    0x22b200,              // 51f  move r5,r2
    0x46f469, 0x000002,    // 520  tfr x1,b #>$2,y0
    0x06d810, 0x000005,    // 522  dor n0,$528
    0x56c900,              // 524  move x:(r1)+n1,a
    0x218f14,              // 525  sub b,a a1,b
    0x200050,              // 526  add y0,a
    0x545a00,              // 527  move a1,x:(r2)+
    0x234e00,              // 528  move n2,a
    0x234432,              // 529  asl a n2,x0
    0x230440,              // 52a  add x0,a n0,x0
    0x240044,              // 52b  sub x0,a #<$0,x0
    0x05a404,              // 52c  beq $530
    0x06cc10, 0x000002,    // 52d  dor a1,$530
    0x445a00,              // 52f  move x0,x:(r2)+
    0x22b000,              // 530  move r5,r0
    0x229100,              // 531  move r4,r1
    0x65f400, 0x000d0d,    // 532  move #>$d0d,r5
    0x75f400, 0xfffffe,    // 534  move #>$fffffe,n5
    0x06da10, 0x000007,    // 536  dor n2,$53e
    0xf0b800,              // 538  move x:(r0)+,x0 y:(r5)+,y0
    0xf0b8d0,              // 539  mpy y0,x0,a x:(r0)+,x0 y:(r5)+,y0
    0xd0b8d2,              // 53a  mac y0,x0,a x:(r0)+,x0 y:(r5)+n5,y0
    0x2000d2,              // 53b  mac y0,x0,a
    0x200022,              // 53c  asr a
    0x585900,              // 53d  move a0,y:(r1)+
    0x00000c,              // 53e  rts

    0x05f420, 0xffffff,    // 53f  movec #>$ffffff,m0
    0x0461a0,              // 541  movec m0,m1
    0x0462a0,              // 542  movec m0,m2
    0x0464a0,              // 543  movec m0,m4
    0x0465a0,              // 544  movec m0,m5
    0x0466a0,              // 545  movec m0,m6
    0x00f3b8,              // 546  andi #$f3,mr
    0x44f400, 0x000000,    // 547  move #>$0,x0
    0x20004d,              // 549  cmp x0,b
    0x05a40c,              // 54a  beq $556
    0x44f400, 0x000010,    // 54b  move #>$10,x0
    0x20004d,              // 54d  cmp x0,b
    0x0d104a, 0x00000f,    // 54e  beq >$55d
    0x300000,              // 550  move #<$0,r0
    0x56f400, 0x000000,    // 551  move #>$0,a
    0x57f400, 0xffffff,    // 553  move #>$ffffff,b
    0x00000c,              // 555  rts
    0x200013,              // 556  clr a
    0x300000,              // 557  move #<$0,r0
    0x56f400, 0x000000,    // 558  move #>$0,a
    0x57f400, 0x000608,    // 55a  move #>$608,b
    0x00000c,              // 55c  rts
    0x56f000, 0x000b96,    // 55d  move x:>$b96,a
    0x200003,              // 55f  tst a
    0x05741e,              // 560  bgt $57e
    0x56f000, 0x000b40,    // 561  move x:>$b40,a
    0x2e0003,              // 563  tst a #<$0,a
    0x052402,              // 564  bne $566
    0x014180,              // 565  add #<$1,a
    0x567000, 0x000b89,    // 566  move a,x:>$b89
    0x0d1080, 0x00038b,    // 568  bsr >$8f3
    0x44f400, 0x0007b0,    // 56a  move #>$7b0,x0
    0x447000, 0x000b72,    // 56c  move x0,x:>$b72
    0x0d1080, 0x000014,    // 56e  bsr >$582
    0x56f000, 0x000b40,    // 570  move x:>$b40,a
    0x2e0003,              // 572  tst a #<$0,a
    0x052403,              // 573  bne $576
    0x0d1080, 0x000353,    // 574  bsr >$8c7
    0x0d1080, 0x00009d,    // 576  bsr >$613
    0x56f000, 0x000b96,    // 578  move x:>$b96,a
    0x200003,              // 57a  tst a
    0x052403,              // 57b  bne $57e
    0x0d1080, 0x00019c,    // 57c  bsr >$718
    0x200013,              // 57e  clr a
    0x21101b,              // 57f  clr b a0,r0
    0x00000c,              // 580  rts

    // 581  nothing in this program leads here
    0x00000c,              // 581  rts

    0x44f400, 0x000001,    // 582  move #>$1,x0
    0x447000, 0x000b6f,    // 584  move x0,x:>$b6f
    0x56f01b, 0x000b40,    // 586  clr b x:>$b40,a
    0x200003,              // 588  tst a
    0x052402,              // 589  bne $58b
    0x000009,              // 58a  inc b
    0x517000, 0x0004c0,    // 58b  move b0,x:>$4c0
    0x300200,              // 58d  move #<$2,r0
    0x310100,              // 58e  move #<$1,r1
    0x320100,              // 58f  move #<$1,r2
    0x350200,              // 590  move #<$2,r5
    0x0b70c4, 0x000c08,    // 591  move y:(r0+$c08),x0
    0x447000, 0x00048d,    // 593  move x0,x:>$48d
    0x0b71c4, 0x000c04,    // 595  move y:(r1+$c04),x0
    0x447000, 0x00048c,    // 597  move x0,x:>$48c
    0x0b72c4, 0x000c14,    // 599  move y:(r2+$c14),x0
    0x447000, 0x00048f,    // 59b  move x0,x:>$48f
    0x0b75c4, 0x000c18,    // 59d  move y:(r5+$c18),x0
    0x447000, 0x000490,    // 59f  move x0,x:>$490
    0x360000,              // 5a1  move #<$0,r6
    0x44f000, 0x000b97,    // 5a2  move x:>$b97,x0
    0x06c410, 0x00004e,    // 5a4  dor x0,$5f3
    0x280100,              // 5a6  move #<$1,a0
    0x507000, 0x0004c0,    // 5a7  move a0,x:>$4c0
    0x300400,              // 5a9  move #<$4,r0
    0x0b70c4, 0x000c0c,    // 5aa  move y:(r0+$c0c),x0
    0x447000, 0x00048e,    // 5ac  move x0,x:>$48e
    0x44f400, 0xff8000,    // 5ae  move #>$ff8000,x0
    0x447000, 0x00048a,    // 5b0  move x0,x:>$48a
    0x44f400, 0xff8000,    // 5b2  move #>$ff8000,x0
    0x447000, 0x00048b,    // 5b4  move x0,x:>$48b
    0x22c400,              // 5b6  move r6,x0
    0x46f400, 0x0000b5,    // 5b7  move #>$b5,y0
    0x44f4d0, 0x0000fa,    // 5b9  mpy y0,x0,a #>$fa,x0
    0x0c1d2e,              // 5bb  asl #23,a,a
    0x200040,              // 5bc  add x0,a
    0x219000,              // 5bd  move a1,r0
    0x22c400,              // 5be  move r6,x0
    0x46f400, 0x0000b5,    // 5bf  move #>$b5,y0
    0x44f4d0, 0x0000fa,    // 5c1  mpy y0,x0,a #>$fa,x0
    0x0c1d2e,              // 5c3  asl #23,a,a
    0x200040,              // 5c4  add x0,a
    0x219500,              // 5c5  move a1,r5
    0x22c400,              // 5c6  move r6,x0
    0x46f400, 0x000032,    // 5c7  move #>$32,y0
    0x44f4d0, 0x000000,    // 5c9  mpy y0,x0,a #>$0,x0
    0x0c1d2e,              // 5cb  asl #23,a,a
    0x200040,              // 5cc  add x0,a
    0x219a00,              // 5cd  move a1,n2
    0x380000,              // 5ce  move #<$0,n0
    0x56f400, 0x000ba5,    // 5cf  move #>$ba5,a
    0x22c400,              // 5d1  move r6,x0
    0x200040,              // 5d2  add x0,a
    0x219100,              // 5d3  move a1,r1
    0x74e100,              // 5d4  move x:(r1),n4
    0x76e100,              // 5d5  move x:(r1),n6
    0x320000,              // 5d6  move #<$0,r2
    0x667000, 0x000b41,    // 5d7  move r6,x:>$b41
    0x0d03d7,              // 5d9  jsr $3d7
    0x66f000, 0x000b41,    // 5da  move x:>$b41,r6
    0x56f400, 0x0004c1,    // 5dc  move #>$4c1,a
    0x22c400,              // 5de  move r6,x0
    0x200040,              // 5df  add x0,a
    0x219000,              // 5e0  move a1,r0
    0x626000,              // 5e1  move r2,x:(r0)
    0x56f400, 0x000494,    // 5e2  move #>$494,a
    0x22c400,              // 5e4  move r6,x0
    0x200040,              // 5e5  add x0,a
    0x219000,              // 5e6  move a1,r0
    0x44f000, 0x00048a,    // 5e7  move x:>$48a,x0
    0x446000,              // 5e9  move x0,x:(r0)
    0x56f400, 0x000499,    // 5ea  move #>$499,a
    0x22c400,              // 5ec  move r6,x0
    0x200040,              // 5ed  add x0,a
    0x219000,              // 5ee  move a1,r0
    0x44f000, 0x00048b,    // 5ef  move x:>$48b,x0
    0x446000,              // 5f1  move x0,x:(r0)
    0x205e00,              // 5f2  move (r6)+
    0x56f000, 0x000b7e,    // 5f3  move x:>$b7e,a
    0x200003,              // 5f5  tst a
    0x05a41c,              // 5f6  beq $612
    0x280100,              // 5f7  move #<$1,a0
    0x507000, 0x0004c0,    // 5f8  move a0,x:>$4c0
    0x300400,              // 5fa  move #<$4,r0
    0x0b70c4, 0x000c0c,    // 5fb  move y:(r0+$c0c),x0
    0x447000, 0x00048e,    // 5fd  move x0,x:>$48e
    0x44f400, 0xff8000,    // 5ff  move #>$ff8000,x0
    0x447000, 0x00048a,    // 601  move x0,x:>$48a
    0x44f400, 0xff8000,    // 603  move #>$ff8000,x0
    0x447000, 0x00048b,    // 605  move x0,x:>$48b
    0x60f400, 0x000483,    // 607  move #>$483,r0
    0x65f400, 0x000483,    // 609  move #>$483,r5
    0x72f400, 0x0004b8,    // 60b  move #>$4b8,n2
    0x380000,              // 60d  move #<$0,n0
    0x3c0700,              // 60e  move #<$7,n4
    0x3e0700,              // 60f  move #<$7,n6
    0x320000,              // 610  move #<$0,r2
    0x0d03d7,              // 611  jsr $3d7
    0x00000c,              // 612  rts

    0x56f000, 0x000b40,    // 613  move x:>$b40,a
    0x200003,              // 615  tst a
    0x052404,              // 616  bne $61a
    0x240000,              // 617  move #<$0,x0
    0x447000, 0x000b6e,    // 618  move x0,x:>$b6e
    0x340000,              // 61a  move #<$0,r4
    0x20001b,              // 61b  clr b
    0x44f000, 0x000b97,    // 61c  move x:>$b97,x0
    0x06c410, 0x000003,    // 61e  dor x0,$622
    0x014188,              // 620  add #<$1,b
    0x014188,              // 621  add #<$1,b
    0x014188,              // 622  add #<$1,b
    0x56f000, 0x000b7d,    // 623  move x:>$b7d,a
    0x200003,              // 625  tst a
    0x052402,              // 626  bne $628
    0x014188,              // 627  add #<$1,b
    0x56f000, 0x000b4a,    // 628  move x:>$b4a,a
    0x44f403, 0x000008,    // 62a  tst a #>$8,x0
    0x05a402,              // 62c  beq $62e
    0x200048,              // 62d  add x0,b
    0x014188,              // 62e  add #<$1,b
    0x56f000, 0x000b89,    // 62f  move x:>$b89,a
    0x200003,              // 631  tst a
    0x05a402,              // 632  beq $634
    0x014188,              // 633  add #<$1,b
    0x56f000, 0x000b7d,    // 634  move x:>$b7d,a
    0x014285,              // 636  cmp #<$2,a
    0x052407,              // 637  bne $63e
    0x014188,              // 638  add #<$1,b
    0x56f000, 0x000b40,    // 639  move x:>$b40,a
    0x44f403, 0x000004,    // 63b  tst a #>$4,x0
    0x202a48,              // 63d  add x0,b ifeq
    0x44f000, 0x000b97,    // 63e  move x:>$b97,x0
    0x06c410, 0x000002,    // 640  dor x0,$643
    0x014288,              // 642  add #<$2,b
    0x56f000, 0x000b7e,    // 643  move x:>$b7e,a
    0x200003,              // 645  tst a
    0x05a402,              // 646  beq $648
    0x014188,              // 647  add #<$1,b
    0x56f400, 0x000b8a,    // 648  move #>$b8a,a
    0x240000,              // 64a  move #<$0,x0
    0x200040,              // 64b  add x0,a
    0x219000,              // 64c  move a1,r0
    0x44f000, 0x000b97,    // 64d  move x:>$b97,x0
    0x06c410, 0x000006,    // 64f  dor x0,$656
    0x56d800,              // 651  move x:(r0)+,a
    0x200003,              // 652  tst a
    0x05a402,              // 653  beq $655
    0x014688,              // 654  add #<$6,b
    0x000000,              // 655  nop
    0x60f400, 0x000b8a,    // 656  move #>$b8a,r0
    0x61f400, 0x000b91,    // 658  move #>$b91,r1
    0x46f400, 0x000007,    // 65a  move #>$7,y0
    0x44f000, 0x000b97,    // 65c  move x:>$b97,x0
    0x06c410, 0x00000a,    // 65e  dor x0,$669
    0x56d800,              // 660  move x:(r0)+,a
    0x44d903,              // 661  tst a x:(r1)+,x0
    0x05a406,              // 662  beq $668
    0x014488,              // 663  add #<$4,b
    0x2000d0,              // 664  mpy y0,x0,a
    0x0c1d2e,              // 665  asl #23,a,a
    0x200018,              // 666  add a,b
    0x014288,              // 667  add #<$2,b
    0x000000,              // 668  nop
    0x56f000, 0x000b7e,    // 669  move x:>$b7e,a
    0x200003,              // 66b  tst a
    0x05a408,              // 66c  beq $674
    0x56f000, 0x000b8f,    // 66d  move x:>$b8f,a
    0x44f403, 0x00000e,    // 66f  tst a #>$e,x0
    0x05a403,              // 671  beq $674
    0x014488,              // 672  add #<$4,b
    0x200048,              // 673  add x0,b
    0x014188,              // 674  add #<$1,b
    0x56f000, 0x000b90,    // 675  move x:>$b90,a
    0x200003,              // 677  tst a
    0x05a406,              // 678  beq $67e
    0x014288,              // 679  add #<$2,b
    0x014288,              // 67a  add #<$2,b
    0x014288,              // 67b  add #<$2,b
    0x014288,              // 67c  add #<$2,b
    0x014388,              // 67d  add #<$3,b
    0x014188,              // 67e  add #<$1,b
    0x56f000, 0x000b6f,    // 67f  move x:>$b6f,a
    0x200003,              // 681  tst a
    0x05a40e,              // 682  beq $690
    0x014688,              // 683  add #<$6,b
    0x44f000, 0x000b97,    // 684  move x:>$b97,x0
    0x06c410, 0x000003,    // 686  dor x0,$68a
    0x014488,              // 688  add #<$4,b
    0x014388,              // 689  add #<$3,b
    0x56f000, 0x000b7e,    // 68a  move x:>$b7e,a
    0x200003,              // 68c  tst a
    0x05a403,              // 68d  beq $690
    0x014488,              // 68e  add #<$4,b
    0x014388,              // 68f  add #<$3,b
    0x014188,              // 690  add #<$1,b
    0x014188,              // 691  add #<$1,b
    0x21e71b,              // 692  clr b b,y1
    0x56f000, 0x000b40,    // 693  move x:>$b40,a
    0x0140c5, 0x000003,    // 695  cmp #>$3,a
    0x0d1042, 0x00000d,    // 697  bne >$6a4
    0x21e779,              // 699  tfr y1,b b,y1
    0x014988,              // 69a  add #<$9,b
    0x21e779,              // 69b  tfr y1,b b,y1
    0x014188,              // 69c  add #<$1,b
    0x014188,              // 69d  add #<$1,b
    0x56f000, 0x000b40,    // 69e  move x:>$b40,a
    0x0140c5, 0x000003,    // 6a0  cmp #>$3,a
    0x052402,              // 6a2  bne $6a4
    0x016f88,              // 6a3  add #<$2f,b
    0x014788,              // 6a4  add #<$7,b
    0x0c1ec7,              // 6a5  lsr #3,b
    0x557000, 0x000b70,    // 6a6  move b1,x:>$b70
    0x0c1e87,              // 6a8  lsl #3,b
    0x21e479,              // 6a9  tfr y1,b b,x0
    0x200048,              // 6aa  add x0,b
    0x557000, 0x000b71,    // 6ab  move b1,x:>$b71
    0x56f000, 0x000b40,    // 6ad  move x:>$b40,a
    0x200003,              // 6af  tst a
    0x052407,              // 6b0  bne $6b7
    0x20001b,              // 6b1  clr b
    0x014188,              // 6b2  add #<$1,b
    0x014188,              // 6b3  add #<$1,b
    0x015088,              // 6b4  add #<$10,b
    0x557000, 0x000b53,    // 6b5  move b1,x:>$b53
    0x56f000, 0x000b40,    // 6b7  move x:>$b40,a
    0x200003,              // 6b9  tst a
    0x05248c,              // 6ba  bne $706
    0x57f000, 0x000b51,    // 6bb  move x:>$b51,b
    0x44f000, 0x000b53,    // 6bd  move x:>$b53,x0
    0x200048,              // 6bf  add x0,b
    0x44f000, 0x000b9a,    // 6c0  move x:>$b9a,x0
    0x46f400, 0x000008,    // 6c2  move #>$8,y0
    0x2000d0,              // 6c4  mpy y0,x0,a
    0x210e00,              // 6c5  move a0,a
    0x200014,              // 6c6  sub b,a
    0x547000, 0x000b52,    // 6c7  move a1,x:>$b52
    0x56f000, 0x000b53,    // 6c9  move x:>$b53,a
    0x44f000, 0x000b9f,    // 6cb  move x:>$b9f,x0
    0x200045,              // 6cd  cmp x0,a
    0x057485,              // 6ce  bgt $713
    0x44f41b, 0x155555,    // 6cf  clr b #>$155555,x0
    0x56f000, 0x000b52,    // 6d1  move x:>$b52,a
    0x0140c4, 0x00002f,    // 6d3  sub #>$2f,a
    0x218500,              // 6d5  move a1,x1
    0x2000a8,              // 6d6  mpy x1,x0,b
    0x21af00,              // 6d7  move b1,b
    0x44f000, 0x000b71,    // 6d8  move x:>$b71,x0
    0x20004d,              // 6da  cmp x0,b
    0x05f458,              // 6db  ble $713
    0x21a500,              // 6dc  move b1,x1
    0x44f400, 0x000006,    // 6dd  move #>$6,x0
    0x2000a0,              // 6df  mpy x1,x0,a
    0x0c1d2e,              // 6e0  asl #23,a,a
    0x44f036, 0x000b52,    // 6e1  neg a x:>$b52,x0
    0x200040,              // 6e3  add x0,a
    0x0140c4, 0x00002f,    // 6e4  sub #>$2f,a
    0x21c700,              // 6e6  move a,y1
    0x0140c8, 0x000001,    // 6e7  add #>$1,b
    0x56f400, 0x000b68,    // 6e9  move #>$b68,a
    0x240000,              // 6eb  move #<$0,x0
    0x200040,              // 6ec  add x0,a
    0x219000,              // 6ed  move a1,r0
    0x20f800,              // 6ee  move y1,n0
    0x06d810, 0x000002,    // 6ef  dor n0,$6f2
    0x575800,              // 6f1  move b,x:(r0)+
    0x0140cc, 0x000001,    // 6f2  sub #>$1,b
    0x56f400, 0x000006,    // 6f4  move #>$6,a
    0x200074,              // 6f6  sub y1,a
    0x200003,              // 6f7  tst a
    0x05f405,              // 6f8  ble $6fd
    0x21d800,              // 6f9  move a,n0
    0x06d810, 0x000002,    // 6fa  dor n0,$6fd
    0x575800,              // 6fc  move b,x:(r0)+
    0x56f400, 0x000b68,    // 6fd  move #>$b68,a
    0x44f400, 0x000003,    // 6ff  move #>$3,x0
    0x200040,              // 701  add x0,a
    0x219000,              // 702  move a1,r0
    0x56e000,              // 703  move x:(r0),a
    0x016f80,              // 704  add #<$2f,a
    0x566000,              // 705  move a,x:(r0)
    0x56f400, 0x000b68,    // 706  move #>$b68,a
    0x240000,              // 708  move #<$0,x0
    0x200040,              // 709  add x0,a
    0x219000,              // 70a  move a1,r0
    0x70f000, 0x000b40,    // 70b  move x:>$b40,n0
    0x56e800,              // 70d  move x:(r0+n0),a
    0x44f000, 0x000b71,    // 70e  move x:>$b71,x0
    0x200044,              // 710  sub x0,a
    0x566800,              // 711  move a,x:(r0+n0)
    0x00000c,              // 712  rts
    0x44f400, 0x000001,    // 713  move #>$1,x0
    0x447000, 0x000b96,    // 715  move x0,x:>$b96
    0x00000c,              // 717  rts

    0x0d1080, 0x000023,    // 718  bsr >$73b
    0x200003,              // 71a  tst a
    0x05a41b,              // 71b  beq $736
    0x0d1080, 0xfffda2,    // 71c  bsr >$4be
    0x56f400, 0x000005,    // 71e  move #>$5,a
    0x44f000, 0x000b40,    // 720  move x:>$b40,x0
    0x200045,              // 722  cmp x0,a
    0x05f417,              // 723  ble $73a
    0x56f400, 0x000b68,    // 724  move #>$b68,a
    0x44f000, 0x000b40,    // 726  move x:>$b40,x0
    0x200040,              // 728  add x0,a
    0x0140c0, 0x000001,    // 729  add #>$1,a
    0x21d000,              // 72b  move a,r0
    0x56d000,              // 72c  move x:(r0)-,a
    0x44d800,              // 72d  move x:(r0)+,x0
    0x200040,              // 72e  add x0,a
    0x44f000, 0x000b7a,    // 72f  move x:>$b7a,x0
    0x45f044, 0x0004a4,    // 731  sub x0,a x:>$4a4,x1
    0x200064,              // 733  sub x1,a
    0x566000,              // 734  move a,x:(r0)
    0x050c05,              // 735  bra $73a
    0x0d1080, 0x000158,    // 736  bsr >$88e
    0x0d1080, 0xfffd86,    // 738  bsr >$4be
    0x00000c,              // 73a  rts

    0x45f400, 0xffff90,    // 73b  move #>$ffff90,x1
    0x457000, 0x00049f,    // 73d  move x1,x:>$49f
    0x0d1080, 0x00007c,    // 73f  bsr >$7bb
    0x44f400, 0x000008,    // 741  move #>$8,x0
    0x447000, 0x00049e,    // 743  move x0,x:>$49e
    0x240000,              // 745  move #<$0,x0
    0x447000, 0x0004b5,    // 746  move x0,x:>$4b5
    0x50f000, 0x00049e,    // 748  move x:>$49e,a0
    0x00000a,              // 74a  dec a
    0x507000, 0x00049e,    // 74b  move a0,x:>$49e
    0x0d1080, 0x000087,    // 74d  bsr >$7d4
    0x20000b,              // 74f  tst b
    0x059409,              // 750  blt $759
    0x44f400, 0x000001,    // 751  move #>$1,x0
    0x447000, 0x0004b5,    // 753  move x0,x:>$4b5
    0x44f000, 0x00049f,    // 755  move x:>$49f,x0
    0x447000, 0x0004b6,    // 757  move x0,x:>$4b6
    0x56f000, 0x0004b5,    // 759  move x:>$4b5,a
    0x200003,              // 75b  tst a
    0x05a40f,              // 75c  beq $76b
    0x56f400, 0x000010,    // 75d  move #>$10,a
    0x21c400,              // 75f  move a,x0
    0x567000, 0x0004a0,    // 760  move a,x:>$4a0
    0x56f000, 0x00049f,    // 762  move x:>$49f,a
    0x567000, 0x0004a1,    // 764  move a,x:>$4a1
    0x200040,              // 766  add x0,a
    0x200022,              // 767  asr a
    0x567000, 0x00049f,    // 768  move a,x:>$49f
    0x050c0e,              // 76a  bra $778
    0x56f400, 0xffff10,    // 76b  move #>$ffff10,a
    0x21c400,              // 76d  move a,x0
    0x567000, 0x0004a1,    // 76e  move a,x:>$4a1
    0x56f000, 0x00049f,    // 770  move x:>$49f,a
    0x567000, 0x0004a0,    // 772  move a,x:>$4a0
    0x200040,              // 774  add x0,a
    0x200022,              // 775  asr a
    0x567000, 0x00049f,    // 776  move a,x:>$49f
    0x0d1080, 0x000043,    // 778  bsr >$7bb
    0x0d1080, 0x00005a,    // 77a  bsr >$7d4
    0x20000b,              // 77c  tst b
    0x05940e,              // 77d  blt $78b
    0x44f000, 0x00049f,    // 77e  move x:>$49f,x0
    0x447000, 0x0004a1,    // 780  move x0,x:>$4a1
    0x44f400, 0x000001,    // 782  move #>$1,x0
    0x447000, 0x0004b5,    // 784  move x0,x:>$4b5
    0x44f000, 0x00049f,    // 786  move x:>$49f,x0
    0x447000, 0x0004b6,    // 788  move x0,x:>$4b6
    0x050c05,              // 78a  bra $78f
    0x44f000, 0x00049f,    // 78b  move x:>$49f,x0
    0x447000, 0x0004a0,    // 78d  move x0,x:>$4a0
    0x56f000, 0x0004a0,    // 78f  move x:>$4a0,a
    0x44f000, 0x0004a1,    // 791  move x:>$4a1,x0
    0x21c644,              // 793  sub x0,a a,y0
    0x0140c5, 0x000001,    // 794  cmp #>$1,a
    0x052408,              // 796  bne $79e
    0x0d1080, 0x000128,    // 797  bsr >$8bf
    0x44f400, 0x000001,    // 799  move #>$1,x0
    0x447000, 0x0004b5,    // 79b  move x0,x:>$4b5
    0x050c1b,              // 79d  bra $7b8
    0x200051,              // 79e  tfr y0,a
    0x200040,              // 79f  add x0,a
    0x200022,              // 7a0  asr a
    0x200045,              // 7a1  cmp x0,a
    0x057404,              // 7a2  bgt $7a6
    0x208e00,              // 7a3  move x0,a
    0x014180,              // 7a4  add #<$1,a
    0x050c05,              // 7a5  bra $7aa
    0x200055,              // 7a6  cmp y0,a
    0x059403,              // 7a7  blt $7aa
    0x20ce00,              // 7a8  move y0,a
    0x014184,              // 7a9  sub #<$1,a
    0x547000, 0x00049f,    // 7aa  move a1,x:>$49f
    0x56f000, 0x00049e,    // 7ac  move x:>$49e,a
    0x014184,              // 7ae  sub #<$1,a
    0x547000, 0x00049e,    // 7af  move a1,x:>$49e
    0x057787,              // 7b1  bgt $778
    0x56f000, 0x0004b5,    // 7b2  move x:>$4b5,a
    0x014185,              // 7b4  cmp #<$1,a
    0x052403,              // 7b5  bne $7b8
    0x0d1080, 0x000109,    // 7b6  bsr >$8bf
    0x56f000, 0x0004b5,    // 7b8  move x:>$4b5,a
    0x00000c,              // 7ba  rts

    0x56f000, 0x00049f,    // 7bb  move x:>$49f,a
    0x0140c0, 0x0000f0,    // 7bd  add #>$f0,a
    0x0c1c08,              // 7bf  asr #4,a,a
    0x218400,              // 7c0  move a1,x0
    0x2c0000,              // 7c1  move #<$0,a1
    0x0c1d08,              // 7c2  asl #4,a,a
    0x218600,              // 7c3  move a1,y0
    0x60f400, 0x000b73,    // 7c4  move #>$b73,r0
    0x62f400, 0x000b79,    // 7c6  move #>$b79,r2
    0x64f400, 0x000b74,    // 7c8  move #>$b74,r4
    0x3c0500,              // 7ca  move #<$5,n4
    0x70f000, 0x000b97,    // 7cb  move x:>$b97,n0
    0x229500,              // 7cd  move r4,r5
    0x445800,              // 7ce  move x0,x:(r0)+
    0x465a00,              // 7cf  move y0,x:(r2)+
    0x06d810, 0x000002,    // 7d0  dor n0,$7d3
    0x465d00,              // 7d2  move y0,x:(r5)+
    0x00000c,              // 7d3  rts

    0x70f000, 0x000b40,    // 7d4  move x:>$b40,n0
    0x60f400, 0x000b68,    // 7d6  move #>$b68,r0
    0x57e800,              // 7d8  move x:(r0+n0),b
    0x21fa00,              // 7d9  move b,n2
    0x56f000, 0x0004c0,    // 7da  move x:>$4c0,a
    0x200003,              // 7dc  tst a
    0x05a545,              // 7dd  beq $882
    0x56f400, 0x000001,    // 7de  move #>$1,a
    0x567000, 0x0004b7,    // 7e0  move a,x:>$4b7
    0x56f400, 0x000000,    // 7e2  move #>$0,a
    0x44f000, 0x000b73,    // 7e4  move x:>$b73,x0
    0x200045,              // 7e6  cmp x0,a
    0x05a404,              // 7e7  beq $7eb
    0x240000,              // 7e8  move #<$0,x0
    0x447000, 0x0004b7,    // 7e9  move x0,x:>$4b7
    0x46f400, 0x000000,    // 7eb  move #>$0,y0
    0x60f400, 0x000b74,    // 7ed  move #>$b74,r0
    0x44f000, 0x000b97,    // 7ef  move x:>$b97,x0
    0x06c410, 0x000008,    // 7f1  dor x0,$7fa
    0x56d800,              // 7f3  move x:(r0)+,a
    0x200055,              // 7f4  cmp y0,a
    0x05a404,              // 7f5  beq $7f9
    0x200013,              // 7f6  clr a
    0x567000, 0x0004b7,    // 7f7  move a,x:>$4b7
    0x000000,              // 7f9  nop
    0x56f000, 0x000b7e,    // 7fa  move x:>$b7e,a
    0x200003,              // 7fc  tst a
    0x05a408,              // 7fd  beq $805
    0x56f000, 0x000b79,    // 7fe  move x:>$b79,a
    0x200055,              // 800  cmp y0,a
    0x05a404,              // 801  beq $805
    0x200013,              // 802  clr a
    0x567000, 0x0004b7,    // 803  move a,x:>$4b7
    0x300700,              // 805  move #<$7,r0
    0x0b70c4, 0x000cb2,    // 806  move y:(r0+$cb2),x0
    0x447000, 0x0004bf,    // 808  move x0,x:>$4bf
    0x60f413, 0x0004a5,    // 80a  clr a #>$4a5,r0
    0x061090, 0x000002,    // 80c  dor #16,$80f
    0x565800,              // 80e  move a,x:(r0)+
    0x360000,              // 80f  move #<$0,r6
    0x44f000, 0x000b97,    // 810  move x:>$b97,x0
    0x06c410, 0x000036,    // 812  dor x0,$849
    0x56f400, 0x000b74,    // 814  move #>$b74,a
    0x22c400,              // 816  move r6,x0
    0x200040,              // 817  add x0,a
    0x219000,              // 818  move a1,r0
    0x56f000, 0x000b73,    // 819  move x:>$b73,a
    0x44e000,              // 81b  move x:(r0),x0
    0x014f84,              // 81c  sub #<$f,a
    0x0c1d08,              // 81d  asl #4,a,a
    0x200040,              // 81e  add x0,a
    0x0c1d04,              // 81f  asl #2,a,a
    0x547000, 0x0004a2,    // 820  move a1,x:>$4a2
    0x56f400, 0x000ba5,    // 822  move #>$ba5,a
    0x22c400,              // 824  move r6,x0
    0x200040,              // 825  add x0,a
    0x219000,              // 826  move a1,r0
    0x250000,              // 827  move #<$0,x1
    0x47e000,              // 828  move x:(r0),y1
    0x22c400,              // 829  move r6,x0
    0x46f400, 0x0000b5,    // 82a  move #>$b5,y0
    0x44f4d0, 0x0000fa,    // 82c  mpy y0,x0,a #>$fa,x0
    0x0c1d2e,              // 82e  asl #23,a,a
    0x200040,              // 82f  add x0,a
    0x219000,              // 830  move a1,r0
    0x22c400,              // 831  move r6,x0
    0x46f400, 0x0000b5,    // 832  move #>$b5,y0
    0x44f0d0, 0x000b72,    // 834  mpy y0,x0,a x:>$b72,x0
    0x0c1d2e,              // 836  asl #23,a,a
    0x200040,              // 837  add x0,a
    0x219100,              // 838  move a1,r1
    0x22c400,              // 839  move r6,x0
    0x46f400, 0x000032,    // 83a  move #>$32,y0
    0x44f4d0, 0x000000,    // 83c  mpy y0,x0,a #>$0,x0
    0x0c1d2e,              // 83e  asl #23,a,a
    0x200040,              // 83f  add x0,a
    0x219200,              // 840  move a1,r2
    0x65f400, 0x000f1a,    // 841  move #>$f1a,r5
    0x667000, 0x000b41,    // 843  move r6,x:>$b41
    0x0d0486,              // 845  jsr $486
    0x66f000, 0x000b41,    // 846  move x:>$b41,r6
    0x205e00,              // 848  move (r6)+
    0x56f000, 0x000b7e,    // 849  move x:>$b7e,a
    0x200003,              // 84b  tst a
    0x05a417,              // 84c  beq $863
    0x56f000, 0x000b73,    // 84d  move x:>$b73,a
    0x44f000, 0x000b79,    // 84f  move x:>$b79,x0
    0x014f84,              // 851  sub #<$f,a
    0x0c1d08,              // 852  asl #4,a,a
    0x200040,              // 853  add x0,a
    0x0c1d04,              // 854  asl #2,a,a
    0x547000, 0x0004a2,    // 855  move a1,x:>$4a2
    0x250000,              // 857  move #<$0,x1
    0x47f400, 0x000007,    // 858  move #>$7,y1
    0x60f400, 0x000483,    // 85a  move #>$483,r0
    0x61f400, 0x000b39,    // 85c  move #>$b39,r1
    0x62f400, 0x0004b8,    // 85e  move #>$4b8,r2
    0x65f400, 0x000f1a,    // 860  move #>$f1a,r5
    0x0d0486,              // 862  jsr $486
    0x60f400, 0x0004a6,    // 863  move #>$4a6,r0
    0x66f41b, 0x000cfb,    // 865  clr b #>$cfb,r6
    0x44d800,              // 867  move x:(r0)+,x0
    0x47f413, 0xd55555,    // 868  clr a #>$d55555,y1
    0x20e800,              // 86a  move y1,a0
    0x4edec6,              // 86b  mac -x0,y1,a y:(r6)+,y0
    0x218413,              // 86c  clr a a1,x0
    0x44d8da,              // 86d  mac y0,x0,b x:(r0)+,x0
    0x20e800,              // 86e  move y1,a0
    0x4edec6,              // 86f  mac -x0,y1,a y:(r6)+,y0
    0x218400,              // 870  move a1,x0
    0xf0d8da,              // 871  mac y0,x0,b x:(r0)+,x0 y:(r6)+,y0
    0x44d8da,              // 872  mac y0,x0,b x:(r0)+,x0
    0x47f413, 0xc00000,    // 873  clr a #>$c00000,y1
    0x20e800,              // 875  move y1,a0
    0x4edec6,              // 876  mac -x0,y1,a y:(r6)+,y0
    0x218400,              // 877  move a1,x0
    0x2000da,              // 878  mac y0,x0,b
    0xf0d800,              // 879  move x:(r0)+,x0 y:(r6)+,y0
    0x060a90, 0x000002,    // 87a  dor #10,$87d
    0xf0d8da,              // 87c  mac y0,x0,b x:(r0)+,x0 y:(r6)+,y0
    0x2000da,              // 87d  mac y0,x0,b
    0x0c1dae,              // 87e  asl #23,b,a
    0x567000, 0x000b7a,    // 87f  move a,x:>$b7a
    0x050c02,              // 881  bra $883
    0x050c00,              // 882  bra $882
    0x44f01b, 0x000b7a,    // 883  clr b x:>$b7a,x0
    0x234f00,              // 885  move n2,b
    0x20004c,              // 886  sub x0,b
    0x21fa00,              // 887  move b,n2
    0x20000b,              // 888  tst b
    0x051402,              // 889  bge $88b
    0x050c03,              // 88a  bra $88d
    0x0d1080, 0xfffc33,    // 88b  bsr >$4be
    0x00000c,              // 88d  rts

    0x60f41b, 0x000b7a,    // 88e  clr b #>$b7a,r0
    0x576000,              // 890  move b,x:(r0)
    0x60f400, 0x000b73,    // 891  move #>$b73,r0
    0x62f400, 0x000b79,    // 893  move #>$b79,r2
    0x64f400, 0x000b74,    // 895  move #>$b74,r4
    0x70f000, 0x000b97,    // 897  move x:>$b97,n0
    0x229500,              // 899  move r4,r5
    0x576000,              // 89a  move b,x:(r0)
    0x576200,              // 89b  move b,x:(r2)
    0x06d810, 0x000002,    // 89c  dor n0,$89f
    0x575d00,              // 89e  move b,x:(r5)+
    0x360000,              // 89f  move #<$0,r6
    0x44f000, 0x000b97,    // 8a0  move x:>$b97,x0
    0x06c410, 0x000012,    // 8a2  dor x0,$8b5
    0x22c400,              // 8a4  move r6,x0
    0x46f400, 0x0000b5,    // 8a5  move #>$b5,y0
    0x44f0d0, 0x000b72,    // 8a7  mpy y0,x0,a x:>$b72,x0
    0x0c1d2e,              // 8a9  asl #23,a,a
    0x200040,              // 8aa  add x0,a
    0x219000,              // 8ab  move a1,r0
    0x56f400, 0x000ba5,    // 8ac  move #>$ba5,a
    0x22c400,              // 8ae  move r6,x0
    0x200040,              // 8af  add x0,a
    0x219200,              // 8b0  move a1,r2
    0x066210, 0x000002,    // 8b1  dor x:(r2),$8b4
    0x575800,              // 8b3  move b,x:(r0)+
    0x205e00,              // 8b4  move (r6)+
    0x56f000, 0x000b7e,    // 8b5  move x:>$b7e,a
    0x200003,              // 8b7  tst a
    0x05a406,              // 8b8  beq $8be
    0x60f400, 0x000b39,    // 8b9  move #>$b39,r0
    0x060790, 0x000002,    // 8bb  dor #7,$8be
    0x575800,              // 8bd  move b,x:(r0)+
    0x00000c,              // 8be  rts

    0x44f000, 0x0004b6,    // 8bf  move x:>$4b6,x0
    0x447000, 0x00049f,    // 8c1  move x0,x:>$49f
    0x0d1080, 0xfffef8,    // 8c3  bsr >$7bb
    0x050a0f,              // 8c5  bsr $7d4
    0x00000c,              // 8c6  rts

    0x20001b,              // 8c7  clr b
    0x015088,              // 8c8  add #<$10,b
    0x015088,              // 8c9  add #<$10,b
    0x014288,              // 8ca  add #<$2,b
    0x014688,              // 8cb  add #<$6,b
    0x014588,              // 8cc  add #<$5,b
    0x014388,              // 8cd  add #<$3,b
    0x014388,              // 8ce  add #<$3,b
    0x56f000, 0x000b7d,    // 8cf  move x:>$b7d,a
    0x014185,              // 8d1  cmp #<$1,a
    0x05a404,              // 8d2  beq $8d6
    0x014186,              // 8d3  and #<$1,a
    0x05a402,              // 8d4  beq $8d6
    0x014288,              // 8d5  add #<$2,b
    0x56f000, 0x000b7d,    // 8d6  move x:>$b7d,a
    0x014486,              // 8d8  and #<$4,a
    0x05a402,              // 8d9  beq $8db
    0x014288,              // 8da  add #<$2,b
    0x56f000, 0x000b7d,    // 8db  move x:>$b7d,a
    0x014285,              // 8dd  cmp #<$2,a
    0x052402,              // 8de  bne $8e0
    0x014288,              // 8df  add #<$2,b
    0x014188,              // 8e0  add #<$1,b
    0x014588,              // 8e1  add #<$5,b
    0x014188,              // 8e2  add #<$1,b
    0x56f000, 0x000b4c,    // 8e3  move x:>$b4c,a
    0x44f403, 0x000008,    // 8e5  tst a #>$8,x0
    0x05a402,              // 8e7  beq $8e9
    0x200048,              // 8e8  add x0,b
    0x014188,              // 8e9  add #<$1,b
    0x014188,              // 8ea  add #<$1,b
    0x014188,              // 8eb  add #<$1,b
    0x014188,              // 8ec  add #<$1,b
    0x014188,              // 8ed  add #<$1,b
    0x014188,              // 8ee  add #<$1,b
    0x014188,              // 8ef  add #<$1,b
    0x577000, 0x000b51,    // 8f0  move b,x:>$b51
    0x00000c,              // 8f2  rts

    0x360000,              // 8f3  move #<$0,r6
    0x44f000, 0x000b97,    // 8f4  move x:>$b97,x0
    0x06c410, 0x000034,    // 8f6  dor x0,$92b
    0x56f400, 0x000b8a,    // 8f8  move #>$b8a,a
    0x22c400,              // 8fa  move r6,x0
    0x200040,              // 8fb  add x0,a
    0x219000,              // 8fc  move a1,r0
    0x56e000,              // 8fd  move x:(r0),a
    0x219203,              // 8fe  tst a a1,r2
    0x05a44b,              // 8ff  beq $92a
    0x22c400,              // 900  move r6,x0
    0x46f400, 0x0000b5,    // 901  move #>$b5,y0
    0x44f4d0, 0x0000fa,    // 903  mpy y0,x0,a #>$fa,x0
    0x0c1d2e,              // 905  asl #23,a,a
    0x200040,              // 906  add x0,a
    0x219000,              // 907  move a1,r0
    0x56f400, 0x000b5c,    // 908  move #>$b5c,a
    0x22c400,              // 90a  move r6,x0
    0x200040,              // 90b  add x0,a
    0x219100,              // 90c  move a1,r1
    0x70e100,              // 90d  move x:(r1),n0
    0x0b72d9, 0x000f12,    // 90e  move y:(r2+$f12),n1
    0x56f400, 0x000b91,    // 910  move #>$b91,a
    0x22c400,              // 912  move r6,x0
    0x200040,              // 913  add x0,a
    0x219100,              // 914  move a1,r1
    0x72e100,              // 915  move x:(r1),n2
    0x45d800,              // 916  move x:(r0)+,x1
    0x22c400,              // 917  move r6,x0
    0x46f400, 0x0000b5,    // 918  move #>$b5,y0
    0x44f4d0, 0x0007b0,    // 91a  mpy y0,x0,a #>$7b0,x0
    0x0c1d2e,              // 91c  asl #23,a,a
    0x200040,              // 91d  add x0,a
    0x219500,              // 91e  move a1,r5
    0x455d00,              // 91f  move x1,x:(r5)+
    0x22c400,              // 920  move r6,x0
    0x46f400, 0x00001f,    // 921  move #>$1f,y0
    0x44f4d0, 0x000000,    // 923  mpy y0,x0,a #>$0,x0
    0x0c1d2e,              // 925  asl #23,a,a
    0x200040,              // 926  add x0,a
    0x219400,              // 927  move a1,r4
    0x4d5c00,              // 928  move x1,y:(r4)+
    0x0d051e,              // 929  jsr $51e
    0x205e00,              // 92a  move (r6)+
    0x56f000, 0x000b7e,    // 92b  move x:>$b7e,a
    0x200003,              // 92d  tst a
    0x05a413,              // 92e  beq $941
    0x56f000, 0x000b8f,    // 92f  move x:>$b8f,a
    0x200003,              // 931  tst a
    0x05a40f,              // 932  beq $941
    0x60f400, 0x000483,    // 933  move #>$483,r0
    0x380600,              // 935  move #<$6,n0
    0x79f000, 0x000f13,    // 936  move y:>$f13,n1
    0x3a0200,              // 938  move #<$2,n2
    0x45d800,              // 939  move x:(r0)+,x1
    0x65f400, 0x000b39,    // 93a  move #>$b39,r5
    0x455d00,              // 93c  move x1,x:(r5)+
    0x64f400, 0x00009b,    // 93d  move #>$9b,r4
    0x4d5c00,              // 93f  move x1,y:(r4)+
    0x0d051e,              // 940  jsr $51e
    0x00000c,              // 941  rts

    0x56f400, 0x000016,    // 942  move #>$16,a
    0x57f400, 0x000001,    // 944  move #>$1,b
    0x70f400, 0x000390,    // 946  move #>$390,n0
    0x390000,              // 948  move #<$0,n1
    0x60f400, 0x0000fa,    // 949  move #>$fa,r0
    0x0bf080, 0x000180,    // 94b  jsr >$180
    0x200003,              // 94d  tst a
    0x052400,              // 94e  bne $94e
    0x00000c,              // 94f  rts

    0x00000c,              // 950  rts

    0x00000c,              // 951  rts
};

/* number 4: packs the frame */
extern const DWORD g_adwEpOverlay3[1747] = {
    0xd01b40, 0x0006d3, 0x040172, 0x0fc6c2,  // the mark, words in all, number of the overlay and 0x172, checksum: all words together give 0 in 24 bits

    0x447000, 0x0000fb,    // 304  move x0,x:>$fb
    0x20000b,              // 306  tst b
    0x05a403,              // 307  beq $30a
    0x0d1080, 0x0006c0,    // 308  bsr >$9c8
    0x0d1080, 0x00066c,    // 30a  bsr >$976
    0x57f000, 0x0000fb,    // 30c  move x:>$fb,b
    0x60f40b, 0x00001f,    // 30e  tst b #>$1f,r0
    0x052412,              // 310  bne $322
    0x240000,              // 311  move #<$0,x0
    0x447000, 0x000b4f,    // 312  move x0,x:>$b4f
    0x447000, 0x000b50,    // 314  move x0,x:>$b50
    0x44f400, 0xf87200,    // 316  move #>$f87200,x0
    0x445800,              // 318  move x0,x:(r0)+
    0x44f400, 0x4e1f00,    // 319  move #>$4e1f00,x0
    0x445800,              // 31b  move x0,x:(r0)+
    0x44f400, 0x000100,    // 31c  move #>$100,x0
    0x445800,              // 31e  move x0,x:(r0)+
    0x44f400, 0x500000,    // 31f  move #>$500000,x0
    0x445800,              // 321  move x0,x:(r0)+
    0x56f000, 0x000b4f,    // 322  move x:>$b4f,a
    0x44f003, 0x000b50,    // 324  tst a x:>$b50,x0
    0x05a402,              // 326  beq $328
    0x445800,              // 327  move x0,x:(r0)+
    0x57f400, 0x000010,    // 328  move #>$10,b
    0x0d1080, 0x0001a6,    // 32a  bsr >$4d0
    0x44f400, 0x000000,    // 32c  move #>$0,x0
    0x200045,              // 32e  cmp x0,a
    0x057400,              // 32f  bgt $32f
    0x205800,              // 330  move (r0)+
    0x56d800,              // 331  move x:(r0)+,a
    0x57f000, 0x0000fb,    // 332  move x:>$fb,b
    0x44f40b, 0x000004,    // 334  tst b #>$4,x0
    0x202a40,              // 336  add x0,a ifeq
    0x57f000, 0x000b4f,    // 337  move x:>$b4f,b
    0x44f40b, 0x000001,    // 339  tst b #>$1,x0
    0x202240,              // 33b  add x0,a ifne
    0x240000,              // 33c  move #<$0,x0
    0x250000,              // 33d  move #<$0,x1
    0x60f400, 0x00001f,    // 33e  move #>$1f,r0
    0x0ccc80, 0x000007,    // 340  brclr #0,a1,$347
    0x0acc40,              // 342  bclr #0,a1
    0x219800,              // 343  move a1,n0
    0x44f400, 0x000001,    // 344  move #>$1,x0
    0x45e800,              // 346  move x:(r0+n0),x1
    0x447000, 0x000b4f,    // 347  move x0,x:>$b4f
    0x457000, 0x000b50,    // 349  move x1,x:>$b50
    0x218400,              // 34b  move a1,x0
    0x56f000, 0x0000fb,    // 34c  move x:>$fb,a
    0x0d1080, 0x000636,    // 34e  bsr >$984
    0x00000c,              // 350  rts

    // 351  nothing in this program leads here
    0x46f461, 0x000010,    // 351  tfr x1,a #>$10,y0
    0x230700,              // 353  move n0,y1
    0x06d910, 0x00000a,    // 354  dor n1,$35f
    0x50d97c,              // 356  sub y1,b x:(r1)+,a0
    0x057407,              // 357  bgt $35e
    0x21e478,              // 358  add y1,b b,x0
    0x0c1e46,              // 359  asl b1,a,a
    0x0c1e90,              // 35a  lsl #8,a
    0x21e449,              // 35b  tfr x0,b b,x0
    0x545a58,              // 35c  add y0,b a1,x:(r2)+
    0x0c1e68,              // 35d  asr x0,a,a
    0x0c1e4e,              // 35e  asl y1,a,a
    0x218500,              // 35f  move a1,x1
    0x00000c,              // 360  rts

    0x46f461, 0x000010,    // 361  tfr x1,a #>$10,y0
    0x230700,              // 363  move n0,y1
    0x50d97c,              // 364  sub y1,b x:(r1)+,a0
    0x057407,              // 365  bgt $36c
    0x21e478,              // 366  add y1,b b,x0
    0x0c1e46,              // 367  asl b1,a,a
    0x0c1e90,              // 368  lsl #8,a
    0x21e449,              // 369  tfr x0,b b,x0
    0x545a58,              // 36a  add y0,b a1,x:(r2)+
    0x0c1e68,              // 36b  asr x0,a,a
    0x0c1e4e,              // 36c  asl y1,a,a
    0x218500,              // 36d  move a1,x1
    0x00000c,              // 36e  rts

    0x46f400, 0x000010,    // 36f  move #>$10,y0
    0x230700,              // 371  move n0,y1
    0x06d910, 0x00000d,    // 372  dor n1,$380
    0x56d900,              // 374  move x:(r1)+,a
    0x0c1e6e,              // 375  asr y1,a,a
    0x20ac7c,              // 376  sub y1,b x1,a1
    0x057407,              // 377  bgt $37e
    0x21e478,              // 378  add y1,b b,x0
    0x0c1e46,              // 379  asl b1,a,a
    0x0c1e90,              // 37a  lsl #8,a
    0x21e449,              // 37b  tfr x0,b b,x0
    0x545a58,              // 37c  add y0,b a1,x:(r2)+
    0x0c1e68,              // 37d  asr x0,a,a
    0x0c1e4e,              // 37e  asl y1,a,a
    0x218500,              // 37f  move a1,x1
    0x00000c,              // 380  rts

    0x46f400, 0x000010,    // 381  move #>$10,y0
    0x230700,              // 383  move n0,y1
    0x06d910, 0x00000d,    // 384  dor n1,$392
    0x5ed900,              // 386  move y:(r1)+,a
    0x0c1e6e,              // 387  asr y1,a,a
    0x20ac7c,              // 388  sub y1,b x1,a1
    0x057407,              // 389  bgt $390
    0x21e478,              // 38a  add y1,b b,x0
    0x0c1e46,              // 38b  asl b1,a,a
    0x0c1e90,              // 38c  lsl #8,a
    0x21e449,              // 38d  tfr x0,b b,x0
    0x545a58,              // 38e  add y0,b a1,x:(r2)+
    0x0c1e68,              // 38f  asr x0,a,a
    0x0c1e4e,              // 390  asl y1,a,a
    0x218500,              // 391  move a1,x1
    0x00000c,              // 392  rts

    0x46f400, 0x000010,    // 393  move #>$10,y0
    0x230700,              // 395  move n0,y1
    0x56d900,              // 396  move x:(r1)+,a
    0x0c1e6e,              // 397  asr y1,a,a
    0x20ac7c,              // 398  sub y1,b x1,a1
    0x057407,              // 399  bgt $3a0
    0x21e478,              // 39a  add y1,b b,x0
    0x0c1e46,              // 39b  asl b1,a,a
    0x0c1e90,              // 39c  lsl #8,a
    0x21e449,              // 39d  tfr x0,b b,x0
    0x545a58,              // 39e  add y0,b a1,x:(r2)+
    0x0c1e68,              // 39f  asr x0,a,a
    0x0c1e4e,              // 3a0  asl y1,a,a
    0x218500,              // 3a1  move a1,x1
    0x00000c,              // 3a2  rts

    0x46f400, 0x000010,    // 3a3  move #>$10,y0
    0x230700,              // 3a5  move n0,y1
    0x5ed900,              // 3a6  move y:(r1)+,a
    0x0c1e6e,              // 3a7  asr y1,a,a
    0x20ac7c,              // 3a8  sub y1,b x1,a1
    0x057407,              // 3a9  bgt $3b0
    0x21e478,              // 3aa  add y1,b b,x0
    0x0c1e46,              // 3ab  asl b1,a,a
    0x0c1e90,              // 3ac  lsl #8,a
    0x21e449,              // 3ad  tfr x0,b b,x0
    0x545a58,              // 3ae  add y0,b a1,x:(r2)+
    0x0c1e68,              // 3af  asr x0,a,a
    0x0c1e4e,              // 3b0  asl y1,a,a
    0x218500,              // 3b1  move a1,x1
    0x00000c,              // 3b2  rts

    0x61f400, 0x000d12,    // 3b3  move #>$d12,r1
    0x46f400, 0x0000ff,    // 3b5  move #>$ff,y0
    0x06d810, 0x00000e,    // 3b7  dor n0,$3c6
    0x0c1c90,              // 3b9  asr #8,b,a
    0x200056,              // 3ba  and y0,a
    0x51d800,              // 3bb  move x:(r0)+,b0
    0x219900,              // 3bc  move a1,n1
    0x0c1d91,              // 3bd  asl #8,b,b
    0x4ce900,              // 3be  move y:(r1+n1),x0
    0x20004b,              // 3bf  eor x0,b
    0x0c1c90,              // 3c0  asr #8,b,a
    0x200056,              // 3c1  and y0,a
    0x219900,              // 3c2  move a1,n1
    0x0c1d91,              // 3c3  asl #8,b,b
    0x4ce900,              // 3c4  move y:(r1+n1),x0
    0x20004b,              // 3c5  eor x0,b
    0x0c1e91,              // 3c6  lsl #8,b
    0x21ae00,              // 3c7  move b1,a
    0x0c1c11,              // 3c8  asr #8,a,b
    0x00000c,              // 3c9  rts

    0x61f41b, 0x000e12,    // 3ca  clr b #>$e12,r1
    0x46f400, 0x0000ff,    // 3cc  move #>$ff,y0
    0x204800,              // 3ce  move (r0)+n0
    0x06d810, 0x00000d,    // 3cf  dor n0,$3dd
    0x21ae5e,              // 3d1  and y0,b b1,a
    0x44f800,              // 3d2  move x:-(r0),x0
    0x21b900,              // 3d3  move b1,n1
    0x0c1ed0,              // 3d4  lsr #8,a
    0x200042,              // 3d5  or x0,a
    0x4ce900,              // 3d6  move y:(r1+n1),x0
    0x200043,              // 3d7  eor x0,a
    0x218f56,              // 3d8  and y0,a a1,b
    0x219900,              // 3d9  move a1,n1
    0x0c1ed1,              // 3da  lsr #8,b
    0x4ce900,              // 3db  move y:(r1+n1),x0
    0x20004b,              // 3dc  eor x0,b
    0x0c1e91,              // 3dd  lsl #8,b
    0x21ae00,              // 3de  move b1,a
    0x0c1c11,              // 3df  asr #8,a,b
    0x00000c,              // 3e0  rts

    // 3e1  a routine for each of 16 values
    0x000479, 0x0003fa, 0x000417, 0x000434, 0x00043b, 0x000454, 0x00045b, 0x00045e,
    0x000461, 0x000464, 0x000467, 0x00046a, 0x00046d, 0x000470, 0x000473, 0x000476,

    0x74f400, 0x0003e1,    // 3f1  move #>$3e1,n4
    0x06d810, 0x000086,    // 3f3  dor n0,$47a
    0x64dd00,              // 3f5  move x:(r5)+,r4
    0x56e000,              // 3f6  move x:(r0),a
    0x07ec96,              // 3f7  movem p:(r4+n4),r6
    0x218500,              // 3f8  move a1,x1
    0x0ae680,              // 3f9  jmp (r6)

    0x44f400, 0x000003,    // 3fa  move #>$3,x0
    0x62f4a0, 0x000005,    // 3fc  mpy x1,x0,a #>$5,r2
    0x72f040, 0x000002,    // 3fe  add x0,a x:>$2,n2
    0x234f22,              // 400  asr a n2,b
    0x39010b,              // 401  tst b #<$1,n1
    0x546a00,              // 402  move a1,x:(r2+n2)
    0x052404,              // 403  bne $407
    0x607000, 0x00000d,    // 404  move r0,x:>$d
    0x050c0e,              // 406  bra $414
    0x66f400, 0x000d0a,    // 407  move #>$d0a,r6
    0x232400,              // 409  move n1,x0
    0x39024d,              // 40a  cmp x0,b #<$2,n1
    0x05a409,              // 40b  beq $414
    0xf0da00,              // 40c  move x:(r2)+,x0 y:(r6)+,y0
    0xf0dad0,              // 40d  mpy y0,x0,a x:(r2)+,x0 y:(r6)+,y0
    0xf0dad2,              // 40e  mac y0,x0,a x:(r2)+,x0 y:(r6)+,y0
    0x66f0d2, 0x00000d,    // 40f  mac y0,x0,a x:>$d,r6
    0x0c1d24,              // 411  asl #18,a,a
    0x390000,              // 412  move #<$0,n1
    0x506600,              // 413  move a0,x:(r6)
    0x717013, 0x000002,    // 414  clr a n1,x:>$2
    0x050cc3,              // 416  bra $479

    0x44f400, 0x000005,    // 417  move #>$5,x0
    0x62f4a0, 0x000008,    // 419  mpy x1,x0,a #>$8,r2
    0x72f040, 0x000003,    // 41b  add x0,a x:>$3,n2
    0x234f22,              // 41d  asr a n2,b
    0x39010b,              // 41e  tst b #<$1,n1
    0x546a00,              // 41f  move a1,x:(r2+n2)
    0x052404,              // 420  bne $424
    0x607000, 0x00000e,    // 421  move r0,x:>$e
    0x050c0e,              // 423  bra $431
    0x66f400, 0x000d0d,    // 424  move #>$d0d,r6
    0x232400,              // 426  move n1,x0
    0x39024d,              // 427  cmp x0,b #<$2,n1
    0x05a409,              // 428  beq $431
    0xf0da00,              // 429  move x:(r2)+,x0 y:(r6)+,y0
    0xf0dad0,              // 42a  mpy y0,x0,a x:(r2)+,x0 y:(r6)+,y0
    0xf0dad2,              // 42b  mac y0,x0,a x:(r2)+,x0 y:(r6)+,y0
    0x66f0d2, 0x00000e,    // 42c  mac y0,x0,a x:>$e,r6
    0x0c1d20,              // 42e  asl #16,a,a
    0x390000,              // 42f  move #<$0,n1
    0x506600,              // 430  move a0,x:(r6)
    0x717013, 0x000003,    // 431  clr a n1,x:>$3
    0x050c86,              // 433  bra $479

    0x44f400, 0x000007,    // 434  move #>$7,x0
    0x2000a0,              // 436  mpy x1,x0,a
    0x200040,              // 437  add x0,a
    0x0c1d38,              // 438  asl #28,a,a
    0x0c1c10,              // 439  asr #8,a,a
    0x050c5f,              // 43a  bra $479

    0x44f400, 0x00000b,    // 43b  move #>$b,x0
    0x62f4a0, 0x00000b,    // 43d  mpy x1,x0,a #>$b,r2
    0x72f040, 0x000004,    // 43f  add x0,a x:>$4,n2
    0x234f22,              // 441  asr a n2,b
    0x39010b,              // 442  tst b #<$1,n1
    0x66f400, 0x000d10,    // 443  move #>$d10,r6
    0x546a00,              // 445  move a1,x:(r2+n2)
    0x052404,              // 446  bne $44a
    0x607000, 0x00000f,    // 447  move r0,x:>$f
    0x050c08,              // 449  bra $451
    0xf0da00,              // 44a  move x:(r2)+,x0 y:(r6)+,y0
    0xf0dad0,              // 44b  mpy y0,x0,a x:(r2)+,x0 y:(r6)+,y0
    0x66f0d2, 0x00000f,    // 44c  mac y0,x0,a x:>$f,r6
    0x0c1d20,              // 44e  asl #16,a,a
    0x390000,              // 44f  move #<$0,n1
    0x506600,              // 450  move a0,x:(r6)
    0x717013, 0x000004,    // 451  clr a n1,x:>$4
    0x050c46,              // 453  bra $479

    0x44f400, 0x00000f,    // 454  move #>$f,x0
    0x2000a0,              // 456  mpy x1,x0,a
    0x200040,              // 457  add x0,a
    0x0c1d36,              // 458  asl #27,a,a
    0x0c1c10,              // 459  asr #8,a,a
    0x050c1f,              // 45a  bra $479

    0x56f400, 0x040000,    // 45b  move #>$40000,a
    0x050c1b,              // 45d  bra $478

    0x56f400, 0x020000,    // 45e  move #>$20000,a
    0x050c18,              // 460  bra $478

    0x56f400, 0x010000,    // 461  move #>$10000,a
    0x050c15,              // 463  bra $478

    0x56f400, 0x008000,    // 464  move #>$8000,a
    0x050c12,              // 466  bra $478

    0x56f400, 0x004000,    // 467  move #>$4000,a
    0x050c0f,              // 469  bra $478

    0x56f400, 0x002000,    // 46a  move #>$2000,a
    0x050c0c,              // 46c  bra $478

    0x56f400, 0x001000,    // 46d  move #>$1000,a
    0x050c09,              // 46f  bra $478

    0x56f400, 0x000800,    // 470  move #>$800,a
    0x050c06,              // 472  bra $478

    0x56f400, 0x000400,    // 473  move #>$400,a
    0x050c03,              // 475  bra $478

    0x56f400, 0x000100,    // 476  move #>$100,a
    0x200060,              // 478  add x1,a

    0x565800,              // 479  move a,x:(r0)+
    0x00000c,              // 47a  rts

    // 47b  a routine for each of 16 values
    0x0004c6, 0x0004b2, 0x0004a8, 0x0004bb, 0x00049e, 0x0004bb, 0x0004bb, 0x0004bb,
    0x0004bb, 0x0004bb, 0x0004bb, 0x0004bb, 0x0004bb, 0x0004bb, 0x0004bb, 0x0004bb,

    0x62f000, 0x000b55,    // 48b  move x:>$b55,r2
    0x05f022, 0x000b47,    // 48d  movec x:>$b47,m2
    0x56f000, 0x000b56,    // 48f  move x:>$b56,a
    0x45f000, 0x000b57,    // 491  move x:>$b57,x1
    0x46f400, 0x000010,    // 493  move #>$10,y0
    0x74f400, 0x00047b,    // 495  move #>$47b,n4
    0x06d810, 0x00002f,    // 497  dor n0,$4c7
    0x64dd00,              // 499  move x:(r5)+,r4
    0x07ec96,              // 49a  movem p:(r4+n4),r6
    0x0b74c7, 0x000cfa,    // 49b  move y:(r4+$cfa),y1
    0x0ae680,              // 49d  jmp (r6)

    0x57f000, 0x000004,    // 49e  move x:>$4,b
    0x01418c,              // 4a0  sub #<$1,b
    0x557000, 0x000004,    // 4a1  move b1,x:>$4
    0x052443,              // 4a3  bne $4c6
    0x390200,              // 4a4  move #<$2,n1
    0x717000, 0x000004,    // 4a5  move n1,x:>$4
    0x050c14,              // 4a7  bra $4bb

    0x57f000, 0x000003,    // 4a8  move x:>$3,b
    0x01418c,              // 4aa  sub #<$1,b
    0x557000, 0x000003,    // 4ab  move b1,x:>$3
    0x052419,              // 4ad  bne $4c6
    0x390300,              // 4ae  move #<$3,n1
    0x717000, 0x000003,    // 4af  move n1,x:>$3
    0x050c0a,              // 4b1  bra $4bb

    0x57f000, 0x000002,    // 4b2  move x:>$2,b
    0x01418c,              // 4b4  sub #<$1,b
    0x557000, 0x000002,    // 4b5  move b1,x:>$2
    0x05240f,              // 4b7  bne $4c6
    0x390300,              // 4b8  move #<$3,n1
    0x717000, 0x000002,    // 4b9  move n1,x:>$2

    0x200069,              // 4bb  tfr x1,b
    0x50e07c,              // 4bc  sub y1,b x:(r0),a0
    0x057407,              // 4bd  bgt $4c4
    0x21e478,              // 4be  add y1,b b,x0
    0x0c1e46,              // 4bf  asl b1,a,a
    0x0c1e90,              // 4c0  lsl #8,a
    0x21e449,              // 4c1  tfr x0,b b,x0
    0x545a58,              // 4c2  add y0,b a1,x:(r2)+
    0x0c1e68,              // 4c3  asr x0,a,a
    0x0c1e4e,              // 4c4  asl y1,a,a
    0x21a500,              // 4c5  move b1,x1

    0x205800,              // 4c6  move (r0)+
    0x547000, 0x000b56,    // 4c7  move a1,x:>$b56
    0x457000, 0x000b57,    // 4c9  move x1,x:>$b57
    0x627000, 0x000b55,    // 4cb  move r2,x:>$b55
    0x05f422, 0x00ffff,    // 4cd  movec #>$ffff,m2
    0x00000c,              // 4cf  rts

    0x05f420, 0xffffff,    // 4d0  movec #>$ffffff,m0
    0x0461a0,              // 4d2  movec m0,m1
    0x0462a0,              // 4d3  movec m0,m2
    0x0464a0,              // 4d4  movec m0,m4
    0x0465a0,              // 4d5  movec m0,m5
    0x0466a0,              // 4d6  movec m0,m6
    0x00f3b8,              // 4d7  andi #$f3,mr
    0x44f400, 0x000000,    // 4d8  move #>$0,x0
    0x20004d,              // 4da  cmp x0,b
    0x05a40c,              // 4db  beq $4e7
    0x44f400, 0x000010,    // 4dc  move #>$10,x0
    0x20004d,              // 4de  cmp x0,b
    0x0d104a, 0x00000f,    // 4df  beq >$4ee
    0x300000,              // 4e1  move #<$0,r0
    0x56f400, 0x000000,    // 4e2  move #>$0,a
    0x57f400, 0xffffff,    // 4e4  move #>$ffffff,b
    0x00000c,              // 4e6  rts
    0x200013,              // 4e7  clr a
    0x300000,              // 4e8  move #<$0,r0
    0x56f400, 0x000000,    // 4e9  move #>$0,a
    0x57f400, 0x000608,    // 4eb  move #>$608,b
    0x00000c,              // 4ed  rts
    0x56f000, 0x000b96,    // 4ee  move x:>$b96,a
    0x200003,              // 4f0  tst a
    0x057458,              // 4f1  bgt $529
    0x607000, 0x000b45,    // 4f2  move r0,x:>$b45
    0x607000, 0x000b55,    // 4f4  move r0,x:>$b55
    0x45f400, 0x0007b0,    // 4f6  move #>$7b0,x1
    0x457000, 0x000b72,    // 4f8  move x1,x:>$b72
    0x56f000, 0x000b40,    // 4fa  move x:>$b40,a
    0x240003,              // 4fc  tst a #<$0,x0
    0x052409,              // 4fd  bne $506
    0x447000, 0x000b56,    // 4fe  move x0,x:>$b56
    0x447000, 0x000b57,    // 500  move x0,x:>$b57
    0x447000, 0x000b9d,    // 502  move x0,x:>$b9d
    0x0d1080, 0x00008c,    // 504  bsr >$590
    0x0d1080, 0x000129,    // 506  bsr >$62f
    0x0d1080, 0x00019e,    // 508  bsr >$6a6
    0x0d1080, 0x000366,    // 50a  bsr >$870
    0x56f000, 0x000b40,    // 50c  move x:>$b40,a
    0x014585,              // 50e  cmp #<$5,a
    0x052403,              // 50f  bne $512
    0x0d1080, 0x000393,    // 510  bsr >$8a3
    0x56f000, 0x000b55,    // 512  move x:>$b55,a
    0x44f000, 0x000b45,    // 514  move x:>$b45,x0
    0x200044,              // 516  sub x0,a
    0x547000, 0x000b58,    // 517  move a1,x:>$b58
    0x0d1080, 0x0003d0,    // 519  bsr >$8e9
    0x56f000, 0x000b40,    // 51b  move x:>$b40,a
    0x014585,              // 51d  cmp #<$5,a
    0x05a40b,              // 51e  beq $529
    0x44f000, 0x000b58,    // 51f  move x:>$b58,x0
    0x45f400, 0x000010,    // 521  move #>$10,x1
    0x44f0a0, 0x000b9d,    // 523  mpy x1,x0,a x:>$b9d,x0
    0x0c1d2e,              // 525  asl #23,a,a
    0x200040,              // 526  add x0,a
    0x567000, 0x000b9d,    // 527  move a,x:>$b9d
    0x0d1080, 0x000008,    // 529  bsr >$531
    0x00000c,              // 52b  rts

    // 52c  nothing in this program leads here
    0x44f400, 0x000100,    // 52c  move #>$100,x0
    0x447000, 0x000010,    // 52e  move x0,x:>$10
    0x00000c,              // 530  rts

    0x56f000, 0x000b96,    // 531  move x:>$b96,a
    0x200003,              // 533  tst a
    0x05f407,              // 534  ble $53b
    0x44f013, 0x000b45,    // 535  clr a x:>$b45,x0
    0x447000, 0x000b55,    // 537  move x0,x:>$b55
    0x547000, 0x000b9a,    // 539  move a1,x:>$b9a
    0x60f400, 0x000011,    // 53b  move #>$11,r0
    0x44f400, 0x00000d,    // 53d  move #>$d,x0
    0x445800,              // 53f  move x0,x:(r0)+
    0x56f000, 0x000b55,    // 540  move x:>$b55,a
    0x44f000, 0x000b45,    // 542  move x:>$b45,x0
    0x200044,              // 544  sub x0,a
    0x545800,              // 545  move a1,x:(r0)+
    0x44f000, 0x000b55,    // 546  move x:>$b55,x0
    0x445800,              // 548  move x0,x:(r0)+
    0x240000,              // 549  move #<$0,x0
    0x445800,              // 54a  move x0,x:(r0)+
    0x445800,              // 54b  move x0,x:(r0)+
    0x445800,              // 54c  move x0,x:(r0)+
    0x445800,              // 54d  move x0,x:(r0)+
    0x44f413, 0x000009,    // 54e  clr a #>$9,x0
    0x447000, 0x00001e,    // 550  move x0,x:>$1e
    0x44f000, 0x00001e,    // 552  move x:>$1e,x0
    0x0c1940, 0x004018,    // 554  insert #>$4018,x0,a
    0x545800,              // 556  move a1,x:(r0)+
    0x240000,              // 557  move #<$0,x0
    0x445800,              // 558  move x0,x:(r0)+
    0x20001b,              // 559  clr b
    0x200013,              // 55a  clr a
    0x0c1edf,              // 55b  lsr #15,b
    0x21a400,              // 55c  move b1,x0
    0x0c1940, 0x008020,    // 55d  insert #>$8020,x0,a
    0x20001b,              // 55f  clr b
    0x0c1edf,              // 560  lsr #15,b
    0x21a400,              // 561  move b1,x0
    0x0c1940, 0x008018,    // 562  insert #>$8018,x0,a
    0x545800,              // 564  move a1,x:(r0)+
    0x57f013, 0x000b7d,    // 565  clr a x:>$b7d,b
    0x45f40b, 0x000080,    // 567  tst b #>$80,x1
    0x052407,              // 569  bne $570
    0x20001b,              // 56a  clr b
    0x0c1ca1,              // 56b  asr #16,b,b
    0x200068,              // 56c  add x1,b
    0x21a400,              // 56d  move b1,x0
    0x0c1940, 0x008020,    // 56e  insert #>$8020,x0,a
    0x20001b,              // 570  clr b
    0x0c1ca1,              // 571  asr #16,b,b
    0x200068,              // 572  add x1,b
    0x21a400,              // 573  move b1,x0
    0x0c1940, 0x008018,    // 574  insert #>$8018,x0,a
    0x545800,              // 576  move a1,x:(r0)+
    0x57f013, 0x000b7d,    // 577  clr a x:>$b7d,b
    0x20000b,              // 579  tst b
    0x052407,              // 57a  bne $581
    0x20001b,              // 57b  clr b
    0x0c1ca1,              // 57c  asr #16,b,b
    0x200068,              // 57d  add x1,b
    0x21a400,              // 57e  move b1,x0
    0x0c1940, 0x008020,    // 57f  insert #>$8020,x0,a
    0x0c1ca1,              // 581  asr #16,b,b
    0x200068,              // 582  add x1,b
    0x21a400,              // 583  move b1,x0
    0x0c1940, 0x008018,    // 584  insert #>$8018,x0,a
    0x545800,              // 586  move a1,x:(r0)+
    0x200013,              // 587  clr a
    0x545800,              // 588  move a1,x:(r0)+
    0x60f400, 0x000011,    // 589  move #>$11,r0
    0x56f000, 0x000b96,    // 58b  move x:>$b96,a
    0x57f400, 0x000608,    // 58d  move #>$608,b
    0x00000c,              // 58f  rts

    0x62f000, 0x000b45,    // 590  move x:>$b45,r2
    0x05f022, 0x000b47,    // 592  movec x:>$b47,m2
    0x57f400, 0x000010,    // 594  move #>$10,b
    0x250000,              // 596  move #<$0,x1
    0x44f400, 0x000b77,    // 597  move #>$b77,x0
    0x447000, 0x000000,    // 599  move x0,x:>$0
    0x44f400, 0x000000,    // 59b  move #>$0,x0
    0x447000, 0x000b54,    // 59d  move x0,x:>$b54
    0x61f400, 0x000000,    // 59f  move #>$0,r1
    0x381000,              // 5a1  move #<$10,n0
    0x0d0393,              // 5a2  jsr $393
    0x61f400, 0x000b54,    // 5a3  move #>$b54,r1
    0x381000,              // 5a5  move #<$10,n0
    0x0d0393,              // 5a6  jsr $393
    0x61f400, 0x000b7b,    // 5a7  move #>$b7b,r1
    0x380200,              // 5a9  move #<$2,n0
    0x0d0393,              // 5aa  jsr $393
    0x61f400, 0x000b7c,    // 5ab  move #>$b7c,r1
    0x380600,              // 5ad  move #<$6,n0
    0x0d0393,              // 5ae  jsr $393
    0x280400,              // 5af  move #<$4,a0
    0x507000, 0x00001e,    // 5b0  move a0,x:>$1e
    0x61f400, 0x00001e,    // 5b2  move #>$1e,r1
    0x380500,              // 5b4  move #<$5,n0
    0x0d0393,              // 5b5  jsr $393
    0x280000,              // 5b6  move #<$0,a0
    0x507000, 0x00001e,    // 5b7  move a0,x:>$1e
    0x61f400, 0x00001e,    // 5b9  move #>$1e,r1
    0x380300,              // 5bb  move #<$3,n0
    0x0d0393,              // 5bc  jsr $393
    0x61f400, 0x000b7d,    // 5bd  move #>$b7d,r1
    0x380300,              // 5bf  move #<$3,n0
    0x0d0393,              // 5c0  jsr $393
    0x56f000, 0x000b7d,    // 5c1  move x:>$b7d,a
    0x014185,              // 5c3  cmp #<$1,a
    0x05a40a,              // 5c4  beq $5ce
    0x014186,              // 5c5  and #<$1,a
    0x05a408,              // 5c6  beq $5ce
    0x280000,              // 5c7  move #<$0,a0
    0x507000, 0x00001e,    // 5c8  move a0,x:>$1e
    0x61f400, 0x00001e,    // 5ca  move #>$1e,r1
    0x380200,              // 5cc  move #<$2,n0
    0x0d0393,              // 5cd  jsr $393
    0x56f000, 0x000b7d,    // 5ce  move x:>$b7d,a
    0x014486,              // 5d0  and #<$4,a
    0x05a408,              // 5d1  beq $5d9
    0x280000,              // 5d2  move #<$0,a0
    0x507000, 0x00001e,    // 5d3  move a0,x:>$1e
    0x61f400, 0x00001e,    // 5d5  move #>$1e,r1
    0x380200,              // 5d7  move #<$2,n0
    0x0d0393,              // 5d8  jsr $393
    0x56f000, 0x000b7d,    // 5d9  move x:>$b7d,a
    0x014285,              // 5db  cmp #<$2,a
    0x052405,              // 5dc  bne $5e1
    0x61f400, 0x000b4e,    // 5dd  move #>$b4e,r1
    0x380200,              // 5df  move #<$2,n0
    0x0d0393,              // 5e0  jsr $393
    0x61f400, 0x000b7e,    // 5e1  move #>$b7e,r1
    0x380100,              // 5e3  move #<$1,n0
    0x0d0393,              // 5e4  jsr $393
    0x61f400, 0x000b49,    // 5e5  move #>$b49,r1
    0x380500,              // 5e7  move #<$5,n0
    0x0d0393,              // 5e8  jsr $393
    0x61f400, 0x000b4c,    // 5e9  move #>$b4c,r1
    0x380100,              // 5eb  move #<$1,n0
    0x0d0393,              // 5ec  jsr $393
    0x56f000, 0x000b4c,    // 5ed  move x:>$b4c,a
    0x200003,              // 5ef  tst a
    0x05a405,              // 5f0  beq $5f5
    0x61f400, 0x000b4d,    // 5f1  move #>$b4d,r1
    0x380800,              // 5f3  move #<$8,n0
    0x0d0393,              // 5f4  jsr $393
    0x280000,              // 5f5  move #<$0,a0
    0x507000, 0x00001e,    // 5f6  move a0,x:>$1e
    0x61f400, 0x00001e,    // 5f8  move #>$1e,r1
    0x380100,              // 5fa  move #<$1,n0
    0x0d0393,              // 5fb  jsr $393
    0x280000,              // 5fc  move #<$0,a0
    0x507000, 0x00001e,    // 5fd  move a0,x:>$1e
    0x61f400, 0x00001e,    // 5ff  move #>$1e,r1
    0x380100,              // 601  move #<$1,n0
    0x0d0393,              // 602  jsr $393
    0x280000,              // 603  move #<$0,a0
    0x507000, 0x00001e,    // 604  move a0,x:>$1e
    0x61f400, 0x00001e,    // 606  move #>$1e,r1
    0x380100,              // 608  move #<$1,n0
    0x0d0393,              // 609  jsr $393
    0x280100,              // 60a  move #<$1,a0
    0x507000, 0x00001e,    // 60b  move a0,x:>$1e
    0x61f400, 0x00001e,    // 60d  move #>$1e,r1
    0x380100,              // 60f  move #<$1,n0
    0x0d0393,              // 610  jsr $393
    0x200013,              // 611  clr a
    0x567000, 0x00001e,    // 612  move a,x:>$1e
    0x61f400, 0x00001e,    // 614  move #>$1e,r1
    0x380100,              // 616  move #<$1,n0
    0x0d0393,              // 617  jsr $393
    0x200013,              // 618  clr a
    0x567000, 0x00001e,    // 619  move a,x:>$1e
    0x61f400, 0x00001e,    // 61b  move #>$1e,r1
    0x380100,              // 61d  move #<$1,n0
    0x0d0393,              // 61e  jsr $393
    0x200013,              // 61f  clr a
    0x507000, 0x00001e,    // 620  move a0,x:>$1e
    0x61f400, 0x00001e,    // 622  move #>$1e,r1
    0x380100,              // 624  move #<$1,n0
    0x0d0393,              // 625  jsr $393
    0x457000, 0x000b56,    // 626  move x1,x:>$b56
    0x577000, 0x000b57,    // 628  move b,x:>$b57
    0x627000, 0x000b55,    // 62a  move r2,x:>$b55
    0x05f422, 0x00ffff,    // 62c  movec #>$ffff,m2
    0x00000c,              // 62e  rts

    0x200013,              // 62f  clr a
    0x567000, 0x000002,    // 630  move a,x:>$2
    0x567000, 0x000003,    // 632  move a,x:>$3
    0x567000, 0x000004,    // 634  move a,x:>$4
    0x360000,              // 636  move #<$0,r6
    0x44f000, 0x000b97,    // 637  move x:>$b97,x0
    0x06c410, 0x00001d,    // 639  dor x0,$657
    0x56f400, 0x000ba5,    // 63b  move #>$ba5,a
    0x22c400,              // 63d  move r6,x0
    0x200040,              // 63e  add x0,a
    0x219000,              // 63f  move a1,r0
    0x70e000,              // 640  move x:(r0),n0
    0x22c400,              // 641  move r6,x0
    0x46f400, 0x0000b5,    // 642  move #>$b5,y0
    0x44f4d0, 0x000100,    // 644  mpy y0,x0,a #>$100,x0
    0x0c1d2e,              // 646  asl #23,a,a
    0x200040,              // 647  add x0,a
    0x219000,              // 648  move a1,r0
    0x22c400,              // 649  move r6,x0
    0x46f400, 0x0000b5,    // 64a  move #>$b5,y0
    0x44f0d0, 0x000b72,    // 64c  mpy y0,x0,a x:>$b72,x0
    0x0c1d2e,              // 64e  asl #23,a,a
    0x200040,              // 64f  add x0,a
    0x219500,              // 650  move a1,r5
    0x667000, 0x000b41,    // 651  move r6,x:>$b41
    0x0d03f1,              // 653  jsr $3f1
    0x66f000, 0x000b41,    // 654  move x:>$b41,r6
    0x205e00,              // 656  move (r6)+
    0x56f000, 0x000b7e,    // 657  move x:>$b7e,a
    0x200003,              // 659  tst a
    0x05a407,              // 65a  beq $661
    0x380700,              // 65b  move #<$7,n0
    0x60f400, 0x000489,    // 65c  move #>$489,r0
    0x65f400, 0x000b39,    // 65e  move #>$b39,r5
    0x0d03f1,              // 660  jsr $3f1
    0x57f000, 0x000002,    // 661  move x:>$2,b
    0x20000b,              // 663  tst b
    0x05a414,              // 664  beq $678
    0x62f400, 0x000005,    // 665  move #>$5,r2
    0x66f400, 0x000d0a,    // 667  move #>$d0a,r6
    0x224e00,              // 669  move r2,a
    0x44f410, 0x000001,    // 66a  add b,a #>$1,x0
    0x01438c,              // 66c  sub #<$3,b
    0x21d03e,              // 66d  neg b a,r0
    0x06cd10, 0x000002,    // 66e  dor b1,$671
    0x445800,              // 670  move x0,x:(r0)+
    0xf0da00,              // 671  move x:(r2)+,x0 y:(r6)+,y0
    0xf0dad0,              // 672  mpy y0,x0,a x:(r2)+,x0 y:(r6)+,y0
    0xf0dad2,              // 673  mac y0,x0,a x:(r2)+,x0 y:(r6)+,y0
    0x66f0d2, 0x00000d,    // 674  mac y0,x0,a x:>$d,r6
    0x0c1d24,              // 676  asl #18,a,a
    0x506600,              // 677  move a0,x:(r6)
    0x57f000, 0x000003,    // 678  move x:>$3,b
    0x20000b,              // 67a  tst b
    0x05a414,              // 67b  beq $68f
    0x62f400, 0x000008,    // 67c  move #>$8,r2
    0x66f400, 0x000d0d,    // 67e  move #>$d0d,r6
    0x224e00,              // 680  move r2,a
    0x44f410, 0x000002,    // 681  add b,a #>$2,x0
    0x01438c,              // 683  sub #<$3,b
    0x21d03e,              // 684  neg b a,r0
    0x06cd10, 0x000002,    // 685  dor b1,$688
    0x445800,              // 687  move x0,x:(r0)+
    0xf0da00,              // 688  move x:(r2)+,x0 y:(r6)+,y0
    0xf0dad0,              // 689  mpy y0,x0,a x:(r2)+,x0 y:(r6)+,y0
    0xf0dad2,              // 68a  mac y0,x0,a x:(r2)+,x0 y:(r6)+,y0
    0x66f0d2, 0x00000e,    // 68b  mac y0,x0,a x:>$e,r6
    0x0c1d20,              // 68d  asl #16,a,a
    0x506600,              // 68e  move a0,x:(r6)
    0x57f000, 0x000004,    // 68f  move x:>$4,b
    0x20000b,              // 691  tst b
    0x05a413,              // 692  beq $6a5
    0x62f400, 0x00000b,    // 693  move #>$b,r2
    0x66f400, 0x000d10,    // 695  move #>$d10,r6
    0x224e00,              // 697  move r2,a
    0x44f410, 0x000005,    // 698  add b,a #>$5,x0
    0x01428c,              // 69a  sub #<$2,b
    0x21d03e,              // 69b  neg b a,r0
    0x06cd10, 0x000002,    // 69c  dor b1,$69f
    0x445800,              // 69e  move x0,x:(r0)+
    0xf0da00,              // 69f  move x:(r2)+,x0 y:(r6)+,y0
    0xf0dad0,              // 6a0  mpy y0,x0,a x:(r2)+,x0 y:(r6)+,y0
    0x66f0d2, 0x00000f,    // 6a1  mac y0,x0,a x:>$f,r6
    0x0c1d20,              // 6a3  asl #16,a,a
    0x506600,              // 6a4  move a0,x:(r6)
    0x00000c,              // 6a5  rts

    0x62f000, 0x000b55,    // 6a6  move x:>$b55,r2
    0x05f022, 0x000b47,    // 6a8  movec x:>$b47,m2
    0x57f000, 0x000b57,    // 6aa  move x:>$b57,b
    0x45f000, 0x000b56,    // 6ac  move x:>$b56,x1
    0x61f400, 0x000b7f,    // 6ae  move #>$b7f,r1
    0x71f000, 0x000b97,    // 6b0  move x:>$b97,n1
    0x380100,              // 6b2  move #<$1,n0
    0x0d036f,              // 6b3  jsr $36f
    0x61f400, 0x000b84,    // 6b4  move #>$b84,r1
    0x71f000, 0x000b97,    // 6b6  move x:>$b97,n1
    0x380100,              // 6b8  move #<$1,n0
    0x0d036f,              // 6b9  jsr $36f
    0x61f400, 0x000b4a,    // 6ba  move #>$b4a,r1
    0x380100,              // 6bc  move #<$1,n0
    0x0d0393,              // 6bd  jsr $393
    0x56f000, 0x000b4a,    // 6be  move x:>$b4a,a
    0x200003,              // 6c0  tst a
    0x05a405,              // 6c1  beq $6c6
    0x61f400, 0x000b4b,    // 6c2  move #>$b4b,r1
    0x380800,              // 6c4  move #<$8,n0
    0x0d0393,              // 6c5  jsr $393
    0x200013,              // 6c6  clr a
    0x567000, 0x00001e,    // 6c7  move a,x:>$1e
    0x61f400, 0x000b89,    // 6c9  move #>$b89,r1
    0x380100,              // 6cb  move #<$1,n0
    0x0d0393,              // 6cc  jsr $393
    0x56f900,              // 6cd  move x:-(r1),a
    0x200003,              // 6ce  tst a
    0x05a405,              // 6cf  beq $6d4
    0x61f400, 0x00001e,    // 6d0  move #>$1e,r1
    0x380100,              // 6d2  move #<$1,n0
    0x0d0393,              // 6d3  jsr $393
    0x56f000, 0x000b7d,    // 6d4  move x:>$b7d,a
    0x0140c5, 0x000002,    // 6d6  cmp #>$2,a
    0x052412,              // 6d8  bne $6ea
    0x44f400, 0x000010,    // 6d9  move #>$10,x0
    0x447000, 0x00001e,    // 6db  move x0,x:>$1e
    0x56f000, 0x000b40,    // 6dd  move x:>$b40,a
    0x200003,              // 6df  tst a
    0x052406,              // 6e0  bne $6e6
    0x61f400, 0x00001e,    // 6e1  move #>$1e,r1
    0x380500,              // 6e3  move #<$5,n0
    0x0d0393,              // 6e4  jsr $393
    0x050c05,              // 6e5  bra $6ea
    0x61f400, 0x00001e,    // 6e6  move #>$1e,r1
    0x380100,              // 6e8  move #<$1,n0
    0x0d0393,              // 6e9  jsr $393
    0x61f400, 0x000b8a,    // 6ea  move #>$b8a,r1
    0x71f000, 0x000b97,    // 6ec  move x:>$b97,n1
    0x380200,              // 6ee  move #<$2,n0
    0x0d036f,              // 6ef  jsr $36f
    0x56f000, 0x000b7e,    // 6f0  move x:>$b7e,a
    0x200003,              // 6f2  tst a
    0x05a405,              // 6f3  beq $6f8
    0x61f400, 0x000b8f,    // 6f4  move #>$b8f,r1
    0x380100,              // 6f6  move #<$1,n0
    0x0d0393,              // 6f7  jsr $393
    0x360000,              // 6f8  move #<$0,r6
    0x44f000, 0x000b97,    // 6f9  move x:>$b97,x0
    0x06c410, 0x000011,    // 6fb  dor x0,$70d
    0x56f400, 0x000b8a,    // 6fd  move #>$b8a,a
    0x22c400,              // 6ff  move r6,x0
    0x200040,              // 700  add x0,a
    0x219100,              // 701  move a1,r1
    0x56e100,              // 702  move x:(r1),a
    0x200003,              // 703  tst a
    0x05a408,              // 704  beq $70c
    0x56f400, 0x000ba0,    // 705  move #>$ba0,a
    0x22c400,              // 707  move r6,x0
    0x200040,              // 708  add x0,a
    0x219100,              // 709  move a1,r1
    0x380600,              // 70a  move #<$6,n0
    0x0d0393,              // 70b  jsr $393
    0x205e00,              // 70c  move (r6)+
    0x360000,              // 70d  move #<$0,r6
    0x44f000, 0x000b97,    // 70e  move x:>$b97,x0
    0x06c410, 0x000023,    // 710  dor x0,$734
    0x56f400, 0x000b8a,    // 712  move #>$b8a,a
    0x22c400,              // 714  move r6,x0
    0x200040,              // 715  add x0,a
    0x219100,              // 716  move a1,r1
    0x56e100,              // 717  move x:(r1),a
    0x200003,              // 718  tst a
    0x05a41a,              // 719  beq $733
    0x22c400,              // 71a  move r6,x0
    0x46f400, 0x00001f,    // 71b  move #>$1f,y0
    0x44f4d0, 0x000000,    // 71d  mpy y0,x0,a #>$0,x0
    0x0c1d2e,              // 71f  asl #23,a,a
    0x200040,              // 720  add x0,a
    0x219100,              // 721  move a1,r1
    0x380400,              // 722  move #<$4,n0
    0x0d03a3,              // 723  jsr $3a3
    0x56f400, 0x000b91,    // 724  move #>$b91,a
    0x22c400,              // 726  move r6,x0
    0x200040,              // 727  add x0,a
    0x219000,              // 728  move a1,r0
    0x71e000,              // 729  move x:(r0),n1
    0x380700,              // 72a  move #<$7,n0
    0x0d0381,              // 72b  jsr $381
    0x56f400, 0x000b61,    // 72c  move #>$b61,a
    0x22c400,              // 72e  move r6,x0
    0x200040,              // 72f  add x0,a
    0x219100,              // 730  move a1,r1
    0x380200,              // 731  move #<$2,n0
    0x0d0393,              // 732  jsr $393
    0x205e00,              // 733  move (r6)+
    0x56f000, 0x000b7e,    // 734  move x:>$b7e,a
    0x200003,              // 736  tst a
    0x05a40c,              // 737  beq $743
    0x56f000, 0x000b8f,    // 738  move x:>$b8f,a
    0x200003,              // 73a  tst a
    0x05a408,              // 73b  beq $743
    0x61f400, 0x00009b,    // 73c  move #>$9b,r1
    0x380400,              // 73e  move #<$4,n0
    0x0d03a3,              // 73f  jsr $3a3
    0x390200,              // 740  move #<$2,n1
    0x380700,              // 741  move #<$7,n0
    0x0d0381,              // 742  jsr $381
    0x61f400, 0x000b90,    // 743  move #>$b90,r1
    0x380100,              // 745  move #<$1,n0
    0x0d0393,              // 746  jsr $393
    0x56f900,              // 747  move x:-(r1),a
    0x200003,              // 748  tst a
    0x05a449,              // 749  beq $772
    0x56f400, 0x000002,    // 74a  move #>$2,a
    0x567000, 0x00001e,    // 74c  move a,x:>$1e
    0x61f400, 0x00001e,    // 74e  move #>$1e,r1
    0x380200,              // 750  move #<$2,n0
    0x0d0393,              // 751  jsr $393
    0x56f400, 0x000001,    // 752  move #>$1,a
    0x567000, 0x00001e,    // 754  move a,x:>$1e
    0x61f400, 0x00001e,    // 756  move #>$1e,r1
    0x380200,              // 758  move #<$2,n0
    0x0d0393,              // 759  jsr $393
    0x56f400, 0x000001,    // 75a  move #>$1,a
    0x567000, 0x00001e,    // 75c  move a,x:>$1e
    0x61f400, 0x00001e,    // 75e  move #>$1e,r1
    0x380200,              // 760  move #<$2,n0
    0x0d0393,              // 761  jsr $393
    0x56f400, 0x000002,    // 762  move #>$2,a
    0x567000, 0x00001e,    // 764  move a,x:>$1e
    0x61f400, 0x00001e,    // 766  move #>$1e,r1
    0x380200,              // 768  move #<$2,n0
    0x0d0393,              // 769  jsr $393
    0x56f400, 0x000007,    // 76a  move #>$7,a
    0x567000, 0x00001e,    // 76c  move a,x:>$1e
    0x61f400, 0x00001e,    // 76e  move #>$1e,r1
    0x380300,              // 770  move #<$3,n0
    0x0d0393,              // 771  jsr $393
    0x61f400, 0x000b6f,    // 772  move #>$b6f,r1
    0x380100,              // 774  move #<$1,n0
    0x0d0393,              // 775  jsr $393
    0x56f900,              // 776  move x:-(r1),a
    0x200003,              // 777  tst a
    0x05a44a,              // 778  beq $7a2
    0x61f400, 0x000b73,    // 779  move #>$b73,r1
    0x380600,              // 77b  move #<$6,n0
    0x0d0393,              // 77c  jsr $393
    0x360000,              // 77d  move #<$0,r6
    0x44f000, 0x000b97,    // 77e  move x:>$b97,x0
    0x06c410, 0x000011,    // 780  dor x0,$792
    0x56f400, 0x000b74,    // 782  move #>$b74,a
    0x22c400,              // 784  move r6,x0
    0x200040,              // 785  add x0,a
    0x219100,              // 786  move a1,r1
    0x380400,              // 787  move #<$4,n0
    0x0d0393,              // 788  jsr $393
    0x56f400, 0x000004,    // 789  move #>$4,a
    0x567000, 0x00001e,    // 78b  move a,x:>$1e
    0x61f400, 0x00001e,    // 78d  move #>$1e,r1
    0x380300,              // 78f  move #<$3,n0
    0x0d0393,              // 790  jsr $393
    0x205e00,              // 791  move (r6)+
    0x56f000, 0x000b7e,    // 792  move x:>$b7e,a
    0x200003,              // 794  tst a
    0x05a40d,              // 795  beq $7a2
    0x61f400, 0x000b79,    // 796  move #>$b79,r1
    0x380400,              // 798  move #<$4,n0
    0x0d0393,              // 799  jsr $393
    0x56f400, 0x000004,    // 79a  move #>$4,a
    0x567000, 0x00001e,    // 79c  move a,x:>$1e
    0x61f400, 0x00001e,    // 79e  move #>$1e,r1
    0x380300,              // 7a0  move #<$3,n0
    0x0d0393,              // 7a1  jsr $393
    0x61f413, 0x00001e,    // 7a2  clr a #>$1e,r1
    0x566100,              // 7a4  move a,x:(r1)
    0x380100,              // 7a5  move #<$1,n0
    0x0d0393,              // 7a6  jsr $393
    0x050c01,              // 7a7  bra $7a8
    0x56f000, 0x000b40,    // 7a8  move x:>$b40,a
    0x014385,              // 7aa  cmp #<$3,a
    0x052455,              // 7ab  bne $7e0
    0x224e00,              // 7ac  move r2,a
    0x44f000, 0x000b45,    // 7ad  move x:>$b45,x0
    0x46f444, 0x000010,    // 7af  sub x0,a #>$10,y0
    0x21c700,              // 7b1  move a,y1
    0x21ee00,              // 7b2  move b,a
    0x44f436, 0x000010,    // 7b3  neg a #>$10,x0
    0x200040,              // 7b5  add x0,a
    0x21c400,              // 7b6  move a,x0
    0x47f0b0, 0x000b9d,    // 7b7  mpy y1,y0,a x:>$b9d,y1
    0x0c1d2e,              // 7b9  asl #23,a,a
    0x200040,              // 7ba  add x0,a
    0x44f070, 0x000b67,    // 7bb  add y1,a x:>$b67,x0
    0x21c741,              // 7bd  tfr x0,a a,y1
    0x0c1d06,              // 7be  asl #3,a,a
    0x18b000, 0x000b9e,    // 7bf  move x:>$b9e,a a,y0
    0x44f054, 0x000b7a,    // 7c1  sub y0,a x:>$b7a,x0
    0x200044,              // 7c3  sub x0,a
    0x200074,              // 7c4  sub y1,a
    0x200003,              // 7c5  tst a
    0x05f41a,              // 7c6  ble $7e0
    0x014780,              // 7c7  add #<$7,a
    0x44f000, 0x000b67,    // 7c8  move x:>$b67,x0
    0x0c1c06,              // 7ca  asr #3,a,a
    0x21c441,              // 7cb  tfr x0,a a,x0
    0x200040,              // 7cc  add x0,a
    0x567000, 0x000b67,    // 7cd  move a,x:>$b67
    0x0140c5, 0x0001ff,    // 7cf  cmp #>$1ff,a
    0x05f402,              // 7d1  ble $7d3
    0x00000c,              // 7d2  rts
    0x56f000, 0x000b71,    // 7d3  move x:>$b71,a
    0x21c441,              // 7d5  tfr x0,a a,x0
    0x0c1d06,              // 7d6  asl #3,a,a
    0x21c441,              // 7d7  tfr x0,a a,x0
    0x200040,              // 7d8  add x0,a
    0x567000, 0x000b71,    // 7d9  move a,x:>$b71
    0x60f400, 0x000b6c,    // 7db  move #>$b6c,r0
    0x56e000,              // 7dd  move x:(r0),a
    0x200044,              // 7de  sub x0,a
    0x566000,              // 7df  move a,x:(r0)
    0x61f400, 0x000b66,    // 7e0  move #>$b66,r1
    0x380100,              // 7e2  move #<$1,n0
    0x0d0393,              // 7e3  jsr $393
    0x56f900,              // 7e4  move x:-(r1),a
    0x200003,              // 7e5  tst a
    0x05a501,              // 7e6  beq $867
    0x61f400, 0x000b67,    // 7e7  move #>$b67,r1
    0x380900,              // 7e9  move #<$9,n0
    0x0d0393,              // 7ea  jsr $393
    0x56f000, 0x000b70,    // 7eb  move x:>$b70,a
    0x200003,              // 7ed  tst a
    0x05f49f,              // 7ee  ble $84d
    0x44f400, 0x000001,    // 7ef  move #>$1,x0
    0x447000, 0x000b5b,    // 7f1  move x0,x:>$b5b
    0x61f413, 0x00001e,    // 7f3  clr a #>$1e,r1
    0x566100,              // 7f5  move a,x:(r1)
    0x380100,              // 7f6  move #<$1,n0
    0x0d0393,              // 7f7  jsr $393
    0x240000,              // 7f8  move #<$0,x0
    0x447000, 0x00001e,    // 7f9  move x0,x:>$1e
    0x61f400, 0x00001e,    // 7fb  move #>$1e,r1
    0x380100,              // 7fd  move #<$1,n0
    0x0d0393,              // 7fe  jsr $393
    0x56f000, 0x000b5b,    // 7ff  move x:>$b5b,a
    0x014180,              // 801  add #<$1,a
    0x567000, 0x000b5b,    // 802  move a,x:>$b5b
    0x56f000, 0x000b40,    // 804  move x:>$b40,a
    0x014385,              // 806  cmp #<$3,a
    0x052441,              // 807  bne $828
    0x240000,              // 808  move #<$0,x0
    0x447000, 0x00001e,    // 809  move x0,x:>$1e
    0x21ee00,              // 80b  move b,a
    0x015085,              // 80c  cmp #<$10,a
    0x05a40b,              // 80d  beq $818
    0x44f000, 0x000b5b,    // 80e  move x:>$b5b,x0
    0x200040,              // 810  add x0,a
    0x21e400,              // 811  move b,x0
    0x567000, 0x000b5b,    // 812  move a,x:>$b5b
    0x61f400, 0x00001e,    // 814  move #>$1e,r1
    0x209800,              // 816  move x0,n0
    0x0d0393,              // 817  jsr $393
    0x224e00,              // 818  move r2,a
    0x567000, 0x000b59,    // 819  move a,x:>$b59
    0x61f400, 0x00001e,    // 81b  move #>$1e,r1
    0x381000,              // 81d  move #<$10,n0
    0x0d0393,              // 81e  jsr $393
    0x61f400, 0x00001e,    // 81f  move #>$1e,r1
    0x381000,              // 821  move #<$10,n0
    0x0d0393,              // 822  jsr $393
    0x56f000, 0x000b5b,    // 823  move x:>$b5b,a
    0x016080,              // 825  add #<$20,a
    0x567000, 0x000b5b,    // 826  move a,x:>$b5b
    0x240000,              // 828  move #<$0,x0
    0x447000, 0x00001e,    // 829  move x0,x:>$1e
    0x56f000, 0x000b70,    // 82b  move x:>$b70,a
    0x0c1d06,              // 82d  asl #3,a,a
    0x44f000, 0x000b5b,    // 82e  move x:>$b5b,x0
    0x200044,              // 830  sub x0,a
    0x0c1c06,              // 831  asr #3,a,a
    0x06cc10, 0x00000a,    // 832  dor a1,$83d
    0x61f400, 0x00001e,    // 834  move #>$1e,r1
    0x380800,              // 836  move #<$8,n0
    0x0d0393,              // 837  jsr $393
    0x56f000, 0x000b5b,    // 838  move x:>$b5b,a
    0x014880,              // 83a  add #<$8,a
    0x567000, 0x000b5b,    // 83b  move a,x:>$b5b
    0x56f000, 0x000b70,    // 83d  move x:>$b70,a
    0x0c1d06,              // 83f  asl #3,a,a
    0x44f000, 0x000b5b,    // 840  move x:>$b5b,x0
    0x200044,              // 842  sub x0,a
    0x61f400, 0x00001e,    // 843  move #>$1e,r1
    0x219800,              // 845  move a1,n0
    0x0d0393,              // 846  jsr $393
    0x56f000, 0x000b67,    // 847  move x:>$b67,a
    0x44f000, 0x000b70,    // 849  move x:>$b70,x0
    0x200044,              // 84b  sub x0,a
    0x050c0f,              // 84c  bra $85b
    0x56f000, 0x000b67,    // 84d  move x:>$b67,a
    0x2e0003,              // 84f  tst a #<$0,a
    0x05f40b,              // 850  ble $85b
    0x240000,              // 851  move #<$0,x0
    0x447000, 0x00001e,    // 852  move x0,x:>$1e
    0x61f400, 0x00001e,    // 854  move #>$1e,r1
    0x380800,              // 856  move #<$8,n0
    0x0d0393,              // 857  jsr $393
    0x56f000, 0x000b67,    // 858  move x:>$b67,a
    0x014184,              // 85a  sub #<$1,a
    0x200003,              // 85b  tst a
    0x05a40b,              // 85c  beq $867
    0x06cc10, 0x000009,    // 85d  dor a1,$867
    0x200013,              // 85f  clr a
    0x567000, 0x000010,    // 860  move a,x:>$10
    0x61f400, 0x000010,    // 862  move #>$10,r1
    0x380800,              // 864  move #<$8,n0
    0x0d0361,              // 865  jsr $361
    0x000000,              // 866  nop
    0x457000, 0x000b56,    // 867  move x1,x:>$b56
    0x577000, 0x000b57,    // 869  move b,x:>$b57
    0x627000, 0x000b55,    // 86b  move r2,x:>$b55
    0x05f422, 0x00ffff,    // 86d  movec #>$ffff,m2
    0x00000c,              // 86f  rts

    0x390100,              // 870  move #<$1,n1
    0x717000, 0x000002,    // 871  move n1,x:>$2
    0x717000, 0x000003,    // 873  move n1,x:>$3
    0x717000, 0x000004,    // 875  move n1,x:>$4
    0x360000,              // 877  move #<$0,r6
    0x44f000, 0x000b97,    // 878  move x:>$b97,x0
    0x06c410, 0x00001d,    // 87a  dor x0,$898
    0x56f400, 0x000ba5,    // 87c  move #>$ba5,a
    0x22c400,              // 87e  move r6,x0
    0x200040,              // 87f  add x0,a
    0x219000,              // 880  move a1,r0
    0x70e000,              // 881  move x:(r0),n0
    0x22c400,              // 882  move r6,x0
    0x46f400, 0x0000b5,    // 883  move #>$b5,y0
    0x44f4d0, 0x000100,    // 885  mpy y0,x0,a #>$100,x0
    0x0c1d2e,              // 887  asl #23,a,a
    0x200040,              // 888  add x0,a
    0x219000,              // 889  move a1,r0
    0x22c400,              // 88a  move r6,x0
    0x46f400, 0x0000b5,    // 88b  move #>$b5,y0
    0x44f0d0, 0x000b72,    // 88d  mpy y0,x0,a x:>$b72,x0
    0x0c1d2e,              // 88f  asl #23,a,a
    0x200040,              // 890  add x0,a
    0x219500,              // 891  move a1,r5
    0x667000, 0x000b41,    // 892  move r6,x:>$b41
    0x0d048b,              // 894  jsr $48b
    0x66f000, 0x000b41,    // 895  move x:>$b41,r6
    0x205e00,              // 897  move (r6)+
    0x56f000, 0x000b7e,    // 898  move x:>$b7e,a
    0x200003,              // 89a  tst a
    0x05a407,              // 89b  beq $8a2
    0x380700,              // 89c  move #<$7,n0
    0x60f400, 0x000489,    // 89d  move #>$489,r0
    0x65f400, 0x000b39,    // 89f  move #>$b39,r5
    0x0d048b,              // 8a1  jsr $48b
    0x00000c,              // 8a2  rts

    0x62f000, 0x000b55,    // 8a3  move x:>$b55,r2
    0x05f022, 0x000b47,    // 8a5  movec x:>$b47,m2
    0x57f000, 0x000b57,    // 8a7  move x:>$b57,b
    0x45f000, 0x000b56,    // 8a9  move x:>$b56,x1
    0x240000,              // 8ab  move #<$0,x0
    0x447000, 0x00001e,    // 8ac  move x0,x:>$1e
    0x56f000, 0x000b6e,    // 8ae  move x:>$b6e,a
    0x015085,              // 8b0  cmp #<$10,a
    0x059409,              // 8b1  blt $8ba
    0x015084,              // 8b2  sub #<$10,a
    0x547000, 0x000b6e,    // 8b3  move a1,x:>$b6e
    0x61f400, 0x00001e,    // 8b5  move #>$1e,r1
    0x381000,              // 8b7  move #<$10,n0
    0x0d0393,              // 8b8  jsr $393
    0x050fd5,              // 8b9  bra $8ae
    0x200003,              // 8ba  tst a
    0x05a405,              // 8bb  beq $8c0
    0x61f400, 0x00001e,    // 8bc  move #>$1e,r1
    0x219800,              // 8be  move a1,n0
    0x0d0393,              // 8bf  jsr $393
    0x200013,              // 8c0  clr a
    0x567000, 0x000001,    // 8c1  move a,x:>$1
    0x567000, 0x00001e,    // 8c3  move a,x:>$1e
    0x61f400, 0x00001e,    // 8c5  move #>$1e,r1
    0x380100,              // 8c7  move #<$1,n0
    0x0d0393,              // 8c8  jsr $393
    0x61f400, 0x000001,    // 8c9  move #>$1,r1
    0x380100,              // 8cb  move #<$1,n0
    0x0d0393,              // 8cc  jsr $393
    0x61f400, 0x00001e,    // 8cd  move #>$1e,r1
    0x381000,              // 8cf  move #<$10,n0
    0x0d0393,              // 8d0  jsr $393
    0x457000, 0x000b56,    // 8d1  move x1,x:>$b56
    0x577000, 0x000b57,    // 8d3  move b,x:>$b57
    0x627000, 0x000b55,    // 8d5  move r2,x:>$b55
    0x05f422, 0x00ffff,    // 8d7  movec #>$ffff,m2
    0x56f000, 0x000b55,    // 8d9  move x:>$b55,a
    0x44f000, 0x000b45,    // 8db  move x:>$b45,x0
    0x200044,              // 8dd  sub x0,a
    0x21c400,              // 8de  move a,x0
    0x45f400, 0x000010,    // 8df  move #>$10,x1
    0x2000a0,              // 8e1  mpy x1,x0,a
    0x0c1d2e,              // 8e2  asl #23,a,a
    0x44f000, 0x000b9d,    // 8e3  move x:>$b9d,x0
    0x200040,              // 8e5  add x0,a
    0x567000, 0x000b9d,    // 8e6  move a,x:>$b9d
    0x00000c,              // 8e8  rts

    0x56f000, 0x000b40,    // 8e9  move x:>$b40,a
    0x014085,              // 8eb  cmp #<$0,a
    0x052410,              // 8ec  bne $8fc
    0x60f000, 0x000b45,    // 8ed  move x:>$b45,r0
    0x205800,              // 8ef  move (r0)+
    0x05f020, 0x000b47,    // 8f0  movec x:>$b47,m0
    0x56f000, 0x000b58,    // 8f2  move x:>$b58,a
    0x014184,              // 8f4  sub #<$1,a
    0x21d81b,              // 8f5  clr b a,n0
    0x0d03b3,              // 8f6  jsr $3b3
    0x557000, 0x000b5a,    // 8f7  move b1,x:>$b5a
    0x05f420, 0x00ffff,    // 8f9  movec #>$ffff,m0
    0x050cda,              // 8fb  bra $975
    0x014185,              // 8fc  cmp #<$1,a
    0x05a403,              // 8fd  beq $900
    0x014285,              // 8fe  cmp #<$2,a
    0x05240f,              // 8ff  bne $90e
    0x60f000, 0x000b45,    // 900  move x:>$b45,r0
    0x05f020, 0x000b47,    // 902  movec x:>$b47,m0
    0x70f01b, 0x000b58,    // 904  clr b x:>$b58,n0
    0x55f000, 0x000b5a,    // 906  move x:>$b5a,b1
    0x0d03b3,              // 908  jsr $3b3
    0x557000, 0x000b5a,    // 909  move b1,x:>$b5a
    0x05f420, 0x00ffff,    // 90b  movec #>$ffff,m0
    0x050cc8,              // 90d  bra $975
    0x014385,              // 90e  cmp #<$3,a
    0x052482,              // 90f  bne $951
    0x56f000, 0x000b59,    // 910  move x:>$b59,a
    0x44f000, 0x000b45,    // 912  move x:>$b45,x0
    0x200044,              // 914  sub x0,a
    0x014180,              // 915  add #<$1,a
    0x21d800,              // 916  move a,n0
    0x209000,              // 917  move x0,r0
    0x05f020, 0x000b47,    // 918  movec x:>$b47,m0
    0x55f000, 0x000b5a,    // 91a  move x:>$b5a,b1
    0x0d03b3,              // 91c  jsr $3b3
    0x0c1e91,              // 91d  lsl #8,b
    0x61f000, 0x000b59,    // 91e  move x:>$b59,r1
    0x556100,              // 920  move b1,x:(r1)
    0x0c1c91,              // 921  asr #8,b,b
    0x44f000, 0x000b9d,    // 922  move x:>$b9d,x0
    0x250800,              // 924  move #<$8,x1
    0x2000a0,              // 925  mpy x1,x0,a
    0x44f000, 0x000b9b,    // 926  move x:>$b9b,x0
    0x21c441,              // 928  tfr x0,a a,x0
    0x200044,              // 929  sub x0,a
    0x230400,              // 92a  move n0,x0
    0x200044,              // 92b  sub x0,a
    0x209a00,              // 92c  move x0,n2
    0x21d800,              // 92d  move a,n0
    0x56f000, 0x000b59,    // 92e  move x:>$b59,a
    0x014180,              // 930  add #<$1,a
    0x21d000,              // 931  move a,r0
    0x0d03ca,              // 932  jsr $3ca
    0x56f000, 0x000b59,    // 933  move x:>$b59,a
    0x014180,              // 935  add #<$1,a
    0x21d000,              // 936  move a,r0
    0x0c1e91,              // 937  lsl #8,b
    0x556000,              // 938  move b1,x:(r0)
    0x0c1c91,              // 939  asr #8,b,b
    0x56f000, 0x000b55,    // 93a  move x:>$b55,a
    0x44f000, 0x000b45,    // 93c  move x:>$b45,x0
    0x200044,              // 93e  sub x0,a
    0x234400,              // 93f  move n2,x0
    0x200044,              // 940  sub x0,a
    0x230400,              // 941  move n0,x0
    0x200044,              // 942  sub x0,a
    0x21d800,              // 943  move a,n0
    0x56f000, 0x000b45,    // 944  move x:>$b45,a
    0x200040,              // 946  add x0,a
    0x234400,              // 947  move n2,x0
    0x200040,              // 948  add x0,a
    0x21d000,              // 949  move a,r0
    0x20001b,              // 94a  clr b
    0x0d03b3,              // 94b  jsr $3b3
    0x557000, 0x000b5a,    // 94c  move b1,x:>$b5a
    0x05f420, 0x00ffff,    // 94e  movec #>$ffff,m0
    0x050c45,              // 950  bra $975
    0x014485,              // 951  cmp #<$4,a
    0x05240f,              // 952  bne $961
    0x05f020, 0x000b47,    // 953  movec x:>$b47,m0
    0x60f000, 0x000b45,    // 955  move x:>$b45,r0
    0x70f000, 0x000b58,    // 957  move x:>$b58,n0
    0x57f000, 0x000b5a,    // 959  move x:>$b5a,b
    0x0d03b3,              // 95b  jsr $3b3
    0x557000, 0x000b5a,    // 95c  move b1,x:>$b5a
    0x05f420, 0x00ffff,    // 95e  movec #>$ffff,m0
    0x050c15,              // 960  bra $975
    0x014585,              // 961  cmp #<$5,a
    0x052413,              // 962  bne $975
    0x05f020, 0x000b47,    // 963  movec x:>$b47,m0
    0x60f000, 0x000b45,    // 965  move x:>$b45,r0
    0x70f000, 0x000b58,    // 967  move x:>$b58,n0
    0x57f000, 0x000b5a,    // 969  move x:>$b5a,b
    0x0d03b3,              // 96b  jsr $3b3
    0x56f000, 0x000b55,    // 96c  move x:>$b55,a
    0x014184,              // 96e  sub #<$1,a
    0x21d000,              // 96f  move a,r0
    0x0c1e91,              // 970  lsl #8,b
    0x556000,              // 971  move b1,x:(r0)
    0x0c1c91,              // 972  asr #8,b,b
    0x05f420, 0x00ffff,    // 973  movec #>$ffff,m0
    0x00000c,              // 975  rts

    0x56f400, 0x000015,    // 976  move #>$15,a
    0x57f400, 0x000001,    // 978  move #>$1,b
    0x70f400, 0x000390,    // 97a  move #>$390,n0
    0x390000,              // 97c  move #<$0,n1
    0x60f400, 0x000100,    // 97d  move #>$100,r0
    0x0bf080, 0x000180,    // 97f  jsr >$180
    0x200003,              // 981  tst a
    0x052400,              // 982  bne $982
    0x00000c,              // 983  rts

    0x547000, 0x0000fd,    // 984  move a1,x:>$fd
    0x447000, 0x0000fe,    // 986  move x0,x:>$fe
    0x607000, 0x0000ff,    // 988  move r0,x:>$ff
    0x200003,              // 98a  tst a
    0x052410,              // 98b  bne $99b
    0x56f400, 0x00000c,    // 98c  move #>$c,a
    0x70f400, 0x0005da,    // 98e  move #>$5da,n0
    0x390000,              // 990  move #<$0,n1
    0x0bf080, 0x000180,    // 991  jsr >$180
    0x200003,              // 993  tst a
    0x052400,              // 994  bne $994
    0x56f000, 0x0000fd,    // 995  move x:>$fd,a
    0x60f000, 0x0000ff,    // 997  move x:>$ff,r0
    0x44f000, 0x0000fe,    // 999  move x:>$fe,x0
    0x45f403, 0x0005da,    // 99b  tst a #>$5da,x1
    0x052403,              // 99d  bne $9a0
    0x457000, 0x000b48,    // 99e  move x1,x:>$b48
    0x209800,              // 9a0  move x0,n0
    0x56f000, 0x000b48,    // 9a1  move x:>$b48,a
    0x219940,              // 9a3  add x0,a a1,n1
    0x547000, 0x000b48,    // 9a4  move a1,x:>$b48
    0x56f400, 0x000009,    // 9a6  move #>$9,a
    0x57f400, 0x000002,    // 9a8  move #>$2,b
    0x0bf080, 0x000180,    // 9aa  jsr >$180
    0x200003,              // 9ac  tst a
    0x052400,              // 9ad  bne $9ad
    0x56f000, 0x0000fd,    // 9ae  move x:>$fd,a
    0x014585,              // 9b0  cmp #<$5,a
    0x052409,              // 9b1  bne $9ba
    0x56f400, 0x00000c,    // 9b2  move #>$c,a
    0x70f400, 0x000122,    // 9b4  move #>$122,n0
    0x71f400, 0x000ade,    // 9b6  move #>$ade,n1
    0x0bf080, 0x000180,    // 9b8  jsr >$180
    0x56f400, 0x000019,    // 9ba  move #>$19,a
    0x57f400, 0x000002,    // 9bc  move #>$2,b
    0x390000,              // 9be  move #<$0,n1
    0x70f400, 0x000080,    // 9bf  move #>$80,n0
    0x60f400, 0x000b40,    // 9c1  move #>$b40,r0
    0x0bf080, 0x000180,    // 9c3  jsr >$180
    0x200003,              // 9c5  tst a
    0x052400,              // 9c6  bne $9c6
    0x00000c,              // 9c7  rts

    0x56f400, 0x000019,    // 9c8  move #>$19,a
    0x57f400, 0x000000,    // 9ca  move #>$0,b
    0x70f400, 0x000080,    // 9cc  move #>$80,n0
    0x0bf080, 0x000180,    // 9ce  jsr >$180
    0x200003,              // 9d0  tst a
    0x052400,              // 9d1  bne $9d1
    0x00000c,              // 9d2  rts
};

/* number 5: five channels into two, one way */
extern const DWORD g_adwEpOverlay4[188] = {
    0xd01b40, 0x0000bc, 0x050172, 0x7d5e26,  // the mark, words in all, number of the overlay and 0x172, checksum: all words together give 0 in 24 bits

    0x607000, 0x000700,    // 304  move r0,x:>$700
    0x56f400, 0x000007,    // 306  move #>$7,a
    0x60f400, 0x000000,    // 308  move #>$0,r0
    0x70f400, 0x000100,    // 30a  move #>$100,n0
    0x390000,              // 30c  move #<$0,n1
    0x0d0180,              // 30d  jsr $180
    0x56f400, 0x000007,    // 30e  move #>$7,a
    0x60f400, 0x000100,    // 310  move #>$100,r0
    0x70f400, 0x000100,    // 312  move #>$100,n0
    0x390100,              // 314  move #<$1,n1
    0x0d0180,              // 315  jsr $180
    0x56f400, 0x000007,    // 316  move #>$7,a
    0x60f400, 0x000200,    // 318  move #>$200,r0
    0x70f400, 0x000100,    // 31a  move #>$100,n0
    0x390200,              // 31c  move #<$2,n1
    0x0d0180,              // 31d  jsr $180
    0x56f400, 0x000007,    // 31e  move #>$7,a
    0x60f400, 0x000300,    // 320  move #>$300,r0
    0x70f400, 0x000100,    // 322  move #>$100,n0
    0x390300,              // 324  move #<$3,n1
    0x0d0180,              // 325  jsr $180
    0x56f400, 0x000007,    // 326  move #>$7,a
    0x60f400, 0x000400,    // 328  move #>$400,r0
    0x70f400, 0x000100,    // 32a  move #>$100,n0
    0x390400,              // 32c  move #<$4,n1
    0x0d0180,              // 32d  jsr $180
    0x44f400, 0x400000,    // 32e  move #>$400000,x0
    0x4c7000, 0x000000,    // 330  move x0,y:>$0
    0x44f400, 0x5a8279,    // 332  move #>$5a8279,x0
    0x4c7000, 0x000001,    // 334  move x0,y:>$1
    0x44f400, 0x400000,    // 336  move #>$400000,x0
    0x4c7000, 0x000002,    // 338  move x0,y:>$2
    0x44f400, 0x2d413c,    // 33a  move #>$2d413c,x0
    0x4c7000, 0x000003,    // 33c  move x0,y:>$3
    0x44f400, 0x2d413c,    // 33e  move #>$2d413c,x0
    0x4c7000, 0x000004,    // 340  move x0,y:>$4
    0x62f000, 0x000700,    // 342  move x:>$700,r2
    0x000000,              // 344  nop
    0x000000,              // 345  nop
    0x0242d5,              // 346  move x:(r2+17),x1
    0x02429e,              // 347  move x:(r2+16),a
    0x200003,              // 348  tst a
    0x05a40b,              // 349  beq $354
    0x60f400, 0x000000,    // 34a  move #>$0,r0
    0x380100,              // 34c  move #<$1,n0
    0x4ef000, 0x000000,    // 34d  move y:>$0,y0
    0x060590, 0x000004,    // 34f  dor #5,$354
    0x2000e1,              // 351  mpyr x1,y0,a
    0x4ee800,              // 352  move y:(r0+n0),y0
    0x5e5800,              // 353  move a,y:(r0)+
    0x62f400, 0x000500,    // 354  move #>$500,r2
    0x66f400, 0x000600,    // 356  move #>$600,r6
    0x70f400, 0x000100,    // 358  move #>$100,n0
    0x60f400, 0x000000,    // 35a  move #>$0,r0
    0x64f400, 0x000000,    // 35c  move #>$0,r4
    0x221500,              // 35e  move r0,r5
    0x060091, 0x00000c,    // 35f  dor #256,$36c
    0xf08800,              // 361  move x:(r0)+n0,x0 y:(r4)+,y0
    0xf088d0,              // 362  mpy y0,x0,a x:(r0)+n0,x0 y:(r4)+,y0
    0xf088d2,              // 363  mac y0,x0,a x:(r0)+n0,x0 y:(r4)+,y0
    0xf088d2,              // 364  mac y0,x0,a x:(r0)+n0,x0 y:(r4)+,y0
    0xc080d2,              // 365  mac y0,x0,a x:(r0),x0 y:(r4),y0
    0x4eddd3,              // 366  macr y0,x0,a y:(r5)+,y0
    0x22b000,              // 367  move r5,r0
    0x64f400, 0x000000,    // 368  move #>$0,r4
    0x565a00,              // 36a  move a,x:(r2)+
    0x565e00,              // 36b  move a,x:(r6)+
    0x62f413, 0x000500,    // 36c  clr a #>$500,r2
    0x20001b,              // 36e  clr b
    0x060091, 0x000005,    // 36f  dor #256,$375
    0x44da00,              // 371  move x:(r2)+,x0
    0x20008a,              // 372  mac x0,x0,b
    0x200047,              // 373  cmpm x0,a
    0x029040,              // 374  tlt x0,a
    0x200026,              // 375  abs a
    0x0c1c91,              // 376  asr #8,b,b
    0x567000, 0x000701,    // 377  move a,x:>$701
    0x21a700,              // 379  move b1,y1
    0x212600,              // 37a  move b0,y0
    0x2f4013,              // 37b  clr a #<$40,b
    0x061790, 0x000009,    // 37c  dor #23,$386
    0x21c510,              // 37e  add b,a a,x1
    0x000000,              // 37f  nop
    0x21c400,              // 380  move a,x0
    0x200084,              // 381  mpy -x0,x0,a
    0x200030,              // 382  add y,a
    0x20ae00,              // 383  move x1,a
    0x202110,              // 384  add b,a ifge
    0x20002a,              // 385  asr b
    0x567000, 0x000703,    // 386  move a,x:>$703
    0x62f413, 0x000600,    // 388  clr a #>$600,r2
    0x20001b,              // 38a  clr b
    0x060091, 0x000005,    // 38b  dor #256,$391
    0x44da00,              // 38d  move x:(r2)+,x0
    0x20008a,              // 38e  mac x0,x0,b
    0x200047,              // 38f  cmpm x0,a
    0x029040,              // 390  tlt x0,a
    0x200026,              // 391  abs a
    0x0c1c91,              // 392  asr #8,b,b
    0x567000, 0x000702,    // 393  move a,x:>$702
    0x21a700,              // 395  move b1,y1
    0x212600,              // 396  move b0,y0
    0x2f4013,              // 397  clr a #<$40,b
    0x061790, 0x000009,    // 398  dor #23,$3a2
    0x21c510,              // 39a  add b,a a,x1
    0x000000,              // 39b  nop
    0x21c400,              // 39c  move a,x0
    0x200084,              // 39d  mpy -x0,x0,a
    0x200030,              // 39e  add y,a
    0x20ae00,              // 39f  move x1,a
    0x202110,              // 3a0  add b,a ifge
    0x20002a,              // 3a1  asr b
    0x567000, 0x000704,    // 3a2  move a,x:>$704
    0x56f400, 0x000008,    // 3a4  move #>$8,a
    0x60f400, 0x000500,    // 3a6  move #>$500,r0
    0x70f400, 0x000100,    // 3a8  move #>$100,n0
    0x390000,              // 3aa  move #<$0,n1
    0x0d0180,              // 3ab  jsr $180
    0x56f400, 0x000008,    // 3ac  move #>$8,a
    0x60f400, 0x000600,    // 3ae  move #>$600,r0
    0x70f400, 0x000100,    // 3b0  move #>$100,n0
    0x390100,              // 3b2  move #<$1,n1
    0x0d0180,              // 3b3  jsr $180
    0x56f400, 0x00000f,    // 3b4  move #>$f,a
    0x60f400, 0x000701,    // 3b6  move #>$701,r0
    0x380400,              // 3b8  move #<$4,n0
    0x390000,              // 3b9  move #<$0,n1
    0x0d0180,              // 3ba  jsr $180
    0x00000c,              // 3bb  rts
};

/* number 6: five channels into two, the other way */
extern const DWORD g_adwEpOverlay5[201] = {
    0xd01b40, 0x0000c9, 0x060172, 0x87c4b0,  // the mark, words in all, number of the overlay and 0x172, checksum: all words together give 0 in 24 bits

    0x607000, 0x000700,    // 304  move r0,x:>$700
    0x56f400, 0x000007,    // 306  move #>$7,a
    0x60f400, 0x000000,    // 308  move #>$0,r0
    0x70f400, 0x000100,    // 30a  move #>$100,n0
    0x390000,              // 30c  move #<$0,n1
    0x0d0180,              // 30d  jsr $180
    0x56f400, 0x000007,    // 30e  move #>$7,a
    0x60f400, 0x000100,    // 310  move #>$100,r0
    0x70f400, 0x000100,    // 312  move #>$100,n0
    0x390100,              // 314  move #<$1,n1
    0x0d0180,              // 315  jsr $180
    0x56f400, 0x000007,    // 316  move #>$7,a
    0x60f400, 0x000200,    // 318  move #>$200,r0
    0x70f400, 0x000100,    // 31a  move #>$100,n0
    0x390200,              // 31c  move #<$2,n1
    0x0d0180,              // 31d  jsr $180
    0x56f400, 0x000007,    // 31e  move #>$7,a
    0x60f400, 0x000300,    // 320  move #>$300,r0
    0x70f400, 0x000100,    // 322  move #>$100,n0
    0x390300,              // 324  move #<$3,n1
    0x0d0180,              // 325  jsr $180
    0x56f400, 0x000007,    // 326  move #>$7,a
    0x60f400, 0x000400,    // 328  move #>$400,r0
    0x70f400, 0x000100,    // 32a  move #>$100,n0
    0x390400,              // 32c  move #<$4,n1
    0x0d0180,              // 32d  jsr $180
    0x44f400, 0x7fffff,    // 32e  move #>$7fffff,x0
    0x4c7000, 0x000000,    // 330  move x0,y:>$0
    0x4c7000, 0x000005,    // 332  move x0,y:>$5
    0x44f400, 0x5a8279,    // 334  move #>$5a8279,x0
    0x4c7000, 0x000002,    // 336  move x0,y:>$2
    0x4c7000, 0x000003,    // 338  move x0,y:>$3
    0x44f400, 0x5a8279,    // 33a  move #>$5a8279,x0
    0x4c7000, 0x000006,    // 33c  move x0,y:>$6
    0x4c7000, 0x000009,    // 33e  move x0,y:>$9
    0x44f400, 0x000000,    // 340  move #>$0,x0
    0x4c7000, 0x000004,    // 342  move x0,y:>$4
    0x4c7000, 0x000008,    // 344  move x0,y:>$8
    0x4c7000, 0x000001,    // 346  move x0,y:>$1
    0x4c7000, 0x000007,    // 348  move x0,y:>$7
    0x62f000, 0x000700,    // 34a  move x:>$700,r2
    0x000000,              // 34c  nop
    0x000000,              // 34d  nop
    0x0242d5,              // 34e  move x:(r2+17),x1
    0x02429e,              // 34f  move x:(r2+16),a
    0x200003,              // 350  tst a
    0x05a40b,              // 351  beq $35c
    0x60f400, 0x000000,    // 352  move #>$0,r0
    0x380100,              // 354  move #<$1,n0
    0x4ef000, 0x000000,    // 355  move y:>$0,y0
    0x060a90, 0x000004,    // 357  dor #10,$35c
    0x2000e1,              // 359  mpyr x1,y0,a
    0x4ee800,              // 35a  move y:(r0+n0),y0
    0x5e5800,              // 35b  move a,y:(r0)+
    0x62f400, 0x000500,    // 35c  move #>$500,r2
    0x66f400, 0x000600,    // 35e  move #>$600,r6
    0x70f400, 0x000100,    // 360  move #>$100,n0
    0x60f400, 0x000000,    // 362  move #>$0,r0
    0x64f400, 0x000000,    // 364  move #>$0,r4
    0x221500,              // 366  move r0,r5
    0x060091, 0x000011,    // 367  dor #256,$379
    0xf08800,              // 369  move x:(r0)+n0,x0 y:(r4)+,y0
    0x4edcd0,              // 36a  mpy y0,x0,a y:(r4)+,y0
    0xf088d8,              // 36b  mpy y0,x0,b x:(r0)+n0,x0 y:(r4)+,y0
    0x4edcd2,              // 36c  mac y0,x0,a y:(r4)+,y0
    0xf088da,              // 36d  mac y0,x0,b x:(r0)+n0,x0 y:(r4)+,y0
    0x4edcd2,              // 36e  mac y0,x0,a y:(r4)+,y0
    0xf088da,              // 36f  mac y0,x0,b x:(r0)+n0,x0 y:(r4)+,y0
    0x4edcd2,              // 370  mac y0,x0,a y:(r4)+,y0
    0xf088da,              // 371  mac y0,x0,b x:(r0)+n0,x0 y:(r4)+,y0
    0x4edcd3,              // 372  macr y0,x0,a y:(r4)+,y0
    0x4edddb,              // 373  macr y0,x0,b y:(r5)+,y0
    0x22b000,              // 374  move r5,r0
    0x64f400, 0x000000,    // 375  move #>$0,r4
    0x565a00,              // 377  move a,x:(r2)+
    0x575e00,              // 378  move b,x:(r6)+
    0x62f413, 0x000500,    // 379  clr a #>$500,r2
    0x20001b,              // 37b  clr b
    0x060091, 0x000005,    // 37c  dor #256,$382
    0x44da00,              // 37e  move x:(r2)+,x0
    0x20008a,              // 37f  mac x0,x0,b
    0x200047,              // 380  cmpm x0,a
    0x029040,              // 381  tlt x0,a
    0x200026,              // 382  abs a
    0x0c1c91,              // 383  asr #8,b,b
    0x567000, 0x000701,    // 384  move a,x:>$701
    0x21a700,              // 386  move b1,y1
    0x212600,              // 387  move b0,y0
    0x2f4013,              // 388  clr a #<$40,b
    0x061790, 0x000009,    // 389  dor #23,$393
    0x21c510,              // 38b  add b,a a,x1
    0x000000,              // 38c  nop
    0x21c400,              // 38d  move a,x0
    0x200084,              // 38e  mpy -x0,x0,a
    0x200030,              // 38f  add y,a
    0x20ae00,              // 390  move x1,a
    0x202110,              // 391  add b,a ifge
    0x20002a,              // 392  asr b
    0x567000, 0x000703,    // 393  move a,x:>$703
    0x62f413, 0x000600,    // 395  clr a #>$600,r2
    0x20001b,              // 397  clr b
    0x060091, 0x000005,    // 398  dor #256,$39e
    0x44da00,              // 39a  move x:(r2)+,x0
    0x20008a,              // 39b  mac x0,x0,b
    0x200047,              // 39c  cmpm x0,a
    0x029040,              // 39d  tlt x0,a
    0x200026,              // 39e  abs a
    0x0c1c91,              // 39f  asr #8,b,b
    0x567000, 0x000702,    // 3a0  move a,x:>$702
    0x21a700,              // 3a2  move b1,y1
    0x212600,              // 3a3  move b0,y0
    0x2f4013,              // 3a4  clr a #<$40,b
    0x061790, 0x000009,    // 3a5  dor #23,$3af
    0x21c510,              // 3a7  add b,a a,x1
    0x000000,              // 3a8  nop
    0x21c400,              // 3a9  move a,x0
    0x200084,              // 3aa  mpy -x0,x0,a
    0x200030,              // 3ab  add y,a
    0x20ae00,              // 3ac  move x1,a
    0x202110,              // 3ad  add b,a ifge
    0x20002a,              // 3ae  asr b
    0x567000, 0x000704,    // 3af  move a,x:>$704
    0x56f400, 0x000008,    // 3b1  move #>$8,a
    0x60f400, 0x000500,    // 3b3  move #>$500,r0
    0x70f400, 0x000100,    // 3b5  move #>$100,n0
    0x390000,              // 3b7  move #<$0,n1
    0x0d0180,              // 3b8  jsr $180
    0x56f400, 0x000008,    // 3b9  move #>$8,a
    0x60f400, 0x000600,    // 3bb  move #>$600,r0
    0x70f400, 0x000100,    // 3bd  move #>$100,n0
    0x390100,              // 3bf  move #<$1,n1
    0x0d0180,              // 3c0  jsr $180
    0x56f400, 0x00000f,    // 3c1  move #>$f,a
    0x60f400, 0x000701,    // 3c3  move #>$701,r0
    0x380400,              // 3c5  move #<$4,n0
    0x390000,              // 3c6  move #<$0,n1
    0x0d0180,              // 3c7  jsr $180
    0x00000c,              // 3c8  rts
};

/* 24 words behind the overlays: the state that the driver (epdsp.cpp) and the chip share, as it is at the start. The first word is its length. The driver
   uses the second and the fourth (dwDisabled and dwMode of EP_ENCODER_STATE, mcpxcore.h); what the others mean is not known. The last five are zeros at the very end of the section, which the linker left out of the file (0x7180 bytes in memory, 0x716c in the file). */
extern const DWORD g_adwEpState[0x18] = {
    0x000018, 0x000001, 0x000001, 0x000000, 0x000000, 0x000007, 0x000001, 0x00001f,
    0x000009, 0x000000, 0x000001, 0x000001, 0x000000, 0x000000, 0x000001, 0x0000ef,
    0x000000, 0x65ac8c, 0x000002, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000
};

}
