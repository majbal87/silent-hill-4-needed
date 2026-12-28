/* The two variables that the files of the USB chip's driver share. The program has them where the linker puts variables of C that are written without a value (0xfb9320 to 0xfb97db, between those of XAPILIB
   and of the runtime), and C++ has no such variables: so the driver was C in the original. Our files of it are C++, therefore the two stand here, in C and by their size. Their types are in ohcd.h. */
unsigned long OHCD_GlobalPool[0x30 / 4];            /* OHCD_POOL: the memory that the chip works in */
unsigned long OHCD_InterruptObject[1][0x70 / 4];    /* KINTERRUPT, one for each host controller: what the kernel must know to call us */
