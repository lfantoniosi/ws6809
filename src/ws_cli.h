#ifndef WS_CLI_H
#define WS_CLI_H
#include "ws_store.h"
typedef struct {
    char filename[66],printer[66];
    WSOffset limit;
    WSByte document,launch,trace,full,plain,baud;
} WSCLI;
int ws_cli_parse(int,char **,WSCLI *);
#endif
