#include "pad_map.h"
#include <string.h>
const char *const pad_control_names[PAD_CONTROLS]={"D-pad right","D-pad left","D-pad up","D-pad down","A","B","X","Y","Start","Select","L","R","Volume +","Volume -"};
void pad_defaults(pad_config *c){
 memset(c,0,sizeof(*c));c->version=PAD_CONFIG_VERSION;c->enabled=1;
 const uint16_t b[]={1,2,3,4,0x101,0x102,0x103,0x104,0x108,0x107,0x105,0x106,0x10c,0x10b};
 const uint8_t gb[]={1,2,3,4,5,6,0,0,8,7,0,0,PAD_VOLUME_UP,PAD_VOLUME_DOWN};
 const uint8_t trs[]={128,129,130,131,32,13,0,0,12,0,12,0,PAD_VOLUME_UP,PAD_VOLUME_DOWN};
 memcpy(c->binding,b,sizeof(b));
 for(unsigned i=0;i<PAD_CONTROLS;i++){c->target[0][i][0]=gb[i];c->target[1][i][0]=trs[i];}
}
bool pad_target_valid(unsigned profile,unsigned t){
 if(t==PAD_VOLUME_UP||t==PAD_VOLUME_DOWN)return profile<=1;
 if(!profile)return t<=8;
 return profile==1&&(t==0||t==3||t==8||t==12||t==13||t==32||(t>='0'&&t<='9')||(t>='A'&&t<='Z')||(t>=128&&t<=132));
}
bool pad_config_valid(const pad_config *c){
 if(c->version!=PAD_CONFIG_VERSION||c->enabled>1)return false;
 for(unsigned i=0;i<PAD_CONTROLS;i++){
  if(c->binding[i]>=PAD_TOKEN_LIMIT)return false;
  for(unsigned p=0;p<2;p++)for(unsigned k=0;k<2;k++)if(!pad_target_valid(p,c->target[p][i][k]))return false;
 }
 return true;
}
// Version 1 had 12 controls and reused Start/Select for volume. Preserve
// custom bindings/actions while moving those volume-only rows to dedicated rows.
bool pad_config_decode(const void *blob,size_t size,pad_config *out){
 typedef struct {uint32_t version;uint16_t binding[12];uint8_t target[2][12][2];uint8_t enabled;} legacy_config;
 pad_config decoded;
 if(!blob||!out)return false;
 if(size==sizeof(decoded)){
  memcpy(&decoded,blob,sizeof(decoded));if(!pad_config_valid(&decoded))return false;
 }else if(size==sizeof(legacy_config)){
  legacy_config old;memcpy(&old,blob,sizeof(old));if(old.version!=1)return false;
  pad_config defaults;pad_defaults(&defaults);decoded=defaults;decoded.enabled=old.enabled;
  for(unsigned i=0;i<12;i++){
   decoded.binding[i]=old.binding[i];
   for(unsigned p=0;p<2;p++)memcpy(decoded.target[p][i],old.target[p][i],2);
  }
  if(!pad_config_valid(&decoded))return false;
  for(unsigned i=8;i<10;i++){
   bool volume=false,game=false;
   for(unsigned p=0;p<2;p++)for(unsigned k=0;k<2;k++){
    unsigned key=old.target[p][i][k];
    if(key==PAD_VOLUME_UP||key==PAD_VOLUME_DOWN)volume=true;
    else if(key)game=true;
   }
   if(volume&&!game){
    unsigned dest=i+4;decoded.binding[dest]=old.binding[i];decoded.binding[i]=defaults.binding[i];
    for(unsigned p=0;p<2;p++){
     memcpy(decoded.target[p][dest],old.target[p][i],2);
     memcpy(decoded.target[p][i],defaults.target[p][i],2);
    }
   }
  }
 }else return false;
 *out=decoded;return true;
}
static void trs_key(unsigned key,uint8_t rows[8]){
 if(key>='A'&&key<='Z'){unsigned n=key-'@';rows[n/8]|=1u<<(n%8);}
 else if(key>='0'&&key<='9'){unsigned n=key-'0';rows[4+n/8]|=1u<<(n%8);}
 else switch(key){
  case 3:rows[6]|=4;break;case 8:rows[6]|=32;break;case 12:rows[6]|=2;break;
  case 13:rows[6]|=1;break;case 32:rows[6]|=128;break;
  case 128:rows[6]|=64;break;case 129:rows[6]|=32;break;
  case 130:rows[6]|=8;break;case 131:rows[6]|=16;break;case 132:rows[7]|=1;break;
 }
}
void pad_map(const pad_config *c,const pad_tokens *t,unsigned p,uint8_t *gb,uint8_t rows[8]){
 *gb=0;memset(rows,0,8);if(!c->enabled||p>1)return;
 for(unsigned i=0;i<PAD_CONTROLS;i++)if(c->binding[i]&&pad_has(t,c->binding[i])){
  for(unsigned k=0;k<2;k++){unsigned key=c->target[p][i][k];if(!p){if(key>=1&&key<=8)*gb|=1u<<(key-1);}else trs_key(key,rows);}
 }
}
int pad_volume_direction(const pad_config *c,const pad_tokens *t,unsigned p){
 if(!c->enabled||p>1)return 0;
 bool up=false,down=false;
 for(unsigned i=0;i<PAD_CONTROLS;i++)if(c->binding[i]&&pad_has(t,c->binding[i])){
  for(unsigned k=0;k<2;k++){up|=c->target[p][i][k]==PAD_VOLUME_UP;down|=c->target[p][i][k]==PAD_VOLUME_DOWN;}
 }
 return up==down?0:up?1:-1;
}
int pad_repeat_step(pad_repeat *state,int direction,int64_t now){
 if(!direction){state->direction=0;state->next_us=0;return 0;}
 if(direction!=state->direction){state->direction=direction;state->next_us=now+500000;return direction;}
 if(now>=state->next_us){state->next_us=now+250000;return direction;}
 return 0;
}
uint8_t pad_gain_step(uint8_t gain,int direction){
 int percent=((unsigned)gain*100+127)/255;if(gain&&!percent)percent=1;
 percent+=direction*5;if(percent<0)percent=0;if(percent>100)percent=100;
 return (percent*255+50)/100;
}
