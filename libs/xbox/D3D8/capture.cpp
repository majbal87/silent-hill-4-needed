// Direct3D, capture.cpp (name ours): films the game for a program on another computer that is connected to a developer's console and can write into its memory.
// Nothing in the program itself starts it. 0x187f00 to 0x1888e3.
// That program writes a command (CAPTURE_) into m_CaptureCommand and what it wants into m_pCaptureBuffer; this side answers in the same places. CDevice::Init
// tells the debugger where they are. D3DDevice_Swap calls CaptureBeforeSwap and CaptureAfterSwap once for each frame, as long as there is a command or a flag.
// A film goes this way: CAPTURE_START with a CAPTUREREQUEST in the buffer; the answer is CAPTURE_STARTED and a BITMAPINFOHEADER in a new buffer. Then for each
// image CAPTURE_PICTURE_READY, until the other side sets the command back to 0. CAPTURE_STOP ends it. With CAPTURE_REQUEST_TO_FILE the images go into a file
// first, and CAPTURE_READ_FILE fetches them afterwards.
// An image in the buffer: the time in clock ticks (8 bytes), the ticks in a second (8), at 0x18 the number of the image, from 0x40 on the pixels.
// All names are ours but for those of the kernel, the runtime and BITMAPINFOHEADER. The variables are static: the code of all four functions shows that the
// compiler knew that no pointer leads to them.
#include "device.h"

struct LARGE_INTEGER { LONGLONG QuadPart; };
struct IO_STATUS_BLOCK { LONG Status; ULONG Information; };
struct OBJECT_STRING { WORD Length, MaximumLength; const char *Buffer; };
struct OBJECT_ATTRIBUTES { void *RootDirectory; OBJECT_STRING *ObjectName; ULONG Attributes; };

/* m_CaptureCommand: the highest byte */
#define CAPTURE_COMMAND_MASK 0xff000000
#define CAPTURE_START 0x21000000
#define CAPTURE_STARTED 0x22000000
#define CAPTURE_STOP 0x23000000
#define CAPTURE_STOPPED 0x24000000
#define CAPTURE_ERROR 0x25000000            /* and in the lower part one of the next two */
#define CAPTURE_ERROR_MEMORY 3
#define CAPTURE_ERROR_FILE 4
#define CAPTURE_PICTURE_READY 0x26000000    /* an image lies in the buffer; it stays until the command is 0 again */
#define CAPTURE_WAIT 0x28000000             /* the game stands still until this is taken back */
#define CAPTURE_READ_FILE 0x29000000        /* the film is over; send the images that were kept in the file */
#define CAPTURE_READING_FILE 0x2a000000
#define CAPTURE_GET_VERSION 0x41000000
#define CAPTURE_VERSION 0x43000000
#define CAPTURE_VERSION_ERROR 0x44000000    /* and 4: such a question is not known */

/* m_CaptureFlags */
#define CAPTURE_IS_RECORDING 0x10
#define CAPTURE_IS_READING 0x20             /* the film is being read back out of the file */

/* What the other computer asks for with CAPTURE_START; it stands in m_pCaptureBuffer. */
struct CAPTUREREQUEST { DWORD Flags, Milliseconds, Unknown8, Unknownc; };         /* Milliseconds: from one image to the next. The last two are kept, but nothing reads them */
#define CAPTURE_REQUEST_SHRINK 0x03         /* halve width and height so often */
#define CAPTURE_REQUEST_32BITS 0x04         /* else 16 bits for a pixel */
#define CAPTURE_REQUEST_INTERVAL 0x70       /* a presentation interval while it records, 1 to 7 (CaptureBeforeSwap); 0: the game's own */
#define CAPTURE_REQUEST_INTERVAL_SHIFT 4
#define CAPTURE_REQUEST_TO_FILE 0x80        /* keep the images on the hard disk first */

#include "pixelcont.h"
#include "state.h"
#include "debug.h"
#include "surface.h"

