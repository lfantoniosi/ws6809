/* Recovered from resident $2E00..$2E1E, original/WS.COM.
 * Review alongside build/recovery/resident/decompiled.c and instructions.tsv.
 * $2E02/$2E09 select tables $333B/$6335 when the token's high byte is 1/2.
 * $2E0F..$2E16 read a little-endian overlay-id/entry-offset pair at the
 * token's BYTE offset. Other tokens dispatch directly at $2E1E.
 * Stack restoration and 8080 flags are not part of this source interface.
 */
#include "ws_dispatch.h"

void ws_resolve_dispatch(WSWord token, const WSByte *resident_commands,
                         const WSByte *editor_commands, WSDispatch *result)
{
    const WSByte *entry;
    switch (token >> 8) {
    case 1:
        entry = resident_commands + (token & 255);
        break;
    case 2:
        entry = editor_commands + (token & 255);
        break;
    default:
        result->is_overlay = 0;
        result->target = token;
        return;
    }
    result->is_overlay = 1;
    result->target = (WSWord)entry[0] | ((WSWord)entry[1] << 8);
}
