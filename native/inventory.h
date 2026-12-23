#include <efipciio.h>
#include <cpuid.h>
static int inventory(void){
 unsigned a,b,c,d;
 CHAR16 cpu[52]={0};
 if(__get_cpuid_max(0x80000000,0)>=0x80000004){
  for(int i=0;i<3;i++){
   __cpuid(0x80000002+i,a,b,c,d);
   unsigned v[]={a,b,c,d};
   for(int j=0;j<16;j++)cpu[16*i+j]=((unsigned char*)v)[j];
  }
  ok(cpu);
  if(__get_cpuid(1,&a,&b,&c,&d)){
   if(d & bit_SSE2)ok(L"CPU feature   SSE2");
   if(c & bit_SSE4_2)ok(L"CPU feature   SSE4.2");
   if(c & bit_AES)ok(L"CPU feature   AES-NI");
  }
 }
 if(__get_cpuid(1,&a,&b,&c,&d)){
  if(c&bit_FMA)ok(L"CPU feature   FMA");
  if(c&bit_AVX)ok(L"CPU feature   AVX");
  if(c&bit_RDRND)ok(L"CPU feature   RDRAND");
  if(c&bit_POPCNT)ok(L"CPU feature   POPCNT");
  if(c&bit_SSSE3)ok(L"CPU feature   SSSE3");
  if(c&bit_SSE4_1)ok(L"CPU feature   SSE4.1");
 }
 if(__get_cpuid_count(7,0,&a,&b,&c,&d)){
  if(b&bit_AVX2)ok(L"CPU feature   AVX2");
  if(b&bit_BMI)ok(L"CPU feature   BMI1");
  if(b&bit_BMI2)ok(L"CPU feature   BMI2");
  if(b&bit_RDSEED)ok(L"CPU feature   RDSEED");
  if(b&bit_SHA)ok(L"CPU feature   SHA extensions");
 }
 if(__get_cpuid_max(0x80000000,0)>=0x8000001d){
  for(unsigned j=0;j<8;j++){
   __cpuid_count(0x8000001d,j,a,b,c,d);
   if(!(a&31))break;
   UINT64 bytes=(1ULL+(b&4095))*(1+((b>>12)&1023))*(1+(b>>22))*(1ULL+c);
   say(L"  Cache L");number((a>>5)&7);say(L"   ");number(bytes/1024);say(L" KiB\r\n");
  }
 }
 EFI_GUID pci=EFI_PCI_IO_PROTOCOL_GUID;
 EFI_HANDLE *handles;UINTN count;
 if(!EFI_ERROR(bs->LocateHandleBuffer(ByProtocol,&pci,NULL,&count,&handles))){
  say(L"PCI handles    ");number(count);say(L"\r\n");
  for(UINTN i=0;i<count && i<64 && !escaped();i++){
   EFI_PCI_IO_PROTOCOL *io;UINT32 id;
   if(EFI_ERROR(bs->HandleProtocol(handles[i],&pci,(void**)&io))){continue;}
   if(EFI_ERROR(io->Pci.Read(io,EfiPciIoWidthUint32,0,1,&id))||(id&65535)==65535){continue;}
   CHAR16 row[]=L"PCI device   0000:0000";
   for(int j=0;j<4;j++){
    row[16-j]=L"0123456789ABCDEF"[(id>>(j*4))&15];
    row[21-j]=L"0123456789ABCDEF"[(id>>(16+j*4))&15];
   }
   UINT32 cls;
   if(!EFI_ERROR(io->Pci.Read(io,EfiPciIoWidthUint32,8,1,&cls))){
    CHAR16 *label=L"";
    switch(cls>>16){
     case 0x0108:label=((cls>>8)&255)==2?L"   NVMe":L"   NVM";break;
     case 0x0280:label=L"   Network";break;
     case 0x0c05:label=L"   SMBus";break;
     case 0x0600:label=L"   Host bridge";break;
     case 0x0601:label=L"   ISA bridge";break;
     case 0x0806:label=L"   IOMMU";break;
     case 0x1080:label=L"   Encryption controller";break;
     case 0x0c03:label=L"   USB controller";break;
     case 0x0300:case 0x0302:label=L"   Display";break;
     case 0x0200:label=L"   Ethernet";break;
     case 0x0403:label=L"   HD audio";break;
     case 0x0604:label=L"   PCI bridge";break;
    }
    CHAR16 line[64]={0};int n=0;
    for(int j=0;row[j];j++)line[n++]=row[j];
    for(int j=0;label[j];j++)line[n++]=label[j];
    UINTN segment,bus,device,fn;
    if(!EFI_ERROR(io->GetLocation(io,&segment,&bus,&device,&fn))&&n<54){
     CHAR16 *hex=L"0123456789ABCDEF";
     line[n++]=L' ';line[n++]=L' ';
     line[n++]=hex[(bus>>4)&15];line[n++]=hex[bus&15];line[n++]=L':';
     line[n++]=hex[(device>>4)&15];line[n++]=hex[device&15];line[n++]=L'.';line[n++]=hex[fn&15];
    }
    ok(line);
   }else {ok(row);}
  }
  bs->FreePool(handles);
 }
 if(escaped())return 0;
 UINT32 *scratch=NULL;
 if(!EFI_ERROR(bs->AllocatePool(EfiLoaderData,1048576,(void**)&scratch))){
  volatile UINT32 *mem=scratch;int good=1;
  for(UINT32 i=0;i<262144;i++)mem[i]=0xa55a55aa^i;
  for(UINT32 i=0;i<262144;i++)if(mem[i]!=(0xa55a55aa^i)){good=0;break;}
  if(good)ok(L"RAM read/write sample   1 MiB");
  else con->OutputString(con,L"[FAIL] RAM sample mismatch\r\n");
  bs->FreePool(scratch);return good;
 }
 return 0;
}
