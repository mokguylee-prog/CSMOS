#ifndef CSMOS_UEFI_EFI_H
#define CSMOS_UEFI_EFI_H

#include <stdint.h>

typedef uint64_t UINT64;
typedef uint32_t UINT32;
typedef uint16_t UINT16;
typedef uint8_t  UINT8;
typedef uint16_t CHAR16;
typedef UINT64   UINTN;
typedef UINT64   EFI_PHYSICAL_ADDRESS;
typedef UINTN    EFI_STATUS;
typedef void    *EFI_HANDLE;
typedef void    *EFI_EVENT;

#define EFI_SUCCESS            0UL
#define EFI_ERR(x)             (1UL << 63 | (UINTN)(x))
#define EFI_LOAD_ERROR         EFI_ERR(1)
#define EFI_INVALID_PARAMETER  EFI_ERR(2)
#define EFI_NOT_FOUND          EFI_ERR(14)
#define EFI_BUFFER_TOO_SMALL   EFI_ERR(5)

typedef struct {
    UINT32 Data1;
    UINT16 Data2;
    UINT16 Data3;
    UINT8  Data4[8];
} EFI_GUID;

typedef struct {
    UINT64 Signature;
    UINT32 Revision;
    UINT32 HeaderSize;
    UINT32 CRC32;
    UINT32 Reserved;
} EFI_TABLE_HEADER;

typedef UINT32 EFI_MEMORY_TYPE;
enum {
    EfiReservedMemoryType,
    EfiLoaderCode,
    EfiLoaderData,
    EfiBootServicesCode,
    EfiBootServicesData,
    EfiRuntimeServicesCode,
    EfiRuntimeServicesData,
    EfiConventionalMemory,
    EfiUnusableMemory,
    EfiACPIReclaimMemory,
    EfiACPIMemoryNVS,
    EfiMemoryMappedIO,
};

typedef struct {
    UINT32               Type;
    EFI_PHYSICAL_ADDRESS PhysicalStart;
    UINT64               VirtualStart;
    UINT64               NumberOfPages;
    UINT64               Attribute;
} EFI_MEMORY_DESCRIPTOR;

#define EFI_PAGE_SIZE 4096ULL
#define EFI_SIZE_TO_PAGES(s) (((s) + EFI_PAGE_SIZE - 1) / EFI_PAGE_SIZE)
#define EFI_PAGES_TO_SIZE(n) ((UINTN)(n) * EFI_PAGE_SIZE)

typedef struct EFI_BOOT_SERVICES EFI_BOOT_SERVICES;
typedef struct EFI_RUNTIME_SERVICES EFI_RUNTIME_SERVICES;

typedef EFI_STATUS (*EFI_ALLOCATE_PAGES)(
    UINT32 Type, UINT32 MemoryType, UINTN Pages,
    EFI_PHYSICAL_ADDRESS *Memory);

typedef EFI_STATUS (*EFI_EXIT_BOOT_SERVICES_FN)(
    EFI_HANDLE ImageHandle, UINTN MapKey);

typedef EFI_STATUS (*EFI_GET_MEMORY_MAP_FN)(
    UINTN *Size, EFI_MEMORY_DESCRIPTOR *Map,
    UINTN *MapKey, UINTN *DescSize, UINT32 *DescVer);

typedef EFI_STATUS (*EFI_HANDLE_PROTOCOL_FN)(
    EFI_HANDLE Handle, EFI_GUID *Protocol, void **Interface);

struct EFI_BOOT_SERVICES {
    EFI_TABLE_HEADER           Hdr;
    void                      *RaiseTPL;
    void                      *RestoreTPL;
    EFI_ALLOCATE_PAGES         AllocatePages;
    void                      *FreePages;
    void                      *AllocatePool;
    void                      *FreePool;
    void                      *CreateEvent;
    void                      *SetTimer;
    void                      *WaitForEvent;
    void                      *SignalEvent;
    void                      *CloseEvent;
    void                      *CheckEvent;
    void                      *InstallProtocolInterface;
    void                      *ReinstallProtocolInterface;
    void                      *UninstallProtocolInterface;
    EFI_HANDLE_PROTOCOL_FN     HandleProtocol;
    void                      *Reserved;
    void                      *SetWatchdogTimer;
    void                      *Stall;
    void                      *SetWatchdogTimer2;
    void                      *ConnectController;
    void                      *DisconnectController;
    EFI_EXIT_BOOT_SERVICES_FN  ExitBootServices;
    EFI_GET_MEMORY_MAP_FN      GetMemoryMap;
    void                      *OpenProtocol;
    void                      *CloseProtocol;
    void                      *OpenProtocolInformation;
    void                      *ProtocolsPerHandle;
    void                      *LocateHandleBuffer;
    void                      *LocateProtocol;
    void                      *InstallMultipleProtocolInterfaces;
    void                      *UninstallMultipleProtocolInterfaces;
    void                      *CalculateCrc32;
    void                      *CopyMem;
    void                      *SetMem;
    void                      *CreateEventEx;
};

struct EFI_RUNTIME_SERVICES {
    EFI_TABLE_HEADER Hdr;
    void *GetTime;
    void *SetTime;
    void *GetWakeupTime;
    void *SetWakeupTime;
    void *SetVirtualAddressMap;
    void *ConvertPointer;
};

