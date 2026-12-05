#include "Vtrs80_soc.h"
#include "verilated.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
extern "C" {
#include "pad_map.h"
}
static Vtrs80_soc chip;
static void cycles(unsigned n){for(unsigned i=0;i<n;i++){chip.clk=0;chip.eval();chip.clk=1;chip.eval();}}
static void write_byte(uint16_t a,uint8_t v){chip.host_addr=a;chip.host_wdata=v;chip.host_write=1;cycles(1);chip.host_write=0;cycles(2);}
static uint8_t read_byte(uint16_t a){chip.host_addr=a;cycles(2);return chip.host_rdata;}
static void mapped(pad_config &cfg,unsigned token){
 pad_tokens held={};if(token)pad_add(&held,token);uint8_t gb=255,rows[8];pad_map(&cfg,&held,1,&gb,rows);assert(gb==0);
 for(unsigned i=0;i<8;i++){write_byte(0xf010+i,rows[i]);assert(read_byte(0xf010+i)==rows[i]);}
}
static std::string screen(){std::string s;for(unsigned i=0;i<1024;i++){uint8_t c=read_byte(0x3c00+i);if(c<32)c+=64;s.push_back(c);}return s;}
static void expect(const char *text){for(unsigned i=0;i<120;i++){cycles(1000000);if(screen().find(text)!=std::string::npos)return;}fprintf(stderr,"Missing %s\n%s\n",text,screen().c_str());assert(false);}
static void press(pad_config &cfg,unsigned token){mapped(cfg,token);cycles(1500000);mapped(cfg,0);cycles(1500000);}
int main(int argc,char **argv){
 Verilated::commandArgs(argc,argv);chip.ps2_clk=chip.ps2_data=1;cycles(10);
 pad_config cfg;pad_defaults(&cfg);
 // Each default action reaches the actual FPGA's keyboard register bank.
 const unsigned tokens[]={1,2,3,4,0x101,0x102,0x105};const uint8_t row6[]={64,32,8,16,128,1,2};
 for(unsigned i=0;i<7;i++){mapped(cfg,tokens[i]);assert(read_byte(0xf016)==row6[i]);}
 mapped(cfg,0);assert(read_byte(0xf016)==0);
 std::ifstream file("starter/roms/model1-level2.bin",std::ios::binary);assert(file.good());
 std::vector<uint8_t> rom((std::istreambuf_iterator<char>(file)),{});assert(rom.size()==12288);
 for(unsigned i=0;i<rom.size();i++)write_byte(i,rom[i]);
 for(unsigned a=0x4000;a<0xc000;a++)write_byte(a,0);
 for(unsigned a=0x3c00;a<0x4000;a++)write_byte(a,32);
 write_byte(0xf000,1);expect("MEM SIZE?");press(cfg,0x102);expect("READY");
 // A remap exercises ordinary BASIC typing, not just keyboard-register echoes.
 for(char c:std::string("PRINT 8")){cfg.target[1][4][0]=(uint8_t)c;press(cfg,0x101);}
 press(cfg,0x102);expect(" 8");
 // Clear must be consumed by the ROM, not just echo a correct matrix bit.
 pad_defaults(&cfg);cfg.target[1][4][0]='Z';press(cfg,0x101);
 assert(screen().find('Z')!=std::string::npos);
 press(cfg,0x105);
 assert(screen().find('Z')==std::string::npos);
 puts("TRS-80 gamepad: Physical Y/Clear removes the typed BASIC input through the real ROM: PASS");
 cfg.target[1][4][0]=13;cfg.target[1][4][1]=32;mapped(cfg,0x101);assert(read_byte(0xf016)==129);
 mapped(cfg,0);assert(read_byte(0xf016)==0);
 puts("TRS-80 gamepad: all default actions and Enter+Space reach FPGA keyboard rows: PASS");
 puts("TRS-80 gamepad: B accepts MEM SIZE; remapped A types BASIC and B executes PRINT 8: PASS");
}