struct BITMAPINFOHEADER { DWORD biSize; LONG biWidth, biHeight; WORD biPlanes, biBitCount; DWORD biCompression, biSizeImage; LONG biXPelsPerMeter, biYPelsPerMeter; DWORD biClrUsed, biClrImportant; };
#define CAPTURE_COUNT_OFFSET 0x18            // where the number of the image stands in the buffer
#define CAPTURE_HEADER_BYTES 0x40            // where the pixels begin
#define CAPTURE_LARGEST_FILE 0x40000000      // 1 GB
#define CAPTURE_TRIES 10000                  // ours: so many times SendPicture sleeps for a millisecond
#define CAPTURE_FILE_WAIT 1000               // ours: milliseconds
#define WHOLE_SECTORS(bytes) (((bytes) + 511) & ~511)       // files on the hard disk are read and written so
#define MEMORY_D3D_CAPTURE 0xae800000        // for XMemAlloc (state.h): in one piece, so that the chip can draw into it, aligned to 16 KB; ordinary memory otherwise
// For NtCreateFile and NtSetInformationFile, names and numbers of the Windows kernel
#define FileDispositionInformation 13        // delete the file when it is closed
#define OBJ_CASE_INSENSITIVE 0x40
#define FILE_WRITE_ATTRIBUTES 0x00000100
#define DELETE 0x00010000
#define SYNCHRONIZE 0x00100000
#define GENERIC_WRITE 0x40000000
#define GENERIC_READ 0x80000000
#define FILE_SUPERSEDE 0                     // make a new file, instead of an old one if there is one
#define FILE_OPEN 1
#define FILE_SEQUENTIAL_ONLY 0x04
#define FILE_NO_INTERMEDIATE_BUFFERING 0x08  // so everything goes in whole sectors
#define FILE_NON_DIRECTORY_FILE 0x40
#define FILE_BEGIN 0                         // SetFilePointerEx
#define INVALID_HANDLE_VALUE ((void *)-1)
#define WAIT_TIMEOUT 0x102

extern "C" {
__declspec(dllimport) LONG WINAPI NtReadFile(void *File, void *Event, void *ApcRoutine, void *ApcContext, IO_STATUS_BLOCK *IoStatusBlock, void *Buffer, ULONG Length, LARGE_INTEGER *ByteOffset);
__declspec(dllimport) LONG WINAPI NtWriteFile(void *File, void *Event, void *ApcRoutine, void *ApcContext, IO_STATUS_BLOCK *IoStatusBlock, void *Buffer, ULONG Length, LARGE_INTEGER *ByteOffset);
BOOL WINAPI QueryPerformanceCounter(LARGE_INTEGER *pCount);
void WINAPI D3DDevice_BlockUntilIdle();
__declspec(dllimport) LONG WINAPI NtSetInformationFile(void *File, IO_STATUS_BLOCK *IoStatusBlock, void *Information, ULONG Length, int InformationClass);
__declspec(dllimport) LONG WINAPI NtClose(void *Handle);
__declspec(dllimport) LONG WINAPI NtCreateFile(void **File, ULONG DesiredAccess, OBJECT_ATTRIBUTES *Attributes, IO_STATUS_BLOCK *IoStatusBlock, LARGE_INTEGER *AllocationSize, ULONG FileAttributes, ULONG ShareAccess, ULONG CreateDisposition, ULONG CreateOptions);
BOOL WINAPI QueryPerformanceFrequency(LARGE_INTEGER *pFrequency);
BOOL WINAPI GetDiskFreeSpaceExA(const char *pDirectory, LARGE_INTEGER *pFree, LARGE_INTEGER *pTotal, LARGE_INTEGER *pTotalFree);
DWORD WINAPI GetLastError();
DWORD WINAPI WaitForSingleObject(void *Handle, DWORD Milliseconds);
void WINAPI Sleep(DWORD Milliseconds);
BOOL WINAPI SetFilePointerEx(void *File, LARGE_INTEGER Distance, LARGE_INTEGER *pNewPointer, DWORD MoveMethod);
BOOL WINAPI SetEndOfFile(void *File);
int __cdecl sprintf(char *pBuffer, const char *pFormat, ...);
D3DSurface *WINAPI D3DDevice_GetBackBuffer2(INT BackBuffer);
}

