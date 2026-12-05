#include "Vgameboy_soc.h"
#include "verilated.h"
#include "Vgameboy_soc___024root.h"
#include <string>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
static Vgameboy_soc d;
static bool diagnostic=false,serial_previous=false;static std::string serial_text;
static void cycles(unsigned n){for(unsigned i=0;i<n;i++){d.clk=0;d.pixel_clk=0;d.eval();bool old=d.rootp->gameboy_soc__DOT__gb_clk;d.clk=1;d.pixel_clk=1;d.eval();
 if(diagnostic&&old&&!d.rootp->gameboy_soc__DOT__gb_clk){
  bool write=d.rootp->gameboy_soc__DOT__core__DOT__cpu_wr&&d.rootp->gameboy_soc__DOT__core__DOT__cpu_a==0xff01;
  if(write&&!serial_previous)serial_text+=char(d.rootp->gameboy_soc__DOT__core__DOT__cpu_dout);
  serial_previous=write;
 }}}
static void put(unsigned a,unsigned v){d.host_addr=a;d.host_wdata=v;d.host_write=1;cycles(2);d.host_write=0;cycles(2);}
static unsigned get(unsigned a){d.host_addr=a;cycles(32);return d.host_rdata;}
static void advance(unsigned n){for(unsigned i=0;i<n;i+=10000){cycles(10000);if(get(0xf001)&4){fprintf(stderr,"SM83 fault, bus=%04x\n",get(0xf010)|(get(0xf011)<<8));abort();}}}
static std::vector<unsigned char> frame(){std::vector<unsigned char>b(5760);for(unsigned i=0;i<b.size();i++)b[i]=get(0xa000+i);return b;}
int main(int argc,char **argv){
 Verilated::commandArgs(argc,argv);diagnostic=argc==3&&std::string(argv[1])=="--rom";d.locked=1;cycles(30);
 std::ifstream f(diagnostic?argv[2]:"roms/demo.gb",std::ios::binary);assert(f.good());std::vector<unsigned char> rom((std::istreambuf_iterator<char>(f)),{});assert(rom.size()==32768);
 assert(get(0xf003)==0x47);assert(get(0xf005)==0);
 for(unsigned i=0;i<rom.size();i++)put(i,rom[i]);
 for(unsigned i=0;i<rom.size();i++)assert(get(i)==rom[i]);
 put(0xf000,1);
 if(diagnostic){
  for(unsigned i=0;i<6000;i++){
   advance(100000);
   if(serial_text.find("Passed")!=std::string::npos){printf("%s\nDiagnostic ROM: PASS\n",serial_text.c_str());return 0;}
   if(serial_text.find("Failed")!=std::string::npos){fprintf(stderr,"%s\n",serial_text.c_str());return 1;}
  }
  fprintf(stderr,"Diagnostic timeout: %s\n",serial_text.c_str());return 1;
 }
 for(unsigned i=0;i<300;i++){advance(100000);if((get(0xf001)&2)&&get(0xf006)>2)break;}
 printf("Flags=%02x frames=%u bus=%04x\n",get(0xf001),get(0xf006),get(0xf010)|(get(0xf011)<<8));fflush(stdout);
 assert((get(0xf001)&7)==3);assert(get(0xf006)>2);
 auto before=frame();unsigned counts[4]={};for(auto b:before)for(unsigned j=0;j<4;j++)counts[(b>>(2*j))&3]++;
 printf("DMG shades: %u %u %u %u\n",counts[0],counts[1],counts[2],counts[3]);for(auto n:counts)assert(n>100);
 std::ofstream out("build/demo-frame.bin",std::ios::binary);out.write((char*)before.data(),before.size());out.close();
 put(0xf002,1);advance(2000000);put(0xf002,0);advance(500000);auto after=frame();assert(before!=after);
 puts("SM83 startup, cartridge readback, tile/sprite PPU, four shades and held-key movement: PASS");fflush(stdout);
 put(0xf002,16);advance(1000000);put(0xf002,0);put(0xf005,128);
 unsigned pulses=0;for(unsigned i=0;i<100000;i++){cycles(1);pulses+=d.audio_out;}assert(pulses>100);
 put(0xf002,32);advance(1000000);put(0xf002,0);cycles(100);
 for(unsigned i=0;i<10000;i++){cycles(1);assert(!d.audio_out);}
 puts("Game Boy cartridge X/B command disables the channel DAC: PASS");
 put(0xf005,0);cycles(30);for(unsigned i=0;i<1000;i++){cycles(1);assert(!d.audio_out);}
 puts("Game Boy APU channel 1 -> mono PDM, gain and mute: PASS");
 put(0xf000,0);cycles(100);assert(!d.audio_out);return 0;
}
