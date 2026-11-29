/* SpellStar 3.30's SPELSTAR.DCT: $1B02 index, $0983 five-bit unpacker. */
#ifndef WS_DICTIONARY_H
#define WS_DICTIONARY_H
#include "ws_store.h"
typedef struct {
    void *context;
    int (*read)(void *,WSOffset,WSByte *,WSWord);
    WSByte *header;
    WSOffset offset;
    WSWord count,bucket,left;
    WSByte kind,length,letter;
    WSOffset rows[35];
} WSDictionary;
int ws_dictionary_init(WSDictionary *);
int ws_dictionary_find(WSDictionary *,const char *);
int ws_dictionary_next(WSDictionary *,char *);
int ws_dictionary_compare(const char *,const char *);
#endif
