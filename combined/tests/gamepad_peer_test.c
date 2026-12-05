#include "pad_peer.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
 pad_peer saved={.address={3,0x25,0,0x34,0x3d,0x49},.type=0,.name="Q36 for Android"};
 pad_peer list[3]={saved,saved,saved};
 assert(pad_peer_find(&saved,list,0)==-1);
 assert(pad_peer_find(&saved,list,1)==0);
 list[0].address[5]=0x4a;assert(pad_peer_find(&saved,list,1)==0);
 assert(pad_peer_find(&saved,list,2)==1); // Exact address wins over the heuristic.
 list[1].address[5]=0x4b;assert(pad_peer_find(&saved,list,2)==-2);
 list[1].address[4]++;strcpy(list[1].name,"Different device");assert(pad_peer_find(&saved,list,2)==0);
 list[0].address[4]++;assert(pad_peer_find(&saved,list,1)==0); // Name alone can match.
 strcpy(list[0].name,"Different device");assert(pad_peer_find(&saved,list,1)==-1);
 list[0]=saved;list[0].address[5]++;list[0].type=1;assert(pad_peer_find(&saved,list,1)==0);
 list[0].type=0;strcpy(list[0].name,"Q36 for iOS");assert(pad_peer_find(&saved,list,1)==0); // Prefix alone can match.
 strcpy(list[0].name,"Q36 for Android");assert(pad_peer_find(&saved,list,1)==0);
 memset(saved.name,'x',sizeof(saved.name));assert(pad_peer_find(&saved,list,1)==-1);
 strcpy(saved.name,"Other pad");strcpy(list[0].name,"Other pad");assert(pad_peer_find(&saved,list,1)==-1);
 list[0].address[5]=saved.address[5];assert(pad_peer_find(&saved,list,1)==0);
 assert(pad_peer_find(NULL,list,1)==-1&&pad_peer_find(&saved,NULL,0)==-1);
 puts("Gamepad reconnect: exact address priority, Q36 rotating suffix, name-only and prefix-only matches, ambiguity and unrelated/non-Q36 rejection: PASS");
}
