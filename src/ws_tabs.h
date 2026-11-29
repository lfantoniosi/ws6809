#ifndef WS_TABS_H
#define WS_TABS_H
/* Native fixed tabs advance to the next four-column boundary. The override
 * is for comparisons with historical eight-column recovery fixtures. */
#ifndef WS_TAB_COLUMNS
#define WS_TAB_COLUMNS 4
#endif
#define WS_TAB_MASK (WS_TAB_COLUMNS-1)
#define WS_TAB_NEXT(column) (((column)|WS_TAB_MASK)+1)
#endif
