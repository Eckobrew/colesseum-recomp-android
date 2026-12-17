#include "thp_video.h"
#include <turbojpeg.h>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

void check(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
uint32_t be32(const uint8_t* p){return uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];}
void put32(uint8_t* p,uint32_t n){p[0]=n>>24;p[1]=n>>16;p[2]=n>>8;p[3]=n;}
std::vector<uint8_t> untile(const std::vector<uint8_t>& src,unsigned w,unsigned h){
 std::vector<uint8_t> out(src.size());size_t at=0;
 for(unsigned by=0;by<h;by+=4)for(unsigned bx=0;bx<w;bx+=8)for(unsigned r=0;r<4;++r){std::memcpy(out.data()+(by+r)*w+bx,src.data()+at,8);at+=8;}
 return out;
}
std::vector<uint8_t> thp_from_jpeg(const std::vector<uint8_t>& jpeg){
 size_t p=2;
 while(p+4<jpeg.size() && jpeg[p+1]!=0xda)p+=2+size_t(jpeg[p+2])*256+jpeg[p+3];
 check(p+4<jpeg.size(),"synthetic JPEG SOS");p+=2+size_t(jpeg[p+2])*256+jpeg[p+3];
 std::vector<uint8_t> out(jpeg.begin(),jpeg.begin()+p);
 while(p<jpeg.size()){out.push_back(jpeg[p]);if(jpeg[p]==255 && p+1<jpeg.size() && jpeg[p+1]==0)++p;++p;}
 return out;
}
int main(int argc,char** argv){try {
 if(argc>=2){
  std::ifstream in(argv[1],std::ios::binary);std::vector<uint8_t> data{std::istreambuf_iterator<char>(in),{}};
  check(data.size()>64 && be32(data.data())==0x54485000,"THP header");
  uint32_t components=be32(data.data()+be32(data.data()+32));
  check(components==1||components==2,"THP component count");
  size_t offset=be32(data.data()+40);uint32_t size=be32(data.data()+24);
  const bool all=argc>=3 && std::string(argv[2])=="--all";
  uint32_t count=all?be32(data.data()+20):std::min(60u,be32(data.data()+20));
  ThpVideoFrame frame;const auto start=std::chrono::steady_clock::now();
  for(unsigned i=0;i<count;++i){
   check(offset+size<=data.size(),"frame bounds");uint32_t next=be32(data.data()+offset);
   uint32_t bytes=be32(data.data()+offset+8);size_t payload=offset+8+components*4;
   check(payload+bytes<=offset+size,"video payload bounds");
   check(decode_thp_video(std::span(data).subspan(payload,bytes),frame),"real THP frame decode");
   if(i==0){
    std::vector<uint8_t> ram(2*1024*1024);
    check(size<ram.size()-0x1000,"SDK fixture size");
    std::memcpy(ram.data()+0x1000,data.data()+offset,size);
    check(decode_guest_thp_video(ram,0x80001000+8+components*4,0x80040000,0x800a0000,0x800c0000),"real SDK frame wrapper");
    check(std::equal(frame.y.begin(),frame.y.end(),ram.begin()+0x40000),"real SDK tiled output");
   }
   offset+=size;size=next;
  }
  auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
  std::cout<<argv[1]<<": "<<count<<" frames, "<<ms/count<<" ms/frame\n";
  if(argc>=3 && !all){std::ofstream out(argv[2],std::ios::binary);for(auto plane:{untile(frame.y,640,480),untile(frame.u,320,240),untile(frame.v,320,240)})out.write(reinterpret_cast<const char*>(plane.data()),plane.size());}
  return 0;
 }
 constexpr int w=640,h=480;std::vector<uint8_t> rgb(w*h*3);
 for(int y=0;y<h;++y)for(int x=0;x<w;++x){size_t a=(y*w+x)*3;rgb[a]=x%256;rgb[a+1]=y%256;rgb[a+2]=(x+y)%256;}
 tjhandle encoder=tjInitCompress();unsigned char* encoded=nullptr;unsigned long size=0;
 check(tjCompress2(encoder,rgb.data(),w,0,h,TJPF_RGB,&encoded,&size,TJSAMP_420,90,0)==0,"JPEG fixture encode");
 std::vector<uint8_t> jpeg(encoded,encoded+size);tjFree(encoded);tjDestroy(encoder);
 auto thp=thp_from_jpeg(jpeg);ThpVideoFrame result;
 check(decode_thp_video(thp,result),"synthetic THP decode");
 std::vector<uint8_t> y(w*h),u(w*h/4),v(w*h/4);unsigned char* planes[]={y.data(),u.data(),v.data()};int strides[]={w,w/2,w/2};
 tjhandle reference=tjInitDecompress();check(tjDecompressToYUVPlanes(reference,jpeg.data(),jpeg.size(),planes,w,strides,h,0)==0,"reference JPEG decode");tjDestroy(reference);
 check(untile(result.y,w,h)==y && untile(result.u,w/2,h/2)==u && untile(result.v,w/2,h/2)==v,"I8 plane tiling and YUV reference");
 ThpVideoFrame unchanged=result;check(!decode_thp_video(std::span(thp).first(20),result) && result.y==unchanged.y,"invalid input must leave output intact");
 for(unsigned components:{1u,2u}){
  std::vector<uint8_t> ram(2*1024*1024,0x55);size_t payload=0x1000,base=payload-8-components*4;
  put32(ram.data()+base,(thp.size()+8+components*4+31)&~31u);put32(ram.data()+base+4,0);put32(ram.data()+base+8,thp.size());
  if(components==2)put32(ram.data()+base+12,32);
  std::memcpy(ram.data()+payload,thp.data(),thp.size());
  check(decode_guest_thp_video(ram,0x80001000,0x80040000,0x800a0000,0x800c0000),"SDK frame wrapper");
  check(std::equal(result.y.begin(),result.y.end(),ram.begin()+0x40000),"guest output commit");
  auto before=ram;
  check(!decode_guest_thp_video(ram,0x80001000,0x801fffff,0x800a0000,0x800c0000) && ram==before,"bad destination must not modify RAM");
  check(!decode_guest_thp_video(ram,0x80001000,0x80040000,0x80040000,0x800c0000) && ram==before,"overlapping output planes must decline");
 }
 std::cout<<"Native THP restuffing, YUV planes, tiling, frame wrappers, and fallback checks passed\n";
 return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
