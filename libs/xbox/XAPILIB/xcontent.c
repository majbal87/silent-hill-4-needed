/* Checks the head of a download (contentmeta.xbx): it is signed with a key that is made from the key of this console and the number of the game. So a
   download is good only on the console on which it was put in.
   In this program launchx.c alone uses it, to look at an update of the game.
   Written from the program. The name
   XComputeContentSignatureKey comes from the open table of the numbers in .XTLID (libs/README.md, "Names"), the others are ours. */
#include "xapip.h"
#include "xsign.h"
#include "xmeta.h"

extern void *__cdecl memset(void *, int, unsigned int);
extern int __cdecl memcmp(const void *, const void *, unsigned int);
#pragma intrinsic(memset, memcmp)

#define ERROR_INVALID_DATA 13
#define STATUS_INVALID_DEVICE_REQUEST ((NTSTATUS)0xC0000010L)
#define CONTENT_META_MAGIC 0x46534358                /* the letters XCSF in the file */

typedef struct _CONTENT_META_HEADER {
    BYTE  Signature[XC_DIGEST_LEN];
    DWORD Magic;                                     /* +14 */
    DWORD HeaderSize;                                /* +18: how much of the file is signed */
    DWORD Type;                                      /* +1c */
    DWORD Flags;
    DWORD TitleId;                                   /* +24 */
    BYTE  after[0x60];
} CONTENT_META_HEADER;
#define CONTENT_META_FIRST_PART 0x1c                 /* is there in every version */

/* Where a download lies on the hard disk (by the number of the game and its own), and the drive W: that it can be seen as. Names ours. Nothing in the program uses the two, so the original of this file
   had functions that the linker left out. */
static const char g_szContentPathFormat[] = "T:\\$C\\%08X%08X";
static OBJECT_STRING WDrive = { 6, 7, "\\??\\W:" };

/* pbKey gets 20 bytes */
VOID WINAPI XComputeContentSignatureKey(DWORD dwTitleId, BYTE *pbKey)
{
    XcHMAC(XboxHDKey, XC_KEY_LEN, &dwTitleId, sizeof(dwTitleId), NULL, 0, pbKey);
}

/* Sums the head up, all but the signature itself; what is longer than our structure is read from the file, if one is given. The file must stand behind the
   part that was read already. dwTitleId 0: the game that the head names */
BOOL WINAPI XapiSignContentMeta(HANDLE hFile, DWORD dwTitleId, CONTENT_META_HEADER *pHeader, BYTE *pbDigest)
{
    BYTE Key[XC_DIGEST_LEN];
    BYTE ShaContext[XC_SHA_CONTEXT_SIZE];
    BYTE Buffer[512];
    IO_STATUS_BLOCK IoStatusBlock;
    NTSTATUS Status;
    ULONG cb, cbRest;

    if (dwTitleId == 0)
        dwTitleId = pHeader->TitleId;
    XComputeContentSignatureKey(dwTitleId, Key);

    cb = sizeof(*pHeader);
    if (pHeader->HeaderSize < cb)
        cb = pHeader->HeaderSize;
    XapiHmacInit(Key, sizeof(Key), ShaContext);
    XapiHmacUpdate(ShaContext, &pHeader->Magic, cb - XC_DIGEST_LEN);
    if (hFile && pHeader->HeaderSize > sizeof(*pHeader)) {
        for (cbRest = pHeader->HeaderSize - sizeof(*pHeader); cbRest != 0; cbRest -= cb) {
            cb = sizeof(Buffer);
            if (cbRest < cb)
                cb = cbRest;
            Status = NtReadFile(hFile, NULL, NULL, NULL, &IoStatusBlock, Buffer, cb, NULL);
            if (!NT_SUCCESS(Status)) {
                XapiSetLastNTError(Status);
                return FALSE;
            }
            if (IoStatusBlock.Information != cb) {
                XapiSetLastNTError(STATUS_END_OF_FILE);
                return FALSE;
            }
            XapiHmacUpdate(ShaContext, Buffer, cb);
        }
    }
    XapiHmacFinal(ShaContext, Key, sizeof(Key), pbDigest);
    return TRUE;
}

/* Reads the head from the front of the file, first the part that says how long it is. A shorter head of an older version is filled up with zeros. fVerify:
   compare the signature too. FALSE with ERROR_INVALID_DATA if it is no such file, with ERROR_ACCESS_DENIED if the signature is wrong.
   A slip of the original: that HeaderSize is at least CONTENT_META_FIRST_PART is not checked. With a smaller number the length of the second read becomes a
   huge one */
BOOL WINAPI XapiReadContentMetaHeader(HANDLE hFile, DWORD dwTitleId, BOOL fVerify, CONTENT_META_HEADER *pHeader)
{
    NTSTATUS Status;
    IO_STATUS_BLOCK IoStatusBlock;
    LARGE_INTEGER ByteOffset;
    BYTE Digest[XC_DIGEST_LEN];
    ULONG cb;

    ByteOffset.QuadPart = 0;
    Status = NtReadFile(hFile, NULL, NULL, NULL, &IoStatusBlock, pHeader, CONTENT_META_FIRST_PART, &ByteOffset);
    if (!NT_SUCCESS(Status))
        goto NtError;
    if (IoStatusBlock.Information != CONTENT_META_FIRST_PART)
        goto TooShort;
    cb = pHeader->HeaderSize;
    if (cb > sizeof(*pHeader))
        cb = sizeof(*pHeader);
    Status = NtReadFile(hFile, NULL, NULL, NULL, &IoStatusBlock, (BYTE *)pHeader + CONTENT_META_FIRST_PART, cb - CONTENT_META_FIRST_PART, NULL);
    if (!NT_SUCCESS(Status))
        goto NtError;
    if (IoStatusBlock.Information != cb - CONTENT_META_FIRST_PART)
        goto TooShort;
    if (pHeader->Magic != CONTENT_META_MAGIC) {
        SetLastError(ERROR_INVALID_DATA);
        return FALSE;
    }
    if (cb < sizeof(*pHeader))
        memset((BYTE *)pHeader + cb, 0, sizeof(*pHeader) - cb);
    if (fVerify) {
        if (!XapiSignContentMeta(hFile, dwTitleId, pHeader, Digest))
            return FALSE;
        if (memcmp(Digest, pHeader->Signature, sizeof(Digest)) != 0) {
            SetLastError(ERROR_ACCESS_DENIED);
            return FALSE;
        }
    }
    return TRUE;

TooShort:
    Status = STATUS_INVALID_DEVICE_REQUEST;
NtError:
    XapiSetLastNTError(Status);
    return FALSE;
}
