#ifndef WS_MESSAGE_H
#define WS_MESSAGE_H
#include "ws_screen.h"

/* Two explicit data resources, not a guest address space. Imported pointer
 * operands refer only to these UI resources and named application variables.
 */
typedef struct {
    const WSByte *resident_text; WSWord resident_size;
    const WSByte *messages; WSWord messages_size;
    const WSByte *catalog; WSWord catalog_size;
    WSByte options[12]; /* original installed $021B..$0226 option bytes */
    WSByte document_flag, printing_flag, print_paused;
    WSByte input_fcb[12];
    WSScreen *screen;
    void *context;
    void (*prompt_action)(void *, WSByte); /* code $18's remaining UI callees */
    WSByte error;
    /* Native resource paging for OS-9's 64K process space. The callback
     * reads message-file data only; the resident parser is unchanged. */
    WSByte (*read_message)(void *, WSWord);
    const WSByte *literal; WSWord literal_size;
} WSMessage;

/* Message references are native offsets in the relocated catalog. */
void ws_print_catalog(WSMessage *message, WSWord catalog_offset);
/* Source 0 is resident UI data at original $0834; source 1 is WSMSGS.OVR;
 * source 2 is the explicitly supplied literal resource (startup/prompt data). */
void ws_print_message_stream(WSMessage *message, WSByte source, WSWord offset);
#endif
