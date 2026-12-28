/* Fields inside the registers of the sound chip (MCPX): how they are taken out and put in, and the fields of the volumes. The registers themselves
   stand in mcpxcore.h. Names and bit numbers: the reference (Jet2Decomp, DSound/mcpxdefs.h, mcpx.h). */
#ifndef DSOUND_MCPX_H
#define DSOUND_MCPX_H

/* A field of a register is written as its highest and lowest bit, 15:4. The two parts are taken out with the ?: of C. */
#define MCPX_REF_SHIFT(drf) (0 ? drf)
#define MCPX_REF_MASK(drf) ((1 << ((1 ? drf) - (0 ? drf) + 1)) - 1)
#define MCPX_MAKE_REG_VALUE(val, drf) ((((DWORD)(val)) & MCPX_REF_MASK(drf)) << MCPX_REF_SHIFT(drf))
#define MCPX_GET_REG_VALUE(arg, drf) (((arg) >> MCPX_REF_SHIFT(drf)) & MCPX_REF_MASK(drf))
/* keeps a variable between two limits */
#define CHECKRANGE(value, min, max) { if((value) < (min)) { (value) = (min); } else if((value) > (max)) { (value) = (max); } }

#define MCPX_HW_MAX_VOICE_MIXBINS 8                     /* so many outputs a hardware voice has */

/* eight volumes of 12 bits in three registers: 0 to 5 whole, 6 and 7 cut into three pieces each */
#define NV1BA0_PIO_SET_VOICE_TAR_VOLA_VOLUME6_B3_0 3:0
#define NV1BA0_PIO_SET_VOICE_TAR_VOLA_VOLUME0 15:4
#define NV1BA0_PIO_SET_VOICE_TAR_VOLA_VOLUME7_B3_0 19:16
#define NV1BA0_PIO_SET_VOICE_TAR_VOLA_VOLUME1 31:20
#define NV1BA0_PIO_SET_VOICE_TAR_VOLB_VOLUME6_B7_4 3:0
#define NV1BA0_PIO_SET_VOICE_TAR_VOLB_VOLUME2 15:4
#define NV1BA0_PIO_SET_VOICE_TAR_VOLB_VOLUME7_B7_4 19:16
#define NV1BA0_PIO_SET_VOICE_TAR_VOLB_VOLUME3 31:20
#define NV1BA0_PIO_SET_VOICE_TAR_VOLC_VOLUME6_B11_8 3:0
#define NV1BA0_PIO_SET_VOICE_TAR_VOLC_VOLUME4 15:4
#define NV1BA0_PIO_SET_VOICE_TAR_VOLC_VOLUME7_B11_8 19:16
#define NV1BA0_PIO_SET_VOICE_TAR_VOLC_VOLUME5 31:20

#endif
