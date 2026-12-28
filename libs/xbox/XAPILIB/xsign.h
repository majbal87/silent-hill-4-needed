/* What the two files that sign and check data share (xsign.c, xcontent.c). The sums are HMAC with SHA-1: a key goes in at both ends of a hash. All names here are ours, but for the kernel's. */
#define XC_DIGEST_LEN 20
#define XC_SHA_CONTEXT_SIZE 0x74                     /* the kernel's notes while it sums up */
#define XC_KEY_LEN 16
#define XC_BLOCK_LEN 64                              /* what SHA-1 takes in one go */

void NTAPI XcSHAInit(PVOID pContext);
void NTAPI XcSHAUpdate(PVOID pContext, const void *pbData, ULONG cbData);
void NTAPI XcSHAFinal(PVOID pContext, PVOID pbDigest);
void NTAPI XcHMAC(const void *pbKey, ULONG cbKey, const void *pbData, ULONG cbData, const void *pbData2, ULONG cbData2, PVOID pbDigest);

extern NTKERNELAPI const BYTE XboxHDKey[XC_KEY_LEN];              /* another one in each console */

/* An HMAC in pieces: begin, as many pieces as one likes, end. The same key must be given at the beginning and at the end; more than 64 bytes of it are cut
   off */
void NTAPI XapiHmacInit(const BYTE *pbKey, ULONG cbKey, PVOID pContext);
void NTAPI XapiHmacUpdate(PVOID pContext, const void *pbData, ULONG cbData);
void NTAPI XapiHmacFinal(PVOID pContext, const BYTE *pbKey, ULONG cbKey, PVOID pbDigest);
