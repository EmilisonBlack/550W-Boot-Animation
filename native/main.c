#include <efi.h>
#include <x86intrin.h>
#include "render.h"
#ifdef WINDOWS_HANDOFF
#include "handoff.h"
#endif

static EFI_BOOT_SERVICES *bs;
static EFI_SIMPLE_TEXT_OUT_PROTOCOL *con;
static EFI_SIMPLE_TEXT_IN_PROTOCOL *keys;
static int skip;

static void say(CHAR16 *line) { con->OutputString(con,line); }
static void number(UINT64 n) {
    CHAR16 buf[24]={0};
    int i=23;
    do { buf[--i]=L'0'+n%10; n/=10; } while(n);
    say(buf+i);
}
static int escaped(void) {
    EFI_INPUT_KEY key;
    if (!skip && keys && !EFI_ERROR(keys->ReadKeyStroke(keys,&key)) &&
        (key.ScanCode==SCAN_ESC || key.UnicodeChar==27)) skip=1;
    return skip;
}
static void ok(CHAR16 *line) {
    if (escaped()) return;
    con->SetAttribute(con,10);
    say(L"[ OK ]  ");
    con->SetAttribute(con,7);
    say(line);
    say(L"\r\n");
    bs->Stall(23500);
}
#include "inventory.h"

static uint64_t ticks;
static uint64_t elapsed(uint64_t start) { return (__rdtsc()-start)/ticks; }
static Box view;
static uint32_t *pixels;

// Keep the firmware's active graphics mode. Letterbox, never stretch the logo.
static int play(EFI_SYSTEM_TABLE *st) {
    EFI_GUID gopId=EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID;
    EFI_GRAPHICS_OUTPUT_PROTOCOL *g=NULL;
    if (EFI_ERROR(bs->HandleProtocol(st->ConsoleOutHandle,&gopId,(void **)&g)) &&
        EFI_ERROR(bs->LocateProtocol(&gopId,NULL,(void **)&g))) return 0;
    if (!g || !g->Mode || !g->Mode->Info || !g->Blt) return 0;
    unsigned w=g->Mode->Info->HorizontalResolution, h=g->Mode->Info->VerticalResolution;
    if (w<640 || h<400 || w>16384 || h>16384) return 0;
    view=viewport(w,h);
    UINTN bytes=view.w*view.h*4;
    if (EFI_ERROR(bs->AllocatePool(EfiLoaderData,bytes,(void **)&pixels))) return 0;
    bs->SetMem(pixels,bytes,0);
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL black={0};
    if (EFI_ERROR(g->Blt(g,&black,EfiBltVideoFill,0,0,0,0,w,h,0))) return 0;
    bs->Stall(150000);
    uint64_t start=__rdtsc();
    unsigned prev=0;
    int full=0;
    for (unsigned iteration=0; iteration<10000 && prev<FRAMES; iteration++) {
        if (escaped()) return 0;
        uint64_t ms=elapsed(start);
        unsigned now=ms>=2500 ? FRAMES : (unsigned)(ms*60/1000)+1;
        if (now<=prev) { bs->Stall(500); continue; }
        Box d=advance(&artwork,view,pixels,prev,now);
        prev=now;
        if (!d.w) continue;
        if (!full && EFI_ERROR(g->Blt(g,(void *)pixels,EfiBltBufferToVideo,
                d.x,d.y,view.x+d.x,view.y+d.y,d.w,d.h,view.w*4))) full=1;
        if (full && EFI_ERROR(g->Blt(g,(void *)pixels,EfiBltBufferToVideo,
                0,0,view.x,view.y,view.w,view.h,view.w*4))) return 0;
    }
    return prev==FRAMES;
}

static EFI_STATUS report(CHAR16 *line, EFI_STATUS rc) {
    con->SetAttribute(con,7);
    con->ClearScreen(con);
    say(line);
    say(L"\r\nEFI status (low 16 bits): ");
    number(rc & 65535);
    say(L"\r\nReturning to firmware.\r\n");
    bs->Stall(3500000);
    return rc;
}

EFI_STATUS EFIAPI efi_main(EFI_HANDLE self, EFI_SYSTEM_TABLE *st) {
    bs=st->BootServices;
    con=st->ConOut;
    keys=st->ConIn;
    if (!con || !con->Mode) return EFI_UNSUPPORTED;
#ifdef WINDOWS_HANDOFF
    EFI_HANDLE child=NULL;
    EFI_STATUS rc=prepare(bs,self,&child);
    if (rc!=EFI_SUCCESS)
        return report(L"Check 550W location and Windows Boot Manager on this partition.",rc);
#else
    (void)self;
#endif
    int cursor=con->Mode->CursorVisible, attr=con->Mode->Attribute;
    con->SetAttribute(con,7);
    con->ClearScreen(con);
    con->EnableCursor(con,FALSE);
#ifdef WINDOWS_HANDOFF
    say(L"550W / Windows     ESC skips animation\r\n");
#else
    say(L"550W / Preview     ESC returns to firmware\r\n");
#endif
    uint64_t base=__rdtsc();
    bs->Stall(50000);
    ticks=(__rdtsc()-base)/50;
    int shown=0;
    if (ticks>=10000 && ticks<=20000000 &&
        valid(&artwork,(uintptr_t)artwork_end-(uintptr_t)&artwork)) {
        uint64_t start=__rdtsc();
        ok(L"TSC calibrated against UEFI Stall");
        if (inventory()) {
            for (int i=0; i<260 && elapsed(start)<2600 && !escaped(); i++)
                bs->Stall(10000);
            if (!escaped()) shown=play(st);
        } else if (!skip) {
            say(L"RAM sample failed or unavailable. Skipping animation.\r\n");
            bs->Stall(1200000);
        }
    }
#ifdef WINDOWS_HANDOFF
    // Cosmetic failures must not block the already loaded Windows manager.
    Logo *logo=shown ? publish(bs,view,pixels) : NULL;
    rc=bs->StartImage(child,NULL,NULL);
    // If Windows returned, relinquish the logo before releasing its buffer.
    Logo *current=NULL;
    if (logo && !EFI_ERROR(bs->LocateProtocol(&logoId,NULL,(void **)&current)) && current==logo)
        logo->set(logo,NULL,0,0,0,0);
#else
    for (int i=0; shown && i<40 && !escaped(); i++) bs->Stall(50000);
#endif
    if (pixels) bs->FreePool(pixels);
    con->SetAttribute(con,attr);
    con->EnableCursor(con,cursor);
#ifdef WINDOWS_HANDOFF
    return report(L"Windows Boot Manager returned.",rc);
#else
    if (!shown && !skip) return report(L"Preview unavailable. Check GOP, timing and data.",EFI_UNSUPPORTED);
    con->ClearScreen(con);
    return EFI_SUCCESS;
#endif
}
