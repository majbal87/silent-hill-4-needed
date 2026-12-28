/* Signatures for saved games: a game sums its data up with a secret key, and nobody without the key can change them unseen. A game calls
   XCalculateSignatureBegin, then XCalculateSignatureUpdate for each piece of its data, then XCalculateSignatureEnd, which gives 20 bytes; to check a saved
   game it does the same again and compares.
   The key is the kernel's XboxSignatureKey; that the kernel makes it for the game that runs is our reading. So a signature is good only for this game and
   for those that name it in their certificate (XapiKeyedSignatureBegin). The flag at the beginning chooses one of three ways, and each has three functions:
   with the key (XapiKeyedSignature...), without one (XapiPlainSignature...), or the online library's, which this program does not have.
   Written from the program. XCalculateSignature... are names of the open table of the numbers in .XTLID (libs/README.md, "Names"); the names of the other
   functions, of the structure and of the flags do not come from the program. */
#include "xapip.h"
#include "xsign.h"

extern void *__cdecl memset(void *, int, unsigned int);
extern void *__cdecl memcpy(void *, const void *, unsigned int);
#pragma intrinsic(memset, memcpy)

#define XCALCSIG_FLAG_SAVE_GAME 0                    /* the same on every console */
#define XCALCSIG_FLAG_NON_ROAMING 1                  /* good on this console only */
#define XCALCSIG_FLAG_CONTENT 2                      /* a plain SHA-1 sum without a key, as 4 is */
#define XCALCSIG_FLAG_DIGEST 4
#define XCALCSIG_FLAG_ONLINE 8                       /* done by the online library, if the program has it */
#define XAPI_SIGNATURE_ATTRIBUTES 0x24830000         /* for XMemAlloc: xmem.c reads the number */
#define HMAC_INNER_PAD 0x36363636                    /* the two patterns that the HMAC standard mixes into the key. Our names */
#define HMAC_OUTER_PAD 0x5c5c5c5c

/* The handle that the game gets */
typedef struct _XCALCSIG_STATE {
    DWORD dwFlags;
    const BYTE *pbKey;
    BYTE ShaContext[XC_SHA_CONTEXT_SIZE];
} XCALCSIG_STATE, *PXCALCSIG_STATE;
#define ERROR_SUCCESS 0

/* The certificate of the program that runs */
typedef struct _XBE_CERTIFICATE {
    DWORD SizeOfCertificate;
    DWORD TimeDateStamp;
    DWORD TitleID;
    WCHAR TitleName[40];
    DWORD AlternateTitleIDs[16];
} XBE_CERTIFICATE;
#define XeCertificate() (*(XBE_CERTIFICATE **)0x10118)

extern NTKERNELAPI const BYTE XboxSignatureKey[XC_KEY_LEN];
extern NTKERNELAPI const BYTE XboxAlternateSignatureKeys[16][XC_KEY_LEN];

PVOID WINAPI XMemAlloc(SIZE_T, DWORD);
void WINAPI XMemFree(PVOID, DWORD);
DWORD WINAPI XQueryValue(ULONG ulValueIndex, PULONG pulType, PVOID pValue, ULONG cbValueLength, PULONG pcbResultLength);
#define XC_ALL_SETTINGS 0xffff                       /* the whole memory of settings */
#define XC_SETTINGS_SIZE 256
#define XC_SETTINGS_HDKEY 0x36                       /* where the key of the hard disk stands in it */

/* Where the online library puts its three functions in, if it is there. In this program nobody does: XCalculateSignatureBegin with XCALCSIG_FLAG_ONLINE
   would call address 0 */
PVOID (WINAPI *XapiOnlineSignatureBegin)(DWORD dwFlags) = NULL;
DWORD (WINAPI *XapiOnlineSignatureUpdate)(PVOID hSignature, const BYTE *pbData, ULONG cbData) = NULL;
DWORD (WINAPI *XapiOnlineSignatureEnd)(PVOID hSignature, PVOID pSignature) = NULL;

/* The inner of the two sums begins with the key, filled up with zeros to 64 bytes and mixed with the first pattern */
void NTAPI XapiHmacInit(const BYTE *pbKey, ULONG cbKey, PVOID pContext)
{
    ULONG Block[XC_BLOCK_LEN / sizeof(ULONG)];
    ULONG i;

    if (cbKey > XC_BLOCK_LEN)
        cbKey = XC_BLOCK_LEN;
    memset(Block, 0, sizeof(Block));
    memcpy(Block, pbKey, cbKey);
    for (i = 0; i < XC_BLOCK_LEN / sizeof(ULONG); i++)
        Block[i] ^= HMAC_INNER_PAD;
    XcSHAInit(pContext);
    XcSHAUpdate(pContext, Block, sizeof(Block));
}

