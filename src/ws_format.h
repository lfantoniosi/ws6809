#ifndef WS_FORMAT_H
#define WS_FORMAT_H
#include "ws_dispatch.h"
typedef struct {WSWord left,right;WSByte spacing,justify;const WSByte *classes;WSByte *alternate;} WSFormat;
/* Format one hard-return-delimited paragraph, joining its soft-return lines.
 * Work is independent of the document, so capacity failure is atomic. */
int ws_format_paragraph(const WSByte *,WSWord,WSWord,WSWord,WSByte *,WSWord,
                        const WSFormat *,WSWord *,WSWord *,WSWord *);
#endif
