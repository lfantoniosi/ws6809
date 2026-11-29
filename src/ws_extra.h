/* Shared context for native OS-9 subroutine modules. No guest CPU state. */
#ifndef WS_EXTRA_H
#define WS_EXTRA_H
#include "ws_navigation.h"
#include "ws_view.h"
#include "ws_activity.h"
#include "ws_store.h"
#include "ws_ruler.h"
#include "ws_row.h"
#include "ws_message.h"
#define WS_UI 0
#define WS_EDIT 1
#define WS_FILES 2
#define WS_FORMAT 3
#define WS_PRINT 4
#define WS_RECT 5
#define WS_DISK 6
#define WS_DBLOCK 7
#define WS_DSEARCH 8
#define WS_START 9
#define WS_BROWSE 10
#define WS_WINDOW 11
#define WS_MERGE 12
#define WS_SPELL 13
#define WS_DICT 14
#define WS_MFORM 15
#define WS_SCHECK 16
#define WS_PUBLISH 17
#define WS_CORRECT 18
#define WS_SAVEFILE 19
#define WS_REPLACE 20
#define WS_MODULE_COUNT 21
#define WS_CORRECTION 0xf411
#define WS_MERGED 0xf410
#define WS_OPEN_ERROR 0xf40a
#define WS_SAVE_ERROR 0xf40b
#define WS_DATA_DIRECTORY 0xf40c
#define WS_MENU 0xf408
#define WS_RAW 0xf409
#define WS_ARGUMENTS 0xf407
#define WS_DISK_RELOAD 0xf406
#define WS_SETUP 0xf400
#define WS_DISK_OPEN 0xf401
#define WS_DISK_PRE 0xf402
#define WS_DISK_POST 0xf403
#define WS_DISK_CLOSE 0xf404
#define WS_DISK_FLUSH 0xf405
#define WS_DIRECTORY 0xf100
#define WS_STARTUP 0xf180
#define WS_FILENAME 0xf181
#define WS_SAVE 0xf200
#define WS_OPEN 0xf201
#define WS_WRAP 0xf300
#define WS_RETURN 0xf301
#define WS_DECIMAL 0xf302
#define WS_QUOTE 0x65e9

typedef struct {
    WSDisk disk,disk_undo;
    WSOffset disk_target;
    WSWord find_repeats;WSByte find_first,disk_action,launch,launch_document;
    WSOffset disk_limit;
    char find[81],replacement[81],printer[66],dictionary[66],directory[66];
    WSByte find_options,replace_mode,help_level,column_block,alternate_help,plain_print,help_active,printer_baud;
    WSWord print_page_length,print_margin;
    WSWord last_token,decimal_gap,decimal_start;
    WSByte decimal_active,scroll_delay,paragraph_indent,base_margin,justify_alternate;
    WSWord disk_behind;
    WSByte disk_keep_view;
    char addon_input[66],addon_output[66],spell_dictionary[66],spell_supplement[66],spell_words[66];
    char addon_target[66];
    WSByte spell_active,spell_maintenance,addon_action,spell_prompt;
    WSOffset spell_total,spell_errors,spell_skipped;
} WSExtraState;
typedef struct {
    int argc;char **argv;WSByte *trace,*full,*inspector;
    WSNavigation *navigation;
    WSScreen *screen;
    WSByte *directory_enabled;
    WSRuler *ruler;
    WSRowOptions *row_options;
    WSMessage *message;
    WSExtraState *state;
    WSByte *tabs,*fcb,*resident_text,*directory_entry,*scratch,*terminal_options;
    WSByte *directory_names;
    char *disk_name,*filename;
    WSByte document_mode,first_key,second_key;
    WSWord cursor_column;
    int (*key)(void);
    void (*clear)(void);
    void (*flush)(void);
    void (*activity)(WSByte,WSWord);
    void (*text)(const char *);
    void (*literal)(const WSByte *,WSWord);
    void (*position)(WSByte,WSByte);
    void (*glyph)(WSByte);
    void (*catalog)(WSWord);
    void (*status)(WSByte);
    void (*clear_eol)(WSScreen *);
    int (*pending)(void);
    int (*redraw)(void);
    int (*apply)(WSNavigation *,WSWord);
    int (*type)(WSNavigation *,WSByte);
    WSWord (*column)(const WSNavigation *);
    WSWord (*line_start)(const WSNavigation *,WSWord);
    WSWord (*line_end)(const WSNavigation *,WSWord);
    WSWord (*next_line)(const WSNavigation *,WSWord);
    WSWord (*previous_line)(const WSNavigation *,WSWord);
    int (*replace)(WSNavigation *,WSWord,WSWord,const WSByte *,WSWord);
    void (*changed)(WSNavigation *,WSWord,WSWord,WSWord,short);
    WSView *view;
} WSExtra;
#endif
