/* Transaction output only: callers publish the destination after complete I/O.
 * Document and block offsets are 32-bit; the streaming buffer is 512 bytes. */
#include "ws_store.h"
int ws_store_range(WSStream *s,WSOffset begin,WSOffset end)
{
    WSWord count;
    if(begin>end)return WS_STORE_RANGE;
    while(begin<end) {
        count=end-begin>512?512:(WSWord)(end-begin);
        if(s->read(s->context,begin,s->buffer,count)!=count || s->write(s->context,s->buffer,count))return WS_STORE_IO;
        begin+=count;
    }
    return 0;
}
int ws_store_replace(WSStream *s,WSOffset total,WSOffset begin,WSOffset end,const WSByte *text,WSWord count,WSOffset *size)
{
    int error;
    if(begin>end || end>total)return WS_STORE_RANGE;
    if(count>WS_DISK_LIMIT-(total-(end-begin)))return WS_STORE_LIMIT;
    *size=total-(end-begin)+count;
    error=ws_store_range(s,0,begin);if(error)return error;
    if(count && s->write(s->context,text,count))return WS_STORE_IO;
    return ws_store_range(s,end,total);
}
WSOffset ws_store_rebase(WSOffset p,WSOffset begin,WSOffset end,WSOffset new_end,WSByte right)
{
    if(p>end || (p==end && (right || end!=begin)))return p-end+new_end;
    if(p>begin)return begin;
    return p;
}