namespace D3D {
// The twelve names are ours and were picked for their order: the compiler lays static variables out by a number that it makes from each name, and these names
// give the program's order. So odd words in them (FilmWanted, VersionKind, Word2) mean nothing more than the comment behind each.
static LARGE_INTEGER g_CaptureTicksPerPicture;      // 0x192968: so long from one image to the next, in ticks
static LARGE_INTEGER g_CaptureLastTicks;            // 0x192970: when the last image was taken; 0: none yet
static IO_STATUS_BLOCK g_CaptureIoStatus;           // 0x192978
static LARGE_INTEGER g_CaptureFilmNextPlace;        // 0x192980: where in the file the next image is written or read
static int g_CapturePictureNumber;                  // 0x192988: images taken so far; when they are read back, how many are left
static void *g_CaptureFile;                         // 0x19298c
static DWORD g_CaptureGameInterval;                 // 0x192990: the game's own presentation interval, -1 if it is in force
static DWORD g_CaptureFilmWantedFlags;              // 0x192994: CAPTURE_REQUEST_
static DWORD g_CaptureBytes;                        // 0x192998: of one image with its header
static DWORD g_CaptureVersionKind;                  // 0x19299c: what CAPTURE_GET_VERSION asks for
static DWORD g_CaptureRequestWord3;                 // 0x1929a0: the fourth word of the request; nobody reads it
static DWORD g_CaptureWord2;                        // 0x1929a4: the third; its lowest bit is taken out, else nobody reads it
static char g_CaptureFilePath[] = "\\Device\\Harddisk0\\Partition1\\devkit\\xbmovie.dat";     // 0x32eed0
static OBJECT_STRING g_CaptureFileName = { sizeof(g_CaptureFilePath) - 1, sizeof(g_CaptureFilePath), g_CaptureFilePath };
void WINAPI CopyFiltered(D3DSurface *pTo, D3DBaseTexture *pFrom, float Scale);      // 0x17fcb0

// Fills in the head of a surface with ordinary lines over memory that somebody else owns. pData is the chip's address; it may be NULL if only the sizes are wanted.
void WINAPI InitializeCaptureTexture(DWORD Width, DWORD Height, DWORD Format, D3DSurface *pSurface, void *pData, DWORD Pitch)
{
    PixelJar::EncodeFormat(Width, Height, 1, 1, (D3DFORMAT)Format, Pitch, FALSE, FALSE, &pSurface->Format, &pSurface->Size);
    pSurface->Common = D3DCOMMON_TYPE_SURFACE | 1;
    pSurface->Lock = 0;
    pSurface->Data = (DWORD)pData;
    pSurface->Parent = NULL;
}

// A film may be taken with another presentation interval than the game's. It is set here, for this swap alone; CaptureAfterSwap puts the game's own back.
void WINAPI CaptureBeforeSwap()
{
    if (D3D__pDevice->m_CaptureFlags & CAPTURE_IS_RECORDING) {
        if ((g_CaptureFilmWantedFlags & CAPTURE_REQUEST_INTERVAL) && g_CaptureGameInterval == -1) {
            g_CaptureGameInterval = D3D__RenderState[D3DRS_PRESENTATIONINTERVAL];
            switch ((g_CaptureFilmWantedFlags & CAPTURE_REQUEST_INTERVAL) >> CAPTURE_REQUEST_INTERVAL_SHIFT) {
            case 1: D3D__RenderState[D3DRS_PRESENTATIONINTERVAL] = D3DPRESENT_INTERVAL_ONE; break;
            case 2: D3D__RenderState[D3DRS_PRESENTATIONINTERVAL] = D3DPRESENT_INTERVAL_TWO; break;
            case 3: D3D__RenderState[D3DRS_PRESENTATIONINTERVAL] = D3DPRESENT_INTERVAL_THREE; break;
            case 4: D3D__RenderState[D3DRS_PRESENTATIONINTERVAL] = D3DPRESENT_INTERVAL_IMMEDIATE; break;
            case 5: D3D__RenderState[D3DRS_PRESENTATIONINTERVAL] = D3DPRESENT_INTERVAL_IMMEDIATE | D3DPRESENT_INTERVAL_ONE; break;
            case 6: D3D__RenderState[D3DRS_PRESENTATIONINTERVAL] = D3DPRESENT_INTERVAL_IMMEDIATE | D3DPRESENT_INTERVAL_TWO; break;
            case 7: D3D__RenderState[D3DRS_PRESENTATIONINTERVAL] = D3DPRESENT_INTERVAL_IMMEDIATE | D3DPRESENT_INTERVAL_THREE; break;
            }
        }
    }
}

// Tells the other computer that an image is ready and waits until it has fetched it. The game stands still meanwhile. After about ten seconds it goes on, and a
// recording ends.
__forceinline void SendPicture(CDevice *pDevice)
{
    DWORD Tries;

    pDevice->m_CaptureCommand = CAPTURE_PICTURE_READY;
    for (Tries = 0; pDevice->m_CaptureCommand == CAPTURE_PICTURE_READY; ) {
        Sleep(1);
        if (Tries++ < CAPTURE_TRIES)
            continue;
        pDevice->m_CaptureCommand = 0;
        pDevice->m_CaptureFlags &= ~CAPTURE_IS_RECORDING;
        g_CapturePictureNumber--;
    }
}

// While it records: takes an image, if it is time for one, and sends it to the other computer or into the file. The chip draws the shown buffer into the
// capture buffer, smaller if that was asked for (CopyFiltered in present.cpp).
// While it reads: fetches the next image out of the file and sends it. The number that goes with it counts down; 0 is the last one, or an error.
void WINAPI CapturePicture()
{
    CDevice *pDevice = D3D__pDevice;
    float Scale[4] = { 1.0f, 2.0f, 4.0f, 8.0f };

    if (pDevice->m_CaptureFlags & CAPTURE_IS_READING) {
        DWORD Bytes = WHOLE_SECTORS(g_CaptureBytes);
        LONG Status = NtReadFile(g_CaptureFile, NULL, NULL, NULL, &g_CaptureIoStatus, pDevice->m_pCaptureBuffer, Bytes, &g_CaptureFilmNextPlace);
        int *pCount = (int *)((BYTE *)pDevice->m_pCaptureBuffer + CAPTURE_COUNT_OFFSET);

        if (Status < 0)
            *pCount = 0;
        else {
            if (WaitForSingleObject(g_CaptureFile, CAPTURE_FILE_WAIT) == WAIT_TIMEOUT) {
                DebugPrint("Wait for image read timed-out\n");
                return;
            }
            g_CaptureFilmNextPlace.QuadPart += Bytes;
            *pCount = --g_CapturePictureNumber;
        }
        if (!pDevice->m_CaptureCommand)
            SendPicture(pDevice);
    } else if (pDevice->m_CaptureFlags & CAPTURE_IS_RECORDING) {
        LARGE_INTEGER Now;
        D3DSurface *pBackBuffer;
        D3DSurface Picture;
        DWORD Shift;
        BOOL Is32Bits;

        if (g_CaptureLastTicks.QuadPart) {
            QueryPerformanceCounter(&Now);
            if (Now.QuadPart - g_CaptureLastTicks.QuadPart < g_CaptureTicksPerPicture.QuadPart)
                return;
            g_CaptureLastTicks = Now;
        } else
            QueryPerformanceCounter(&g_CaptureLastTicks);
        // The image before this one must be out of the buffer.
        if (g_CaptureFilmWantedFlags & CAPTURE_REQUEST_TO_FILE) {
            if (WaitForSingleObject(g_CaptureFile, CAPTURE_FILE_WAIT) == WAIT_TIMEOUT) {
                DebugPrint("Wait for image write timed-out\n");
                return;
            }
        }
        pBackBuffer = D3DDevice_GetBackBuffer2(-1);
        Shift = g_CaptureFilmWantedFlags & CAPTURE_REQUEST_SHRINK;
        Is32Bits = g_CaptureFilmWantedFlags & CAPTURE_REQUEST_32BITS;
        InitializeCaptureTexture(PixelJar::GetWidth(pBackBuffer) >> Shift, PixelJar::GetHeight(pBackBuffer) >> Shift, Is32Bits ? D3DFMT_LIN_X8R8G8B8 : D3DFMT_LIN_X1R5G5B5, &Picture, (void *)(((DWORD)pDevice->m_pCaptureBuffer + CAPTURE_HEADER_BYTES) & D3DADDRESS_MASK), 0);
        CopyFiltered(&Picture, (D3DBaseTexture *)pBackBuffer, Scale[Shift]);
        pBackBuffer->Release();
        D3DDevice_BlockUntilIdle();

        // The header: time, ticks in a second, 8 bytes that are left alone, the number.
        LARGE_INTEGER *pTime = (LARGE_INTEGER *)pDevice->m_pCaptureBuffer;

        QueryPerformanceCounter(pTime);
        pTime++;
        QueryPerformanceFrequency(pTime);
        *(int *)(pTime + 2) = g_CapturePictureNumber;
        if (g_CaptureFilmWantedFlags & CAPTURE_REQUEST_TO_FILE) {
            DWORD Bytes = WHOLE_SECTORS(g_CaptureBytes);
            LONG Status = NtWriteFile(g_CaptureFile, NULL, NULL, NULL, &g_CaptureIoStatus, pDevice->m_pCaptureBuffer, Bytes, &g_CaptureFilmNextPlace);

            if (Status >= 0) {
                g_CapturePictureNumber++;
                g_CaptureFilmNextPlace.QuadPart += Bytes;
            }
        } else if (!pDevice->m_CaptureCommand) {
            SendPicture(pDevice);
            g_CapturePictureNumber++;
        }
    }
}

// Carries out what the other computer has asked for, once for each frame. If there is no command, it goes on with the film.
void WINAPI CaptureAfterSwap()
{
    CDevice *pDevice = D3D__pDevice;
    LARGE_INTEGER Frequency;
    OBJECT_ATTRIBUTES WriteAttributes, ReadAttributes;
    D3DSurface Picture;
    BITMAPINFOHEADER Header;
    D3DSurface *pBackBuffer;
    DWORD Shift, Bytes, AllocBytes, AllocAttributes;
    BOOL Is32Bits;
    LONG Status;
    BYTE Delete;

    // The game's own interval, which CaptureBeforeSwap has replaced.
    if (g_CaptureGameInterval != -1 && (pDevice->m_CaptureFlags & CAPTURE_IS_RECORDING)) {
        D3D__RenderState[D3DRS_PRESENTATIONINTERVAL] = g_CaptureGameInterval;
        g_CaptureGameInterval = -1;
    }

    switch (pDevice->m_CaptureCommand & CAPTURE_COMMAND_MASK) {
    case CAPTURE_STOP:
        if ((g_CaptureFilmWantedFlags & CAPTURE_REQUEST_TO_FILE) && g_CaptureFile) {
            Delete = TRUE;
            NtSetInformationFile(g_CaptureFile, &g_CaptureIoStatus, &Delete, sizeof(Delete), FileDispositionInformation);
            NtClose(g_CaptureFile);
            g_CaptureFile = NULL;
        }
        pDevice->m_CaptureFlags &= ~(CAPTURE_IS_RECORDING | CAPTURE_IS_READING);
        pDevice->m_CaptureCommand = CAPTURE_STOPPED;
        if (pDevice->m_pCaptureBuffer)
            XMemFree(pDevice->m_pCaptureBuffer, MEMORY_D3D_PICTURE_FREE);
        pDevice->m_pCaptureBuffer = NULL;
        break;

    case CAPTURE_START: {                   // buffer in: the request; buffer out: a new one with the BITMAPINFOHEADER of the images
        CAPTUREREQUEST *pRequest = (CAPTUREREQUEST *)pDevice->m_pCaptureBuffer;
        DWORD Milliseconds = pRequest->Milliseconds;

        g_CaptureFilmWantedFlags = pRequest->Flags;
        g_CaptureWord2 = pRequest->Unknown8;
        g_CaptureRequestWord3 = pRequest->Unknownc;
        g_CaptureGameInterval = -1;
        QueryPerformanceFrequency(&Frequency);
        g_CaptureTicksPerPicture.QuadPart = Milliseconds * Frequency.QuadPart / 1000;
        g_CaptureLastTicks.QuadPart = 0;

        pBackBuffer = D3DDevice_GetBackBuffer2(-1);
        Shift = g_CaptureFilmWantedFlags & CAPTURE_REQUEST_SHRINK;
        Is32Bits = g_CaptureFilmWantedFlags & CAPTURE_REQUEST_32BITS;
        InitializeCaptureTexture(PixelJar::GetWidth(pBackBuffer) >> Shift, PixelJar::GetHeight(pBackBuffer) >> Shift, Is32Bits ? D3DFMT_LIN_X8R8G8B8 : D3DFMT_LIN_X1R5G5B5, &Picture, NULL, 0);
        Bytes = PixelJar::GetHeight(&Picture) * PixelJar::GetPitch(&Picture) + CAPTURE_HEADER_BYTES;

        Header.biSize = sizeof(Header);
        Header.biWidth = PixelJar::GetWidth(&Picture);
        Header.biHeight = PixelJar::GetHeight(&Picture);
        Header.biPlanes = 1;
        Header.biBitCount = Is32Bits ? 24 : 16;         // 24, though a pixel takes 32 bits here
        Header.biCompression = 0;
        Header.biSizeImage = Bytes;
        g_CaptureBytes = Bytes;
        Header.biXPelsPerMeter = 0;
        Header.biYPelsPerMeter = 0;
        Header.biClrUsed = 0;
        Header.biClrImportant = PixelJar::GetPitch(&Picture);       // not what the field is for; presumably the other side learns the pitch by it
        pBackBuffer->Release();

        // The program shows that something was asked here whose two ways came to the same number: the size was worked out in front of the question, the
        // registers were given with it, and then it fell away.
        // What was asked cannot be seen. The question about the file is made up by us, for the compiler.
        AllocBytes = WHOLE_SECTORS(Bytes);
        if (g_CaptureFilmWantedFlags & CAPTURE_REQUEST_TO_FILE)
            AllocAttributes = MEMORY_D3D_CAPTURE;
        else
            AllocAttributes = MEMORY_D3D_CAPTURE;
        pDevice->m_pCaptureBuffer = XMemAlloc(AllocBytes, AllocAttributes);
        if (!pDevice->m_pCaptureBuffer) {
            pDevice->m_CaptureCommand = CAPTURE_ERROR | CAPTURE_ERROR_MEMORY;
            return;
        }
        memcpy(pDevice->m_pCaptureBuffer, &Header, sizeof(Header));

        if (g_CaptureFilmWantedFlags & CAPTURE_REQUEST_TO_FILE) {
            // The file gets all the room there is on the drive, up to 1 GB, at once.
            LARGE_INTEGER Size;

            g_CaptureFile = INVALID_HANDLE_VALUE;
            if (!GetDiskFreeSpaceExA("t:", &Size, NULL, NULL))
                DebugPrint("GetDiskFreeSpaceEx failed with %08x\n", GetLastError());
            if (Size.QuadPart > CAPTURE_LARGEST_FILE)
                Size.QuadPart = CAPTURE_LARGEST_FILE;
            WriteAttributes.RootDirectory = NULL;
            WriteAttributes.Attributes = OBJ_CASE_INSENSITIVE;
            WriteAttributes.ObjectName = &g_CaptureFileName;
            Status = NtCreateFile(&g_CaptureFile, GENERIC_WRITE | SYNCHRONIZE | FILE_WRITE_ATTRIBUTES, &WriteAttributes, &g_CaptureIoStatus, &Size, 0, 0, FILE_SUPERSEDE,
                                  FILE_NON_DIRECTORY_FILE | FILE_NO_INTERMEDIATE_BUFFERING);
            if (Status < 0) {
                DebugPrint("createfile error - st=%08x\n", Status);
                pDevice->m_CaptureCommand = CAPTURE_ERROR | CAPTURE_ERROR_FILE;
                return;
            }
            g_CaptureFilmNextPlace.QuadPart = 0;
            SetFilePointerEx(g_CaptureFile, Size, NULL, FILE_BEGIN);
            SetEndOfFile(g_CaptureFile);
            SetFilePointerEx(g_CaptureFile, g_CaptureFilmNextPlace, NULL, FILE_BEGIN);
        }
        g_CapturePictureNumber = 0;
        pDevice->m_CaptureFlags |= CAPTURE_IS_RECORDING;
        pDevice->m_CaptureCommand = CAPTURE_STARTED;
        break;
    }

    case CAPTURE_WAIT:
        while (pDevice->m_CaptureCommand)
            Sleep(1);
        /* fall through */
    case 0:
        CapturePicture();
        break;

    case CAPTURE_GET_VERSION: {
        DWORD *p = (DWORD *)pDevice->m_pCaptureBuffer;

        g_CaptureVersionKind = p[0];
        switch (g_CaptureVersionKind) {
        case 1:                             // the version of the library, as text; the second word says where to
            sprintf((char *)p[1], "%s:%s", "1.00.5849.1", "Release");
            pDevice->m_CaptureCommand = CAPTURE_VERSION;
            break;
        default:
            pDevice->m_CaptureCommand = CAPTURE_VERSION_ERROR | 4;
            break;
        }
        break;
    }

    case CAPTURE_READ_FILE: {               // from now on CapturePicture reads. The file is opened again, for reading
        pDevice->m_CaptureFlags = (pDevice->m_CaptureFlags & ~CAPTURE_IS_RECORDING) | CAPTURE_IS_READING;
        if (WaitForSingleObject(g_CaptureFile, CAPTURE_FILE_WAIT) == WAIT_TIMEOUT) {
            DebugPrint("Wait for image write timed-out\n");
            if (g_CapturePictureNumber > 0)
                g_CapturePictureNumber--;
        }
        g_CaptureWord2 &= ~1;
        NtClose(g_CaptureFile);
        g_CaptureFile = INVALID_HANDLE_VALUE;
        ReadAttributes.RootDirectory = NULL;
        ReadAttributes.Attributes = OBJ_CASE_INSENSITIVE;
        ReadAttributes.ObjectName = &g_CaptureFileName;
        Status = NtCreateFile(&g_CaptureFile, GENERIC_READ | SYNCHRONIZE | DELETE, &ReadAttributes, &g_CaptureIoStatus, NULL, 0, 0, FILE_OPEN,
                              FILE_NO_INTERMEDIATE_BUFFERING | FILE_SEQUENTIAL_ONLY);
        if (Status < 0) {
            DebugPrint("Unable to re-open movie cache file, status=%08x\n", Status);
            pDevice->m_CaptureCommand = CAPTURE_ERROR | CAPTURE_ERROR_FILE;
            return;
        }
        g_CaptureFilmNextPlace.QuadPart = 0;
        pDevice->m_CaptureCommand = CAPTURE_READING_FILE;
        break;
    }
    }
}
}