typedef struct {
    void     *Reset;
    void     *ReadKeyStroke;
    EFI_EVENT WaitForKey;
} EFI_SIMPLE_TEXT_INPUT_PROTOCOL;

typedef struct {
    void     *Reset;
    EFI_STATUS (*OutputString)(void *This, CHAR16 *String);
    void     *TestString;
    void     *QueryMode;
    void     *SetMode;
    void     *SetAttribute;
    void     *ClearScreen;
    void     *SetCursorPosition;
    void     *EnableCursor;
} EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL;

typedef struct {
    EFI_GUID VendorGuid;
    void    *VendorTable;
} EFI_CONFIGURATION_TABLE;

typedef struct {
    EFI_TABLE_HEADER                   Hdr;
    CHAR16                            *FirmwareVendor;
    UINT32                             FirmwareRevision;
    EFI_HANDLE                         ConsoleInHandle;
    EFI_SIMPLE_TEXT_INPUT_PROTOCOL    *ConIn;
    EFI_HANDLE                         ConsoleOutHandle;
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL   *ConOut;
    EFI_HANDLE                         StandardErrorHandle;
    void                              *StdErr;
    EFI_RUNTIME_SERVICES              *RuntimeServices;
    EFI_BOOT_SERVICES                 *BootServices;
    UINTN                              NumberOfTableEntries;
    EFI_CONFIGURATION_TABLE           *ConfigurationTable;
} EFI_SYSTEM_TABLE;

#define EFI_LOADED_IMAGE_PROTOCOL_GUID \
    {0x5B1B31A1, 0x9562, 0x11D2, {0x8E,0x3F,0x00,0xA0,0xC9,0x69,0x72,0x3B}}

typedef struct {
    UINT32     Revision;
    EFI_HANDLE ParentHandle;
    void      *SystemTable2;
    EFI_HANDLE DeviceHandle;
    void      *FilePath;
    void      *Reserved;
    UINT32     LoadOptionsSize;
    void      *LoadOptions;
    void      *ImageBase;
    UINT64     ImageSize;
    UINT32     ImageCodeType;
    UINT32     ImageDataType;
    EFI_STATUS (*Unload)(EFI_HANDLE);
} EFI_LOADED_IMAGE_PROTOCOL;

#define EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID \
    {0x0964E5B22, 0x6459, 0x11D2, {0x8E,0x39,0x00,0xA0,0xC9,0x69,0x72,0x3B}}

typedef struct {
    UINT64     Revision;
    EFI_STATUS (*OpenVolume)(void *This, void **Root);
} EFI_SIMPLE_FILE_SYSTEM_PROTOCOL;

#define EFI_FILE_PROTOCOL_GUID \
    {0x0955E5B22, 0xD3A6, 0x44DC, {0xA3,0x1E,0xFB,0x2E,0xFA,0x78,0xF7,0x8A}}

typedef EFI_STATUS (*EFI_FILE_SET_POSITION)(void *This, UINT64 Position);
typedef EFI_STATUS (*EFI_FILE_GET_POSITION)(void *This, UINT64 *Position);
typedef EFI_STATUS (*EFI_FILE_GET_INFO)(void *This, EFI_GUID *InfoType, UINTN *BufSize, void *Buf);

typedef struct {
    UINT64                Revision;
    EFI_STATUS (*Open)   (void *This, void **NewHandle, CHAR16 *Name,
                          UINT64 OpenMode, UINT64 Attributes);
    EFI_STATUS (*Close)  (void *This);
    void                 *Delete;
    EFI_STATUS (*Read)   (void *This, UINTN *BufferSize, void *Buffer);
    void                 *Write;
    EFI_FILE_GET_POSITION GetPosition;
    EFI_FILE_SET_POSITION SetPosition;
    EFI_FILE_GET_INFO     GetInfo;
    void                 *SetInfo;
    void                 *Flush;
} EFI_FILE_PROTOCOL;

#define EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID \
    {0x9042A9DE, 0x23DC, 0x4A38, {0x96,0xFB,0x7A,0xDE,0xD0,0x80,0x51,0x6A}}

typedef struct {
    UINT32 MaxMode;
    UINT32 Mode;
    void  *Info;
    UINTN  SizeOfInfo;
    UINT64 FrameBufferBase;
    UINT64 FrameBufferSize;
} EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE;

typedef struct {
    UINT32                              Version;
    UINT32                              HorizontalResolution;
    UINT32                              VerticalResolution;
    UINT32                              PixelFormat;
    void                               *PixelInformation;
    UINT32                              PixelsPerScanLine;
} EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE_INFO;

typedef struct {
    UINT32                                Revision;
    void                                 *QueryMode;
    void                                 *SetMode;
    void                                 *SetMode2;
    EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE    *Mode;
} EFI_GRAPHICS_OUTPUT_PROTOCOL;

#define ACPI_TABLE_GUID \
    {0xEB9D2D30, 0x2D88, 0x11D3, {0x9A,0x16,0x00,0x90,0x27,0x3F,0xC1,0x4D}}

#endif
