// Host-only tests. These callbacks use memory, never host disks or firmware.
#include <efi.h>
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "render.h"
#include "handoff.h"

static EFI_BOOT_SERVICES fake;
static EFI_LOADED_IMAGE_PROTOCOL image;
static UINT8 source[4+sizeof(sourceName)+4];
static UINT8 device[]={1,1,6,0,0,2,0x7f,0xff,4,0};
static int app,volume,manager,loads,unloads;
static EFI_STATUS verdict;

static EFI_STATUS EFIAPI handle(EFI_HANDLE h, EFI_GUID *id, void **out) {
    if (id==&imageId && h==&app) *out=&image;
    else if (id==&pathId && h==&volume) *out=device;
    else return EFI_NOT_FOUND;
    return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI alloc(EFI_MEMORY_TYPE type, UINTN n, void **p) {
    assert(type==EfiLoaderData);
    *p=malloc(n);
    return *p ? EFI_SUCCESS : EFI_OUT_OF_RESOURCES;
}
static EFI_STATUS EFIAPI release(void *p) { free(p); return EFI_SUCCESS; }
static void EFIAPI copy(void *out, void *in, UINTN size) { memcpy(out,in,size); }
static EFI_STATUS EFIAPI load(BOOLEAN boot, EFI_HANDLE parent, EFI_DEVICE_PATH_PROTOCOL *path,
                               void *buffer, UINTN bytes, EFI_HANDLE *out) {
    const UINT8 *p=(void *)path;
    loads++;
    assert(!boot && parent==&app && !buffer && !bytes);
    assert(!memcmp(p,device,6) && p[6]==4 && p[7]==4);
    assert(lengthOf(p+6)==4+sizeof(targetName));
    assert(!memcmp(p+10,L"\\EFI\\Microsoft\\Boot\\bootmgfw.efi",sizeof(targetName)));
    assert(isEnd(p+10+sizeof(targetName)));
    if (verdict!=EFI_NOT_FOUND) *out=&manager;
    return verdict;
}
static EFI_STATUS EFIAPI unload(EFI_HANDLE h) {
    assert(h==&manager);
    unloads++;
    return EFI_SUCCESS;
}
static void test_paths(void) {
    fake.HandleProtocol=handle; fake.AllocatePool=alloc; fake.FreePool=release;
    fake.CopyMem=copy; fake.LoadImage=load; fake.UnloadImage=unload;
    image.DeviceHandle=&volume;
    image.FilePath=(void *)source;
    EFI_HANDLE child=NULL;
    assert(prepare(&fake,&app,&child)==EFI_UNSUPPORTED && !loads && !child);
    source[0]=4; source[1]=4; source[2]=sizeof(sourceName)+4;
    memcpy(source+4,sourceName,sizeof(sourceName));
    memcpy(source+4+sizeof(sourceName),device+6,4);
    source[6]='e';
    assert(sourceOK(source));
    source[6]='x';
    assert(prepare(&fake,&app,&child)==EFI_UNSUPPORTED && !loads);
    source[6]='E';
    device[2]=0;
    assert(prepare(&fake,&app,&child)==EFI_UNSUPPORTED && !loads);
    device[2]=6;
    verdict=EFI_NOT_FOUND;
    assert(prepare(&fake,&app,&child)==EFI_NOT_FOUND && !child);
    verdict=EFI_SECURITY_VIOLATION;
    assert(prepare(&fake,&app,&child)==verdict && !child && unloads==1);
    verdict=EFI_SUCCESS;
    assert(prepare(&fake,&app,&child)==EFI_SUCCESS && child==&manager && loads==3);
    puts("PASS source location, device path, missing target, policy refusal, same device");
}

int main(void) {
    test_paths();
    size_t bytes=(uintptr_t)artwork_end-(uintptr_t)&artwork;
    assert(valid(&artwork,bytes) && !valid(&artwork,bytes-1));
    Art *bad=malloc(bytes);
    assert(bad);
    memcpy(bad,&artwork,bytes);
    bad->points[0].b^=1;
    assert(!valid(bad,bytes));
    free(bad);
    static const unsigned modes[][2]={
        {640,400},{800,600},{1024,768},{1366,768},{1920,1080},{2560,1600},{3840,2160}
    };
    uint32_t *original=calloc(WIDTH*HEIGHT,4);
    assert(original);
    for (unsigned i=0; i<artwork.count; i++) {
        const Point *p=artwork.points+i;
        original[p->index]=p->b | (p->g<<8) | (p->r<<16);
    }
    for (unsigned i=0;i<sizeof(modes)/sizeof(*modes);i++) {
        unsigned w=modes[i][0],h=modes[i][1];
        Box v=viewport(w,h);
        assert(v.w*5==v.h*8 && v.w<=w && v.h<=h && v.w<=WIDTH);
        assert(v.x==(w-v.w)/2 && v.y==(h-v.h)/2);
        uint32_t *out=calloc(v.w*v.h,4), *single=calloc(v.w*v.h,4);
        assert(out && single);
        unsigned step=i%2 ? 1 : 13;
        for (unsigned j=0;j<FRAMES;j+=step) {
            unsigned end=(j+step>FRAMES) ? FRAMES : j+step;
            Box d=advance(&artwork,v,out,j,end);
            assert(d.x+d.w<=v.w && d.y+d.h<=v.h);
            if (j<75 && end>=75) {
                advance(&artwork,v,single,0,end);
                assert(!memcmp(single,out,v.w*v.h*4));
            }
        }
        for (unsigned y=0;y<v.h;y++)
            for (unsigned x=0;x<v.w;x++)
                assert(out[y*v.w+x]==original[(y*HEIGHT/v.h)*WIDTH+x*WIDTH/v.w]);
        printf("PASS %ux%u -> %ux%u\n",w,h,v.w,v.h);
        free(out); free(single);
    }
    free(original);
    return 0;
}
