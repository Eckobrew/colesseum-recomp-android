#include "thp_video.h"
#include <turbojpeg.h>
#include <algorithm>
#include <cstring>

namespace {
constexpr size_t kMaxFrame=2*1024*1024;
uint32_t be32(const uint8_t* p) {return uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];}
// THP omits JPEG entropy byte stuffing. Preserve the header, reinsert FF00
// escapes only in the scan, and retain its final EOI. See the SDK/decomp's
// THP decoder and archived host player; never scan beyond the frame's length.
bool restuff(std::span<const uint8_t> src,std::vector<uint8_t>& jpeg) {
  if(src.size()<4 || src.size()>kMaxFrame || src[0]!=255 || src[1]!=216)return false;
  size_t p=2,scan=0;
  while(p+4<=src.size()) {
    if(src[p]!=255)return false;
    const auto marker=src[p+1];
    if(marker==255){++p;continue;}
    const size_t len=size_t(src[p+2])*256+src[p+3];
    if(len<2 || len>src.size()-p-2)return false;
    if(marker==218){scan=p+2+len;break;}
    if(marker==217)return false;
    p+=2+len;
  }
  if(!scan || scan>=src.size())return false;
  size_t end=src.size();
  while(end>=scan+2 && !(src[end-2]==255 && src[end-1]==217))--end;
  if(end<scan+2 || src.size()-end>31)return false;
  end-=2;
  jpeg.assign(src.begin(),src.begin()+scan);
  jpeg.reserve(src.size()*2);
  for(size_t i=scan;i<end;++i){jpeg.push_back(src[i]);if(src[i]==255)jpeg.push_back(0);}
  jpeg.push_back(255);jpeg.push_back(217);return true;
}
std::vector<uint8_t> tile(std::span<const uint8_t> src,unsigned w,unsigned h) {
  std::vector<uint8_t> out(src.size());size_t at=0;
  for(unsigned by=0;by<h;by+=4)for(unsigned bx=0;bx<w;bx+=8)
    for(unsigned row=0;row<4;++row){std::memcpy(out.data()+at,src.data()+(by+row)*w+bx,8);at+=8;}
  return out;
}
struct Decoder {tjhandle handle=tjInitDecompress();~Decoder(){if(handle)tjDestroy(handle);}};
}
bool decode_thp_video(std::span<const uint8_t> source,ThpVideoFrame& frame) {
  thread_local Decoder decoder;
  std::vector<uint8_t> jpeg;
  if(!decoder.handle || !restuff(source,jpeg))return false;
  int w=0,h=0,sampling=0,color=0;
  if(tjDecompressHeader3(decoder.handle,jpeg.data(),jpeg.size(),&w,&h,&sampling,&color)!=0)return false;
  // All five movies on GC6E01 are 640x480 4:2:0. Keep the original decoder for
  // other layouts rather than guessing texture padding or chroma semantics.
  if(w!=640 || h!=480 || sampling!=TJSAMP_420 || color!=TJCS_YCbCr)return false;
  std::vector<uint8_t> y(size_t(w)*h),u(size_t(w/2)*(h/2)),v(u.size());
  unsigned char* planes[]={y.data(),u.data(),v.data()};
  int strides[]={w,w/2,w/2};
  if(tjDecompressToYUVPlanes(decoder.handle,jpeg.data(),jpeg.size(),planes,w,strides,h,0)!=0)return false;
  ThpVideoFrame candidate;
  candidate.width=w;candidate.height=h;
  candidate.y=tile(y,w,h);candidate.u=tile(u,w/2,h/2);candidate.v=tile(v,w/2,h/2);
  frame=std::move(candidate);return true;
}
bool decode_guest_thp_video(std::span<uint8_t> ram,uint32_t input,uint32_t y,uint32_t u,uint32_t v) {
  auto offset=[&](uint32_t a,size_t length)->size_t {
    // SDK movie buffers are in cached/uncached MEM1, never MMIO/locked cache.
    if((a&0xe0000000u)!=0x80000000u && (a&0xe0000000u)!=0xc0000000u)return ram.size();
    size_t p=a&0x1fffffffu;return p<=ram.size() && length<=ram.size()-p?p:ram.size();
  };
  size_t src=offset(input,4);if(src==ram.size() || src<16)return false;
  ThpVideoFrame frame;bool decoded=false;
  for(unsigned components : {1u,2u}) {
    const size_t header=8+components*4;
    if(src<header)continue;
    const uint8_t* prefix=ram.data()+src-header;
    const uint32_t next=be32(prefix),prev=be32(prefix+4),size=be32(prefix+8);
    if(!next || next>kMaxFrame || (next&31) || (prev&31) || prev>kMaxFrame ||
       size<4 || size>kMaxFrame || size>ram.size()-src)continue;
    if(components==2 && be32(prefix+12)>kMaxFrame)continue;
    if(decode_thp_video(ram.subspan(src,size),frame)){decoded=true;break;}
  }
  if(!decoded)return false;
  const size_t yo=offset(y,frame.y.size()),uo=offset(u,frame.u.size()),vo=offset(v,frame.v.size());
  if(yo==ram.size() || uo==ram.size() || vo==ram.size())return false;
  auto overlaps=[](size_t a,size_t an,size_t b,size_t bn){return a<b+bn && b<a+an;};
  if(overlaps(yo,frame.y.size(),uo,frame.u.size()) || overlaps(yo,frame.y.size(),vo,frame.v.size()) ||
     overlaps(uo,frame.u.size(),vo,frame.v.size()))return false;
  std::memcpy(ram.data()+yo,frame.y.data(),frame.y.size());
  std::memcpy(ram.data()+uo,frame.u.data(),frame.u.size());
  std::memcpy(ram.data()+vo,frame.v.data(),frame.v.size());return true;
}
