/* Character presentation from editor $5342..$5430 and $55CA..$5663.
 * Cursor placement and style/block boundaries retain typed native callees.
 */
#ifndef WS_CHARACTER_H
#define WS_CHARACTER_H
#include "ws_text.h"
typedef struct {
    WSTextRun *run;
    WSByte *line, *map;
    const WSByte *control_classes;
    WSByte width, advance, show_controls, keep_mask, soft_marker, hidden_space;
    WSByte style_hold, overflowed, cursor_recorded, cursor_scroll, row_matches_cursor;
    WSByte line_offset, map_offset, overflow_base, restart;
} WSCharacter;
typedef struct {
    void *context;
    void (*pump)(void *,WSCharacter *);
    void (*boundary)(void *,WSCharacter *);
    void (*cursor)(void *,WSCharacter *,WSByte screen_column);
    void (*retain_cursor)(void *,WSCharacter *);
} WSCharacterIO;
void ws_character(WSCharacter *,const WSCharacterIO *,WSByte);
void ws_character_decoration(WSCharacter *,const WSCharacterIO *,WSByte);
#endif
