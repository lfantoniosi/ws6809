#ifndef WS_STATUS_H
#define WS_STATUS_H
#include "ws_screen.h"
typedef struct {
    WSByte *data;
    WSWord length, limit;
    WSByte attribute_mask, keep_mask;
} WSStatusBuffer;
/* $2813 prefix echo and non-editing $27A4..$2810 status header. */
typedef struct {
    WSByte previous_visible;
    WSWord previous_keys, current_keys;
    WSByte third_key, print_paused, printing, document;
    const WSByte *printing_name;
} WSOpeningStatus;
void ws_status_prefix(WSStatusBuffer *, const WSOpeningStatus *);
void ws_status_opening(WSStatusBuffer *, const WSOpeningStatus *, const WSByte *resident_text, WSByte width);
/* Values are named application fields, not an emulated register set. */
typedef struct {
    WSOpeningStatus common;
    WSByte spacing_option, insert, margin_release, fit_adjustment;
    WSByte page_option, page_option_mask, decimal, column_marker;
    WSWord page, page_line, file_line, column;
    unsigned long negative_file_character;
    const WSByte *filename;
    const WSByte *notification;
    WSWord notification_column;
} WSEditorStatus;
typedef struct {WSByte start[3],length[3];} WSStatusFields;
/* The editor scratch buffer needs at least 82 bytes and limit >= 80,
 * including when only its first 40 columns are sent to the terminal. */
void ws_status_editor(WSStatusBuffer *, WSEditorStatus *, const WSByte *resident_text,
                      const WSByte *editor_text, const WSByte *fcb_name, WSByte width);
void ws_status_editor_fields(WSStatusBuffer *,WSEditorStatus *,const WSByte *,
                            const WSByte *,const WSByte *,WSByte,WSStatusFields *);
void ws_status_character(WSStatusBuffer *, WSByte);
void ws_status_string(WSStatusBuffer *, const WSByte *);
void ws_status_pad(WSStatusBuffer *, WSByte);
void ws_status_word(WSStatusBuffer *, WSWord);
#endif