void NTAPI XapiHmacUpdate(PVOID pContext, const void *pbData, ULONG cbData)
{
    XcSHAUpdate(pContext, pbData, cbData);
}

/* The outer sum: over the key, mixed with the second pattern, and the inner sum. That is the result */
void NTAPI XapiHmacFinal(PVOID pContext, const BYTE *pbKey, ULONG cbKey, PVOID pbDigest)
{
    struct { ULONG Block[XC_BLOCK_LEN / sizeof(ULONG)]; BYTE Inner[XC_DIGEST_LEN]; } Outer;
    ULONG i;

    if (cbKey > XC_BLOCK_LEN)
        cbKey = XC_BLOCK_LEN;
    memset(Outer.Block, 0, sizeof(Outer.Block));
    memcpy(Outer.Block, pbKey, cbKey);
    for (i = 0; i < XC_BLOCK_LEN / sizeof(ULONG); i++)
        Outer.Block[i] ^= HMAC_OUTER_PAD;
    XcSHAFinal(pContext, Outer.Inner);
    XcSHAInit(pContext);
    XcSHAUpdate(pContext, &Outer, sizeof(Outer));
    XcSHAFinal(pContext, pbDigest);
}

/* Signs a finished signature once more, with the key of this console. Where the kernel does not give the key away (all zeros), it is taken out of the settings */
BOOL WINAPI XapiSignForThisConsole(PXCALCSIG_STATE pState, const BYTE *pbDigest, PVOID pbResult)
{
    BYTE bAny = 0;
    int i;
    const BYTE *pbKey = XboxHDKey;
    ULONG ulType, cbResult;
    BYTE Settings[XC_SETTINGS_SIZE];

    for (i = 0; i < XC_KEY_LEN; i++)
        bAny |= pbKey[i];
    if (bAny == 0) {
        XQueryValue(XC_ALL_SETTINGS, &ulType, Settings, sizeof(Settings), &cbResult);
        pbKey = Settings + XC_SETTINGS_HDKEY;
    }
    XapiHmacInit(pbKey, XC_KEY_LEN, pState->ShaContext);
    XcSHAUpdate(pState->ShaContext, pbDigest, XC_DIGEST_LEN);
    XapiHmacFinal(pState->ShaContext, pbKey, XC_KEY_LEN, pbResult);
    return TRUE;
}

/* dwTitleId: whose saved games they are. This game's own number, or one of those that its certificate names beside it: so a game can read what another one
   has saved. Any other: ERROR_ACCESS_DENIED.
   A slip of the original: then the memory for the state is not given back */
HANDLE WINAPI XapiKeyedSignatureBegin(DWORD dwFlags, DWORD dwTitleId)
{
    XBE_CERTIFICATE *pCertificate = XeCertificate();
    PXCALCSIG_STATE pState = XMemAlloc(sizeof(XCALCSIG_STATE), XAPI_SIGNATURE_ATTRIBUTES);
    ULONG i;

    if (!pState) {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        goto Fail;
    }
    pState->dwFlags = dwFlags;
    if (pCertificate->TitleID != dwTitleId) {
        for (i = 0; i < 16; i++) {
            if (pCertificate->AlternateTitleIDs[i] == 0)
                goto Denied;
            if (dwTitleId == pCertificate->AlternateTitleIDs[i])
                break;
        }
        if (i >= sizeof(pCertificate->AlternateTitleIDs))           /* the size in bytes, 64: a slip of the original, the check never holds */
            goto Denied;
        pState->pbKey = XboxAlternateSignatureKeys[i];
    } else {
        pState->pbKey = XboxSignatureKey;
    }
    XapiHmacInit(pState->pbKey, XC_KEY_LEN, pState->ShaContext);
    return pState;

Denied:
    SetLastError(ERROR_ACCESS_DENIED);
Fail:
    return INVALID_HANDLE_VALUE;
}

DWORD WINAPI XapiKeyedSignatureUpdate(PXCALCSIG_STATE pState, const BYTE *pbData, ULONG cbData)
{
    XcSHAUpdate(pState->ShaContext, pbData, cbData);
    return ERROR_SUCCESS;
}

/* pSignature NULL: the game has given up, and only the memory is freed. With XCALCSIG_FLAG_NON_ROAMING the sum is signed once more with this console's key */
DWORD WINAPI XapiKeyedSignatureEnd(PXCALCSIG_STATE pState, PVOID pSignature)
{
    BOOL fNonRoaming = pState->dwFlags & XCALCSIG_FLAG_NON_ROAMING;
    BOOL fOk = TRUE;
    BYTE Digest[XC_DIGEST_LEN];

    if (pSignature) {
        XapiHmacFinal(pState->ShaContext, pState->pbKey, XC_KEY_LEN, fNonRoaming ? Digest : pSignature);
        if (fNonRoaming)
            fOk = XapiSignForThisConsole(pState, Digest, pSignature);
    }
    XMemFree(pState, XAPI_SIGNATURE_ATTRIBUTES);
    return fOk ? ERROR_SUCCESS : GetLastError();
}

