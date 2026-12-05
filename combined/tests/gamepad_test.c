#include "pad_hid.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static const uint8_t gamepad[]={
 0x05,1,0x09,5,0xa1,1,0x85,1,0x05,9,0x19,1,0x29,8,0x15,0,0x25,1,0x75,1,0x95,8,0x81,2,
 0x05,1,0x09,0x39,0x15,0,0x25,7,0x75,4,0x95,1,0x81,0x42,0x75,4,0x95,1,0x81,3,
 0x09,0x30,0x09,0x31,0x15,0,0x26,0xff,0,0x75,8,0x95,2,0x81,2,0xc0};
static const uint8_t keyboard[]={
 0x05,1,0x09,6,0xa1,1,0x85,2,0x05,7,0x19,0xe0,0x29,0xe7,0x15,0,0x25,1,0x75,1,0x95,8,0x81,2,
 0x75,8,0x95,1,0x81,3,0x19,0,0x29,0x65,0x15,0,0x25,0x65,0x75,8,0x95,6,0x81,0,0xc0};
int main(void){
 pad_hid h;pad_tokens t={0};pad_config c;uint8_t gb,rows[8];pad_hid_reset(&h);pad_defaults(&c);assert(pad_config_valid(&c));
 assert(pad_hid_descriptor(&h,0,gamepad,sizeof(gamepad)));
 uint8_t b[]={1,2,128,128};assert(pad_hid_input(&h,0,1,b,4,&t));assert(pad_has(&t,0x101)&&pad_has(&t,1)&&!pad_has(&t,2));
 pad_map(&c,&t,0,&gb,rows);assert(gb==17);
 pad_map(&c,&t,1,&gb,rows);assert(gb==0&&rows[6]==192);
 c.target[1][4][1]=13;pad_map(&c,&t,1,&gb,rows);assert(rows[6]==193);
 c.target[0][4][0]=8;pad_map(&c,&t,0,&gb,rows);assert(gb==129);
 for(unsigned hat=0;hat<9;hat++){
  b[0]=0;b[1]=hat;assert(pad_hid_input(&h,0,1,b,4,&t));
  unsigned expected[]={4,5,1,9,8,10,2,6,0};
  for(unsigned bit=0;bit<4;bit++)assert(pad_has(&t,bit+1)==((expected[hat]>>bit)&1));
 }
 b[1]=8;b[2]=0;b[3]=255;assert(pad_hid_input(&h,0,1,b,4,&t));assert(pad_has(&t,2)&&pad_has(&t,4));
 assert(pad_hid_descriptor(&h,1,keyboard,sizeof(keyboard)));
 uint8_t k[]={2,0,0x2c,0x4f,0,0,0,0};assert(pad_hid_input(&h,1,2,k,8,&t));
 assert(pad_has(&t,0x22c)&&pad_has(&t,0x2e1)&&pad_has(&t,1)&&pad_has(&t,2)&&pad_has(&t,4));
 b[2]=b[3]=128;assert(pad_hid_input(&h,0,1,b,4,&t));assert(pad_has(&t,0x22c)&&!pad_has(&t,2));
 c.binding[4]=0x22c;pad_map(&c,&t,1,&gb,rows);assert(rows[6]==193); // keyboard-space binding + keyboard right
 memset(k,0,sizeof(k));assert(pad_hid_input(&h,1,2,k,8,&t));assert(!memcmp(&t,&(pad_tokens){0},sizeof(t)));
 assert(!pad_hid_input(&h,0,1,b,3,&t));assert(!pad_hid_input(&h,2,1,b,4,&t));
 assert(!pad_hid_descriptor(&h,0,gamepad,sizeof(gamepad))); // duplicate map cannot corrupt offsets
 unsigned fields=h.fields,reports=h.reports;
 for(size_t n=1;n<sizeof(gamepad);n++){
  pad_hid damaged;pad_hid_reset(&damaged);
  (void)pad_hid_descriptor(&damaged,0,gamepad,n); // all truncations under ASan/UBSan
 }
 const uint8_t bad[]={0x75,33,0x95,1,0x81,2};assert(!pad_hid_descriptor(&h,2,bad,sizeof(bad)));assert(h.fields==fields&&h.reports==reports);
 c.enabled=0;pad_add(&t,0x22c);pad_map(&c,&t,1,&gb,rows);assert(!gb&&!memcmp(rows,(uint8_t[8]){0},8));
 c.enabled=1;c.target[0][0][0]=9;assert(!pad_config_valid(&c));pad_defaults(&c);c.target[1][0][0]=255;assert(!pad_config_valid(&c));
 pad_defaults(&c);c.binding[0]=1024;assert(!pad_config_valid(&c));
 const uint8_t buttons16[]={0x05,1,0x09,5,0xa1,1,0x85,3,0x05,9,0x19,1,0x29,16,0x15,0,0x25,1,0x75,1,0x95,16,0x81,2,0xc0};
 pad_hid_reset(&h);assert(pad_hid_descriptor(&h,0,buttons16,sizeof(buttons16)));
 uint8_t high_buttons[]={0,4};assert(pad_hid_input(&h,0,3,high_buttons,2,&t));assert(pad_has(&t,267)&&!pad_has(&t,268));
 high_buttons[1]=8;assert(pad_hid_input(&h,0,3,high_buttons,2,&t));assert(!pad_has(&t,267)&&pad_has(&t,268));
 // Decode real HID report bits through the mapper, including Start and Select.
 pad_defaults(&c);
 const unsigned button_indices[]={0,1,6,7};const uint8_t expected_keys[]={16,32,64,128};
 for(unsigned i=0;i<4;i++){
  uint8_t packet[]={1u<<button_indices[i],0};assert(pad_hid_input(&h,0,3,packet,2,&t));
  pad_map(&c,&t,0,&gb,rows);assert(gb==expected_keys[i]&&pad_volume_direction(&c,&t,0)==0);
  packet[0]=0;assert(pad_hid_input(&h,0,3,packet,2,&t));pad_map(&c,&t,0,&gb,rows);assert(gb==0);
 }
 // Physical buttons 11/12 are system actions, never emulated game keys.
 pad_defaults(&c);memset(&t,0,sizeof(t));pad_add(&t,0x10c);
 assert(c.binding[12]==0x10c&&c.binding[13]==0x10b);
 for(unsigned p=0;p<2;p++){
  assert(pad_volume_direction(&c,&t,p)==1);pad_map(&c,&t,p,&gb,rows);
  assert(gb==0&&!memcmp(rows,(uint8_t[8]){0},8));
 }
 pad_add(&t,0x10b);assert(pad_volume_direction(&c,&t,0)==0);
 memset(&t,0,sizeof(t));pad_add(&t,0x10b);assert(pad_volume_direction(&c,&t,1)==-1);
 c.enabled=0;assert(pad_volume_direction(&c,&t,1)==0);
 pad_repeat repeat={0};
 assert(pad_repeat_step(&repeat,1,0)==1);
 assert(pad_repeat_step(&repeat,1,499999)==0);
 assert(pad_repeat_step(&repeat,1,500000)==1);
 assert(pad_repeat_step(&repeat,1,749999)==0);
 assert(pad_repeat_step(&repeat,1,750000)==1);
 assert(pad_repeat_step(&repeat,-1,750001)==-1);
 assert(pad_repeat_step(&repeat,0,750002)==0);
 assert(pad_repeat_step(&repeat,-1,750003)==-1);
 uint8_t gain=0;
 for(unsigned p=1;p<=20;p++){gain=pad_gain_step(gain,1);assert(((unsigned)gain*100+127)/255==p*5);}
 assert(gain==255&&pad_gain_step(gain,1)==255);
 for(unsigned p=20;p>0;p--){gain=pad_gain_step(gain,-1);assert(((unsigned)gain*100+127)/255==(p-1)*5);}
 assert(gain==0&&pad_gain_step(gain,-1)==0);
 assert(pad_gain_step(1,-1)==0);
 // Start/Select must remain available alongside the independent volume buttons.
 pad_defaults(&c);memset(&t,0,sizeof(t));pad_add(&t,0x108);
 pad_map(&c,&t,0,&gb,rows);assert(gb==128&&pad_volume_direction(&c,&t,0)==0);
 memset(&t,0,sizeof(t));pad_add(&t,0x107);pad_map(&c,&t,0,&gb,rows);assert(gb==64);
 // Upgrade actual version-1 layout, retaining TRS-80 custom Y/Clear mappings.
 typedef struct {uint32_t version;uint16_t binding[12];uint8_t target[2][12][2];uint8_t enabled;} legacy_config;
 legacy_config old={.version=1,.enabled=1};
 for(unsigned i=0;i<12;i++){old.binding[i]=c.binding[i];for(unsigned p=0;p<2;p++)memcpy(old.target[p][i],c.target[p][i],2);}
 old.binding[8]=0x10c;old.binding[9]=0x10b;
 for(unsigned p=0;p<2;p++){old.target[p][8][0]=PAD_VOLUME_UP;old.target[p][9][0]=PAD_VOLUME_DOWN;}
 old.binding[6]=old.binding[7]=0x104;old.target[1][7][0]='1';old.target[1][10][0]=12;
 pad_config upgraded;assert(pad_config_decode(&old,sizeof(old),&upgraded));
 assert(upgraded.binding[8]==0x108&&upgraded.binding[9]==0x107);
 assert(upgraded.target[0][8][0]==8&&upgraded.target[0][9][0]==7);
 assert(upgraded.binding[12]==0x10c&&upgraded.binding[13]==0x10b);
 assert(upgraded.target[0][12][0]==PAD_VOLUME_UP&&upgraded.target[1][13][0]==PAD_VOLUME_DOWN);
 assert(upgraded.binding[7]==0x104&&upgraded.target[1][7][0]=='1'&&upgraded.target[1][10][0]==12);
 assert(pad_config_decode(&upgraded,sizeof(upgraded),&c)&&!memcmp(&upgraded,&c,sizeof(c)));
 // A user-defined Start mapping must not be overwritten during migration.
 old.target[0][8][0]=8;old.target[1][8][0]=0;old.binding[8]=0x109;
 assert(pad_config_decode(&old,sizeof(old),&c)&&c.binding[8]==0x109&&c.target[0][8][0]==8);
 old.binding[0]=PAD_TOKEN_LIMIT;assert(!pad_config_decode(&old,sizeof(old),&c));
 old.binding[0]=1;old.version=9;assert(!pad_config_decode(&old,sizeof(old),&c));
 assert(!pad_config_decode(&old,sizeof(old)-1,&c));assert(!pad_config_decode(NULL,0,&c));
 puts("Gamepad: Start/Select independent of volume; legacy migration preserves custom bindings and rejects corrupt data: PASS");
 puts("Gamepad volume: both profiles, no game-key leakage, simultaneous-button cancellation, repeat timing, 5% steps and clamp: PASS");
 puts("Gamepad HID: descriptor-driven buttons, all hat directions, axes, keyboard, report union/release, bounds: PASS");
 puts("Gamepad mappings: defaults, independent emulator profiles, remapping, Enter+Space chord, disable/validation: PASS");
}
