#include "Vtrs80_soc.h"
#include "verilated.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <filesystem>
#include <iterator>
#include <string>
#include <vector>
extern "C" {
#include "codec.h"
#include "program.h"
}
static Vtrs80_soc d;
static void cycles(unsigned n){for(unsigned i=0;i<n;i++){d.clk=0;d.eval();d.clk=1;d.eval();}}
static void put(uint16_t a,uint8_t v){d.host_addr=a;d.host_wdata=v;d.host_write=1;cycles(1);d.host_write=0;cycles(2);}
static uint8_t get(uint16_t a,bool pop=false){d.host_addr=a;cycles(2);uint8_t v=d.host_rdata;if(pop){d.host_read=1;cycles(1);d.host_read=0;cycles(1);}return v;}
static std::string screen(){std::string s;for(unsigned i=0;i<1024;i++){uint8_t c=get(0x3c00+i);if(!(c&128)){c&=127;if(c<32)c+=64;}s.push_back(c);if(i%64==63)s+='\n';}return s;}
static void expect_screen(const std::string &text,unsigned max=120000000){
 for(unsigned n=0;n<max;n+=1000000){cycles(1000000);if(screen().find(text)!=std::string::npos)return;}
 fprintf(stderr,"Missing screen text: %s\n%s\n",text.c_str(),screen().c_str());abort();
}
static void type(const std::string &s){for(uint8_t c:s){uint8_t rows[8];assert(trs80_key(c,rows));for(unsigned i=0;i<8;i++)put(0xf010+i,rows[i]);cycles(1500000);for(unsigned i=0;i<8;i++)put(0xf010+i,0);cycles(1500000);}}
static int instant_write(uint16_t address,const uint8_t *bytes,size_t size,void *context){
 (void)context;for(size_t i=0;i<size;i++){put(address+i,bytes[i]);if(get(address+i)!=bytes[i])return -1;}return 0;
}
static void drain(std::vector<uint16_t> &edges){unsigned n=get(0xf023);while(n--){unsigned lo=get(0xf030,true),hi=get(0xf030,true);edges.push_back(lo|(hi<<8));}}
int main(int argc,char **argv){
 Verilated::commandArgs(argc,argv);d.ps2_clk=1;d.ps2_data=1;cycles(10);
 std::ifstream f("roms/model1-level2.bin",std::ios::binary);assert(f.good());
 std::vector<uint8_t> rom((std::istreambuf_iterator<char>(f)),{});assert(rom.size()==12288);
 for(unsigned i=0;i<rom.size();i++)put(i,rom[i]);
 for(unsigned i=0x4000;i<0xc000;i++)put(i,0);
 for(unsigned i=0x3c00;i<0x4000;i++)put(i,32);
 assert(get(0xf002)==0x81);put(0xf000,1);
 expect_screen("MEM SIZE?");type("\r");expect_screen("READY");
 type("PRINT 2+2\r");expect_screen(" 4");
 puts("ROM boot, memory detection, keyboard and BASIC arithmetic: PASS");fflush(stdout);
 if(argc>=3 && std::string(argv[1])=="--instant"){
  FILE *program=fopen(argv[2],"rb");assert(program);uint16_t entry;size_t total;
  assert(program_read(program,false,nullptr,nullptr,&entry,&total)==PROGRAM_OK);rewind(program);
  put(0xf000,0);assert(program_read(program,false,instant_write,nullptr,&entry,&total)==PROGRAM_OK);fclose(program);
  put(0xf052,entry);put(0xf053,entry>>8);put(0xf054,0xf0);put(0xf055,0xbf);put(0xf000,1);
  cycles(120000000);put(0xf050,8);
  assert(get(0)==rom[0]);
  if(std::string(argv[2]).find("Cosmic_Fighter.cas")!=std::string::npos)
   assert(screen().find("Press <ENTER>")!=std::string::npos);
  printf("Instant load: %zu bytes verified; entry %04X; PC %02X%02X\n",total,entry,get(0xf061),get(0xf060));
  puts(screen().c_str());return 0;
 }
 if(argc<2 || std::string(argv[1])!="--tape"){puts(screen().c_str());return 0;}
 type("10 PRINT \"TAPE OK\"\r");put(0xf021,1);
 // Start command without losing the first milliseconds of generated tape.
 type("CSAVE \"A\"");
 uint8_t rows[8]={0};rows[6]=1;for(unsigned i=0;i<8;i++)put(0xf010+i,rows[i]);
 std::vector<uint16_t> edges;bool motor=false;
 for(unsigned n=0;n<360000000;n+=200000){
  cycles(200000);drain(edges);uint8_t ff=get(0xf001);motor|=(ff&4)!=0;
  if(n==1400000)for(unsigned i=0;i<8;i++)put(0xf010+i,0);
  if(motor && !(ff&4))break;
 }
 drain(edges);assert(motor && edges.size()>100);
 assert(!(get(0xf024)&4));
 cas_decoder dec={};std::vector<uint8_t> cas(256,0);uint8_t b;
 for(auto us:edges)if(cas_decode(&dec,us,&b))cas.push_back(b);
 if(cas_decode(&dec,dec.half?1000:2000,&b))cas.push_back(b);
 assert(dec.synced && cas.size()>265);
 std::filesystem::create_directories("build");
 std::ofstream out("build/simulation-saved.cas",std::ios::binary);assert(out.good());out.write((char*)cas.data(),cas.size());assert(out.good());out.close();
 printf("ROM CSAVE -> FPGA capture -> CAS file: PASS (%zu bytes)\n",cas.size());fflush(stdout);
 expect_screen("READY");type("NEW\r");type("CLS\r");put(0xf021,1);
 cas_encoder enc={};std::vector<uint16_t> playback;
 for(auto c:cas){uint16_t e[16];size_t n=cas_encode(&enc,c,e);playback.insert(playback.end(),e,e+n);}
 size_t pos=0;
 auto feed=[&](){unsigned free=get(0xf022);while(free-- && pos<playback.size()){
  uint16_t t=playback[pos++];put(0xf020,t);put(0xf020,t>>8);
 }};
 feed();type("CLOAD\r");motor=false;
 for(unsigned n=0;n<480000000;n+=200000){
  feed();cycles(200000);uint8_t ff=get(0xf001);motor|=(ff&4)!=0;
  if(motor && !(ff&4) && pos==playback.size())break;
 }
 expect_screen("READY");type("RUN\r");expect_screen("TAPE OK");
 puts("CAS playback -> ROM CLOAD -> RUN: PASS");puts(screen().c_str());
}
