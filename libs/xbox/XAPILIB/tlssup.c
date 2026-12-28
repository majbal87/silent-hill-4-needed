/* What every thread gets as its own variables (__declspec(thread)): where their start values lie, how many zeros follow, and where the number stands by which the compiler's code finds them.
   The name _tls_used is fixed: the linker looks for it. In the runtime of Visual C++ start and end are the addresses of two marks in the section .tls. The program has 0 there and all 0x90 bytes as zeros to
   fill in, so whoever made the console's program file out of the linker's file has replaced them (all start values of this game are 0). Here stands what the program has. */
unsigned long _tls_index = 0;

typedef struct _IMAGE_TLS_DIRECTORY {
    unsigned long StartAddressOfRawData;
    unsigned long EndAddressOfRawData;
    unsigned long *AddressOfIndex;
    void *AddressOfCallBacks;
    unsigned long SizeOfZeroFill;
    unsigned long Characteristics;
} IMAGE_TLS_DIRECTORY;

const IMAGE_TLS_DIRECTORY _tls_used = { 0, 0, &_tls_index, 0, 0x90, 0 };
