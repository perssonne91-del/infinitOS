#include "pe64_loader.h"
#include <stdint.h>
#include <stddef.h>
#include <string.h>
static uint16_t r16(const uint8_t*p){return (uint16_t)p[0]|((uint16_t)p[1]<<8);}
static uint32_t r32(const uint8_t*p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static uint64_t r64(const uint8_t*p){return (uint64_t)r32(p)|((uint64_t)r32(p+4)<<32);}
static void w64(uint8_t*p,uint64_t v){for(unsigned i=0;i<8;i++)p[i]=(uint8_t)(v>>(i*8));}
static int range(size_t n,uint64_t o,uint64_t l){return o<=n&&l<=(uint64_t)n-o;}
const char *pe64_load_status_string(pe64_load_status s){
 switch(s){case PE64_LOAD_OK:return "ok";case PE64_LOAD_ARGUMENT:return "invalid argument";
 case PE64_LOAD_INVALID_IMAGE:return "invalid PE64 image";case PE64_LOAD_NO_SPACE:return "destination buffer too small";
 case PE64_LOAD_UNSUPPORTED_IMPORTS:return "image imports DLLs; import resolver not implemented";
 case PE64_LOAD_BAD_RELOCATIONS:return "invalid or unsupported relocation table";
 case PE64_LOAD_RELOCATION_REQUIRED:return "image needs relocations but has no relocation table";
 default:return "unknown loader error";}
}
pe64_load_status pe64_map_image(const void*file,size_t file_size,void*memory,size_t cap,uint64_t base,uint64_t*entry){
 if(!file||!memory||!entry)return PE64_LOAD_ARGUMENT;
 pe64_image im;
 if(pe64_inspect(file,file_size,&im)!=PE64_OK)return PE64_LOAD_INVALID_IMAGE;
 if(cap<im.image_size)return PE64_LOAD_NO_SPACE;
 const uint8_t*b=file;uint8_t*m=memory;
 uint32_t nt=r32(b+0x3c),opt=nt+24u,dirs=opt+112u;
 uint32_t dir_count=r32(b+opt+108u);
 if(dir_count>1u && r32(b+dirs+8u)!=0u && r32(b+dirs+12u)!=0u)
   return PE64_LOAD_UNSUPPORTED_IMPORTS;
 memset(m,0,im.image_size);
 memcpy(m,b,im.headers_size);
 uint32_t section_table=opt+r16(b+nt+20u);
 for(uint32_t i=0;i<im.section_count;i++){
  const uint8_t*s=b+section_table+i*40u;
  uint32_t raw=r32(s+20u),rawsz=r32(s+16u),va=r32(s+12u);
  if(rawsz){if(!range(file_size,raw,rawsz)||!range(im.image_size,va,rawsz))return PE64_LOAD_INVALID_IMAGE;memcpy(m+va,b+raw,rawsz);}
 }
 uint64_t delta=base-im.image_base;
 uint32_t reloc_rva=0,reloc_size=0;
 if(dir_count>5u){reloc_rva=r32(b+dirs+5u*8u);reloc_size=r32(b+dirs+5u*8u+4u);}
 if(delta && (!reloc_rva||!reloc_size))return PE64_LOAD_RELOCATION_REQUIRED;
 if(reloc_rva||reloc_size){
  if(!reloc_rva||reloc_size<8u||!range(im.image_size,reloc_rva,reloc_size))return PE64_LOAD_BAD_RELOCATIONS;
  uint32_t pos=0;
  while(pos<reloc_size){
   if(reloc_size-pos<8u)return PE64_LOAD_BAD_RELOCATIONS;
   uint8_t*blk=m+reloc_rva+pos;uint32_t page=r32(blk),bs=r32(blk+4);
   if(bs<8u||(bs&1u)||bs>reloc_size-pos)return PE64_LOAD_BAD_RELOCATIONS;
   for(uint32_t q=8u;q<bs;q+=2u){
    uint16_t item=r16(blk+q),type=item>>12,off=item&0xfffu;
    if(type==0u)continue;
    if(type!=10u||!range(im.image_size,(uint64_t)page+off,8u))return PE64_LOAD_BAD_RELOCATIONS;
    uint8_t*target=m+page+off;w64(target,r64(target)+delta);
   }
   pos+=bs;
  }
 }
 if(im.entry_point_rva>=im.image_size)return PE64_LOAD_INVALID_IMAGE;
 *entry=base+im.entry_point_rva;
 return PE64_LOAD_OK;
}
