/* MailMerge overlay 13: $45AC command table, $4618 DF, $46C2 RP,
 * $475E SV, $4773 AV and $49BA RV. Native streamed implementation. */
#include "ws_extra_common.h"
#include "ws_addon_io.h"
typedef struct {char name[40],value[81];WSByte defined;} Variable;
typedef struct {int path,used,next;WSOffset position;WSWord repeat,pass;WSOffset data_start;WSByte data[128],until,cr;} MergeFile;
typedef struct {
    Variable vars[24];MergeFile files[5],data;WSByte variables,depth;
    WSWord used;int output,error;WSByte bytes[128];char data_name[66];
} Merge;
static int next(MergeFile *f,WSExtra *api)
{
    int c;
    if(f->next>=f->used){f->used=read_file(api,(WSByte)f->path,f->data,128);f->next=0;if(f->used<=0)return f->used<0?-2:-1;}
    c=f->data[f->next++];++f->position;return c==26?-1:c;
}
static int emit(Merge *m,WSExtra *api,const void *text,WSWord n)
{
    const WSByte *p=(const WSByte *)text;
    while(n-- && !m->error){m->bytes[m->used++]=*p++;if(m->used==128){m->error=file_write(api,(WSByte)m->output,m->bytes,128);m->used=0;}}
    return !m->error;
}
static char *spaces(char *p){while(*p==' ' || *p==9)++p;return p;}
static char *name(char *p,char *out)
{
    WSWord n=0;p=spaces(p);
    while((*p>='A' && *p<='Z') || (*p>='a' && *p<='z') || (*p>='0' && *p<='9') || *p=='_') {if(n<39)out[n++]=(char)addon_upper((WSByte)*p);++p;}
    out[n]=0;return spaces(p);
}
static Variable *variable(Merge *m,const char *key)
{
    WSByte i;for(i=0;i<m->variables;++i)if(!strcmp(m->vars[i].name,key))return m->vars+i;
    if(m->variables==24 || !key[0])return 0;
    i=m->variables++;strcpy(m->vars[i].name,key);m->vars[i].value[0]=0;m->vars[i].defined=0;return m->vars+i;
}
static int expand(Merge *m,WSExtra *api,const char *in,char *out,WSWord capacity,WSByte *changed)
{
    char key[40];WSWord n=0;const char *start,*value;Variable *v;
    while(*in) {
        if(*in!='&'){if(n==capacity)return 0;out[n++]=*in++;continue;}
        start=++in;if(*in=='&'){if(n==capacity)return 0;out[n++]='&';++in;continue;}
        in=name((char *)in,key);
        if(*in!='&'){if(n==capacity)return 0;out[n++]='&';in=start;continue;}++in;
        v=variable(m,key);if(!v)return 0;
        if(!v->defined) {
            /* Undefined values are requested just as in the original scanner. */
            if(!prompt(api,key,v->value,80))return 0;v->defined=1;
        }
        value=v->value;*changed=1;
        if(!*value && *in=='\\') {out[n]=0;return 1;}
        while(*value){if(n==capacity)return 0;out[n++]=*value++;}
    }
    out[n]=0;return 1;
}
static int field(MergeFile *f,WSExtra *api,char *out)
{
    int c,quoted=0;WSWord n=0;
    do{c=next(f,api);}while(c==' ' || c==13 || c==10);
    if(c<0){out[0]=0;return c==-2?-1:0;}
    if(c=='"'){quoted=1;c=next(f,api);}
    for(;;) {
        if(c<0)break;
        if(quoted && c=='"') {
            c=next(f,api);if(c!='"'){quoted=0;break;}
        } else if(!quoted && (c==',' || c==13 || c==10))break;
        if(n==80)return -1;out[n++]=(char)(c&127);c=next(f,api);
    }
    out[n]=0;
    if(!quoted && c>=0 && c!=',' && c!=13 && c!=10){while(c==' ')c=next(f,api);if(c!=',' && c!=13 && c!=10 && c>=0)return -1;}
    return c==-2?-1:1;
}
static int push(Merge *m,WSExtra *api,const char *file)
{
    MergeFile *f;if(m->depth==5)return 0;f=m->files+m->depth;memset(f,0,sizeof(*f));f->repeat=f->pass=1;
    f->path=file_open(api,file,1,0);if(f->path<0)return 0;++m->depth;return 1;
}
static int data_more(MergeFile *f,WSExtra *api)
{
    WSOffset position=f->position;int c;
    do{c=next(f,api);}while(c==' ' || c==13 || c==10);
    if(seek32((WSByte)f->path,position))return -1;f->position=position;f->used=f->next=0;return c>=0;
}
static int process(WSExtra *api)
{
    Merge *m=(Merge *)api->scratch;MergeFile *f;Variable *v;
    char line[256],expanded[512],key[40],label[81],*p,*q;WSWord n,length;WSByte changed,ending[2],ends;int c,i,more;
    memset(m,0,sizeof(*m));m->data.path=-1;
    m->output=addon_temp(api,api->state->addon_input,api->state->addon_output);
    if(m->output<0)return notice(api,"Cannot create MailMerge work file.");
    if(!push(m,api,api->state->addon_input))m->error=1;
    api->clear();api->position(1,0);api->text("MailMerge - Reading ");api->text(api->state->addon_input);api->flush();
    while(m->depth && !m->error) {
        if(api->pending()){c=api->key();if(c==21 || c==27){m->error=4;break;}}
        f=m->files+m->depth-1;n=0;ends=0;c=next(f,api);
        /* Ignore only the LF paired with a preceding CR, across buffer reads. */
        if(f->cr){f->cr=0;if((c&127)==10)c=next(f,api);}
        if(c==-2){m->error=1;break;}
        if(c<0) {
            more=f->until && m->data.path>=0?data_more(&m->data,api):0;
            if(more<0){m->error=1;break;}
            if(more || (!f->until && f->pass<f->repeat)) {
                if(f->until && m->data.position==f->data_start){m->error=1;break;}
                f->data_start=m->data.position;if(m->depth==1)emit(m,api,".PA\r\n",5);++f->pass;if(seek32((WSByte)f->path,0)){m->error=1;break;}f->position=0;f->used=f->next=0;f->cr=0;continue;
            }
            close_file((WSByte)f->path);--m->depth;continue;
        }
        while(c>=0 && (c&127)!=13 && (c&127)!=10) {
            if(n==255){m->error=2;break;}line[n++]=(char)c;c=next(f,api);
        }
        if(c==-2)m->error=1;if(m->error)break;
        if(c>=0){ending[0]=(WSByte)c;ends=1;if((c&127)==13){f->cr=1;ending[1]=10;ends=2;}}
        line[n]=0;changed=0;
        if(!expand(m,api,line,expanded,511,&changed)){m->error=2;break;}
        p=spaces(expanded+((expanded[0]=='.' && n>=3)?3:0));
        if(n>=3 && line[0]=='.') {
            i=addon_upper((WSByte)line[1])*256+addon_upper((WSByte)line[2]);
            if(i==0x4446) {
                q=p;while(*q && *q!=' ')++q;*q=0;
                if(strcmp(m->data_name,p) || m->data.path<0) {
                    if(m->data.path>=0)close_file((WSByte)m->data.path);memset(&m->data,0,sizeof(m->data));if(strlen(p)>65){m->error=2;break;}strcpy(m->data_name,p);
                    m->data.path=file_open(api,p,1,0);if(m->data.path<0){m->error=3;break;}
                }
                f->until=1;more=data_more(&m->data,api);
                if(more<0){m->error=3;break;}
                if(!more){close_file((WSByte)f->path);--m->depth;}
                continue;
            }
            if(i==0x5256) {
                if(m->data.path<0){m->error=3;break;}
                while(*p){p=name(p,key);v=variable(m,key);if(!v || field(&m->data,api,v->value)<0){m->error=2;break;}v->defined=1;if(*p==',')++p;else if(*p){m->error=2;break;}}
                continue;
            }
            if(i==0x5356 || i==0x4156) {
                label[0]=0;
                if(i==0x4156 && *p=='"'){q=++p;while(*p && *p!='"')++p;length=(WSWord)(p-q);if(length>80)length=80;memcpy(label,q,length);label[length]=0;if(*p)++p;p=spaces(p);if(*p==',')++p;}
                p=name(p,key);v=variable(m,key);if(!v){m->error=2;break;}if(*p==',' || *p=='=')++p;p=spaces(p);v->defined=1;
                if(i==0x5356){if(strlen(p)>80){m->error=2;break;}strcpy(v->value,p);}
                else {length=80;if(*p){length=(WSWord)atoi(p);if(!length || length>80)length=80;}if(!prompt(api,label[0]?label:key,v->value,(WSByte)length)){m->error=4;break;}}
                continue;
            }
            if(i==0x4649){q=p;while(*q && *q!=' ')++q;*q=0;if(!push(m,api,p)){m->error=3;break;}continue;}
            if(i==0x5250){if(*p){f->until=0;f->repeat=(WSWord)atoi(p);if(!f->repeat)f->repeat=1;}else if(m->data.path>=0)f->until=1;else{m->error=2;break;}continue;}
            if(i==0x444d || i==0x4353){if(i==0x4353)api->clear();api->position(3,0);api->text(p);api->flush();continue;}
            if(i==0x4947 || line[1]=='.')continue;
            if(i==0x4558){while(m->depth)close_file((WSByte)m->files[--m->depth].path);break;}
        }
        if(changed && !emit(m,api,".MV\r\n",5))break;
        emit(m,api,expanded,(WSWord)strlen(expanded));emit(m,api,ending,ends);
    }
    while(m->depth)close_file((WSByte)m->files[--m->depth].path);
    if(m->data.path>=0)close_file((WSByte)m->data.path);
    if(m->used && file_write(api,(WSByte)m->output,m->bytes,m->used))m->error=1;
    if(close_file((WSByte)m->output))m->error=1;
    if(m->error){file_delete(api,api->state->addon_output);return notice(api,m->error==2?"MailMerge variable, nesting or line limit exceeded.":m->error==3?"Cannot open MailMerge data or inserted file.":m->error==4?"MailMerge cancelled.":"MailMerge I/O failed. Source files retained.");}
    return 10;
}
int ws_extra_entry(WSExtra *api,WSWord token)
{
    if(!prompt(api," NAME OF FILE TO MERGE-PRINT? ",api->state->addon_input,65) || !api->state->addon_input[0])return 1;
    return process(api);
}
