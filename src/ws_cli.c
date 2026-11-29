/* WordStar 3.3: a supplied filename starts a document edit. The native
 * -n switch is explicit; file extensions never choose a mode.
 * Reference manual p.1-17; installation manual p.5-2. */
#include "ws_cli.h"
#ifdef _CMOC_VERSION_
#include <cmoc.h>
#else
#include <string.h>
#endif
static int path_copy(char *out,const char *in,WSWord limit)
{
    WSWord i=0;
    while(in[i]){if(i==limit || (WSByte)in[i]<=32 || (WSByte)in[i]==127)return 0;out[i]=in[i];++i;}
    out[i]=0;return i!=0;
}
int ws_cli_parse(int argc,char **argv,WSCLI *out)
{
    int i,options=1;WSWord value,j;
    const char *arg;
    memset(out,0,sizeof(*out));out->document=255;out->limit=WS_DISK_LIMIT;strcpy(out->printer,"/p");
    for(i=1;i<argc;++i) {
        arg=argv[i];
        if(options && !strcmp(arg,"--")){options=0;continue;}
        if(options && arg[0]=='-') {
            if(!strcmp(arg,"--document"))out->document=255;
            else if(!strcmp(arg,"-n") || !strcmp(arg,"--non-document"))out->document=0;
            else if(!strcmp(arg,"--trace"))out->trace=1;
            else if(!strcmp(arg,"--full-redraw"))out->full=1;
            else if(!strcmp(arg,"--plain-print"))out->plain=1;
            else if(!strcmp(arg,"--printer")) {if(++i>=argc || !path_copy(out->printer,argv[i],65))return 0;}
            else if(!strcmp(arg,"--printer-baud")) {
                if(++i>=argc)return 0;
                if(!strcmp(argv[i],"1200"))out->baud=4;
                else if(!strcmp(argv[i],"9600"))out->baud=7;else return 0;
            } else if(!strcmp(arg,"--max-document-kib")) {
                if(++i>=argc)return 0;value=0;
                for(j=0;argv[i][j];++j){if(argv[i][j]<'0' || argv[i][j]>'9' || value>1638)return 0;value=value*10+argv[i][j]-'0';}
                if(!value || value>16384)return 0;
                out->limit=value==16384?WS_DISK_LIMIT:(WSOffset)value*1024UL;
            } else return 0;
        } else {
            if(out->launch || !path_copy(out->filename,arg,64))return 0;
            out->launch=1;
        }
    }
    return 1;
}