/* A plain SHA-1 sum: it shows that data are whole, but anybody can make it. Notes the flag "content" also if "digest" was asked for; the two are treated
   alike */
HANDLE WINAPI XapiPlainSignatureBegin(void)
{
    PXCALCSIG_STATE pState = XMemAlloc(sizeof(XCALCSIG_STATE), XAPI_SIGNATURE_ATTRIBUTES);

    if (!pState) {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return INVALID_HANDLE_VALUE;
    }
    pState->pbKey = NULL;
    pState->dwFlags = XCALCSIG_FLAG_CONTENT;
    XcSHAInit(pState->ShaContext);
    return pState;
}

/* The same as XapiKeyedSignatureUpdate, so the linker made one of the two */
DWORD WINAPI XapiPlainSignatureUpdate(PXCALCSIG_STATE pState, const BYTE *pbData, ULONG cbData)
{
    XcSHAUpdate(pState->ShaContext, pbData, cbData);
    return ERROR_SUCCESS;
}

DWORD WINAPI XapiPlainSignatureEnd(PXCALCSIG_STATE pState, PVOID pSignature)
{
    if (pSignature)
        XcSHAFinal(pState->ShaContext, pSignature);
    XMemFree(pState, XAPI_SIGNATURE_ATTRIBUTES);
    return ERROR_SUCCESS;
}

/* Begins a signature. Returns the handle for the next two functions, or INVALID_HANDLE_VALUE */
HANDLE WINAPI XCalculateSignatureBeginEx(DWORD dwFlags, DWORD dwTitleId)
{
    HANDLE hSignature;

    switch (dwFlags) {
    case XCALCSIG_FLAG_SAVE_GAME:
    case XCALCSIG_FLAG_NON_ROAMING:
        hSignature = XapiKeyedSignatureBegin(dwFlags, dwTitleId);
        break;
    case XCALCSIG_FLAG_CONTENT:
    case XCALCSIG_FLAG_DIGEST:
        hSignature = XapiPlainSignatureBegin();
        break;
    case XCALCSIG_FLAG_ONLINE:
        hSignature = XapiOnlineSignatureBegin(dwFlags);
        break;
    default:
        SetLastError(ERROR_NOT_SUPPORTED);
        hSignature = INVALID_HANDLE_VALUE;
    }
    return hSignature;
}

HANDLE WINAPI XCalculateSignatureBegin(DWORD dwFlags)
{
    return XCalculateSignatureBeginEx(dwFlags, XeCertificate()->TitleID);
}

/* One more piece of the data. Where the pieces are cut makes no difference. Returns 0 or an error of Windows */
DWORD WINAPI XCalculateSignatureUpdate(HANDLE hSignature, const BYTE *pbData, ULONG cbData)
{
    PXCALCSIG_STATE pState = hSignature;

    DWORD dwError;

    switch (pState->dwFlags) {
    case XCALCSIG_FLAG_SAVE_GAME:
    case XCALCSIG_FLAG_NON_ROAMING:
        dwError = XapiKeyedSignatureUpdate(pState, pbData, cbData);
        break;
    case XCALCSIG_FLAG_CONTENT:
    case XCALCSIG_FLAG_DIGEST:
        dwError = XapiPlainSignatureUpdate(pState, pbData, cbData);
        break;
    case XCALCSIG_FLAG_ONLINE:
        dwError = XapiOnlineSignatureUpdate(pState, pbData, cbData);
        break;
    default:
        dwError = ERROR_NOT_SUPPORTED;
    }
    return dwError;
}

/* Writes the 20 bytes to pSignature, and frees the handle in any case but that of an unknown flag. Returns 0 or an error of Windows */
DWORD WINAPI XCalculateSignatureEnd(HANDLE hSignature, PVOID pSignature)
{
    PXCALCSIG_STATE pState = hSignature;

    DWORD dwError;

    switch (pState->dwFlags) {
    case XCALCSIG_FLAG_SAVE_GAME:
    case XCALCSIG_FLAG_NON_ROAMING:
        dwError = XapiKeyedSignatureEnd(pState, pSignature);
        break;
    case XCALCSIG_FLAG_CONTENT:
    case XCALCSIG_FLAG_DIGEST:
        dwError = XapiPlainSignatureEnd(pState, pSignature);
        break;
    case XCALCSIG_FLAG_ONLINE:
        dwError = XapiOnlineSignatureEnd(pState, pSignature);
        break;
    default:
        dwError = ERROR_NOT_SUPPORTED;
    }
    return dwError;
}
