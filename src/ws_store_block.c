#include "ws_store.h"
/* operation 0 move, 1 copy, 2 delete. No block-sized allocation. */
int ws_store_block(WSStream *s,WSOffset total,WSOffset begin,WSOffset end,WSOffset target,WSByte operation,
                   WSOffset limit,WSOffset *size,WSOffset *cursor)
{
    WSOffset count;
    int error;
    if(begin>=end || end>total || target>total || operation>2 || (operation!=2 && target>=begin && target<end))return WS_STORE_RANGE;
    count=end-begin;
    if(total>limit || (operation==1 && count>limit-total))return WS_STORE_LIMIT;
    *size=operation==1?total+count:operation==2?total-count:total;
    *cursor=operation==2?begin:operation==0 && target>=end?target-count:target;
#define RANGE(a,b) if((error=ws_store_range(s,(a),(b)))!=0)return error
    if(operation==2){RANGE(0,begin);RANGE(end,total);}
    else if(operation==1){RANGE(0,target);RANGE(begin,end);RANGE(target,total);}
    else if(target<begin){RANGE(0,target);RANGE(begin,end);RANGE(target,begin);RANGE(end,total);}
    else {RANGE(0,begin);RANGE(end,target);RANGE(begin,end);RANGE(target,total);}
#undef RANGE
    return 0;
}
