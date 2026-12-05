#include "pad_peer.h"
#include <string.h>
int pad_peer_find(const pad_peer *saved,const pad_peer *found,size_t count){
 if(!saved||!found)return -1;
 for(size_t i=0;i<count;i++)if(!memcmp(saved->address,found[i].address,6))return (int)i;
 // The user requested automatic reconnect by saved name OR address prefix.
 // These are discovery hints rather than a cryptographic device identity.
 if(!memchr(saved->name,0,sizeof(saved->name))||!strstr(saved->name,"Q36"))return -1;
 int match=-1;
 for(size_t i=0;i<count;i++){
  bool same_name=!strncmp(saved->name,found[i].name,sizeof(saved->name));
  bool same_prefix=!memcmp(saved->address,found[i].address,5);
  if(!same_name&&!same_prefix)continue;
  if(match>=0)return -2;
  match=(int)i;
 }
 return match;
}
