#pragma once
#include "link_port.h"
// Called only for a request approved by the host. The row and version come
// from the host's immutable copy of that request, not the mutable mailbox.
static int validReply(const KWSecret *p,uint32_t seq,uint32_t version,uint32_t row,uint8_t mode){
    if(!seq||!version||row>=KW_MAX||p->id!=KW_ID||p->request!=seq||
       p->snapshot!=version||p->selection!=row)return 0;
    if(mode==SEC_OPEN){if(p->length)return 0;}
    else if(mode<SEC_TWO||mode>SEC_MIXED||p->length<8||p->length>KW_LIMIT)return 0;
    for(unsigned i=0;i<KW_LIMIT;i++){
        uint8_t c=p->bytes[i];
        if(i<p->length?(c<32||c>126):c!=0)return 0;
    }
    return 1;
}
