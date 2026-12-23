#pragma once
// Only the Windows build includes this file. No volume enumeration,
// BootOrder changes, signature overrides, or alternate loader paths.
static EFI_GUID imageId=EFI_LOADED_IMAGE_PROTOCOL_GUID;
static EFI_GUID pathId=EFI_DEVICE_PATH_PROTOCOL_GUID;
static const CHAR16 sourceName[]=L"\\EFI\\550W\\550W.efi";
static const CHAR16 targetName[]=L"\\EFI\\Microsoft\\Boot\\bootmgfw.efi";

static unsigned lengthOf(const UINT8 *p) { return p[2] + 256u*p[3]; }
static int isEnd(const UINT8 *p) {
    return p[0]==0x7f && p[1]==0xff && lengthOf(p)==4;
}
static unsigned fold(unsigned c) { return c>='a' && c<='z' ? c-32 : c; }

// Refuse to chain from another location, including the target itself.
static int sourceOK(const UINT8 *p) {
    if (!p || p[0]!=4 || p[1]!=4 || lengthOf(p)!=4+sizeof(sourceName)) return 0;
    for (unsigned i=0; i<sizeof(sourceName)/2; i++) {
        if (fold(p[4+2*i]+256u*p[5+2*i])!=fold(sourceName[i])) return 0;
    }
    return isEnd(p+4+sizeof(sourceName));
}

static EFI_STATUS prepare(EFI_BOOT_SERVICES *bs, EFI_HANDLE self, EFI_HANDLE *child) {
    EFI_LOADED_IMAGE_PROTOCOL *li=NULL;
    *child=NULL;
    EFI_STATUS rc=bs->HandleProtocol(self,&imageId,(void **)&li);
    if (EFI_ERROR(rc)) return rc;
    if (!li || !li->DeviceHandle || !sourceOK((const UINT8 *)li->FilePath))
        return EFI_UNSUPPORTED;
    UINT8 *dev=NULL;
    rc=bs->HandleProtocol(li->DeviceHandle,&pathId,(void **)&dev);
    if (EFI_ERROR(rc) || !dev) return EFI_NOT_FOUND;
    UINTN n=0;
    while (n<=4092 && dev[n]!=0x7f) {
        UINTN size=lengthOf(dev+n);
        if (size<4 || size>4092-n) return EFI_UNSUPPORTED;
        n+=size;
    }
    if (!n || n>4092 || !isEnd(dev+n)) return EFI_UNSUPPORTED;
    UINT8 *path=NULL;
    rc=bs->AllocatePool(EfiLoaderData,n+sizeof(targetName)+8,(void **)&path);
    if (EFI_ERROR(rc)) return rc;
    bs->CopyMem(path,dev,n);
    UINT8 *file=path+n;
    file[0]=4; file[1]=4; file[2]=4+sizeof(targetName); file[3]=0;
    bs->CopyMem(file+4,(void *)targetName,sizeof(targetName));
    bs->CopyMem(file+4+sizeof(targetName),dev+n,4);
    rc=bs->LoadImage(FALSE,self,(EFI_DEVICE_PATH_PROTOCOL *)path,NULL,0,child);
    bs->FreePool(path);
    if (rc!=EFI_SUCCESS || !*child) {
        if (rc==EFI_SECURITY_VIOLATION && *child) bs->UnloadImage(*child);
        *child=NULL;
        return EFI_ERROR(rc) ? rc : EFI_ABORTED;
    }
    return EFI_SUCCESS;
}

typedef struct Logo Logo;
struct Logo {
    EFI_STATUS (EFIAPI *set)(Logo *,EFI_GRAPHICS_OUTPUT_BLT_PIXEL *,UINTN,UINTN,UINTN,UINTN);
};
static EFI_GUID logoId={0xcdea2bd3,0xfc25,0x4c1c,{0xb9,0x7c,0xb3,0x11,0x86,0x06,0x49,0x90}};

static Logo *publish(EFI_BOOT_SERVICES *bs, Box v, uint32_t *pixels) {
    Logo *logo=NULL;
    if (!pixels || EFI_ERROR(bs->LocateProtocol(&logoId,NULL,(void **)&logo)) ||
        !logo || !logo->set) return NULL;
    return logo->set(logo,(void *)pixels,v.x,v.y,v.w,v.h)==EFI_SUCCESS ? logo : NULL;
}
