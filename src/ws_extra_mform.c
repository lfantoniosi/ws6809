/* MailMerge print-time line former: PF/LM/RM/LS/OJ/IJ, with discretionary
 * formation beginning at a variable insertion and ending at a hard return. */
#include "ws_extra_common.h"
#include "ws_addon_io.h"
typedef struct {
    WSExtra *api;int path,error;WSWord used,columns,left,right,spacing;
    WSByte bytes[256],line[512],pf,active,justify,input_justify;
} Former;
static void emit(Former *f,const void *data,WSWord n)
{
    const WSByte *p=(const WSByte *)data;
    while(n-- && !f->error){f->bytes[f->used++]=*p++;if(f->used==256){f->error=file_write(f->api,(WSByte)f->path,f->bytes,256);f->used=0;}}
}
static void finish(Former *f,WSByte last)
{
    WSWord i,j,gaps=0,extra=0,remaining=0;WSByte space=32;
    if(!f->columns)return;
    for(i=0;i<f->left;++i)emit(f,&space,1);
    if(!last && f->justify) {
        for(i=0;i<f->columns;++i)if(f->line[i]==' ')++gaps;
        if(gaps && f->columns+f->left<f->right){extra=(f->right-f->left-f->columns)/gaps;remaining=(f->right-f->left-f->columns)%gaps;}
    }
    for(i=0;i<f->columns;++i){emit(f,f->line+i,1);if(f->line[i]==' '){for(j=0;j<extra;++j)emit(f,&space,1);if(remaining){emit(f,&space,1);--remaining;}}}
    for(i=0;i<f->spacing;++i)emit(f,"\r\n",2);f->columns=0;
}
static WSWord numeric(char *p,WSWord old,WSWord maximum)
{WSWord n=(WSWord)atoi(p);return n && n<=maximum?n:old;}
int ws_extra_entry(WSExtra *api,WSWord token)
{
    Former f;AddonReader input;WSOffset offset=0;WSByte c,following,soft=0,skip_lf=0;WSWord n,i,start,length,display;int source,got,command;
    char name[66],line[512],*p;WSWord left=65535,right=65535;WSByte oj=2;
    strcpy(name,api->state->addon_output);source=file_open(api,name,1,0);if(source<0)return notice(api,"Cannot read MailMerge work file.");
    memset(&f,0,sizeof(f));f.api=api;f.right=api->ruler->right_margin;f.spacing=1;f.pf=2;
    f.path=addon_temp(api,name,api->state->addon_output);
    if(f.path<0){close_file((WSByte)source);file_delete(api,name);return notice(api,"Cannot create formatted merge file.");}
    addon_reader(&input,api,source,api->scratch+5120);
    for(;;) {
        n=0;got=addon_read(&input,offset++,&c,1);if(skip_lf){skip_lf=0;if(got==1 && (c&127)==10)got=addon_read(&input,offset++,&c,1);}
        if(got<=0){if(got<0)f.error=1;break;}
        while((c&127)!=13 && (c&127)!=10) {
            if(n==511){f.error=1;break;}line[n++]=(char)c;
            got=addon_read(&input,offset++,&c,1);if(got!=1)break;
        }
        if(f.error || got<0){f.error=1;break;}line[n]=0;soft=(WSByte)(got==1 && c>=128);
        if((c&127)==13)skip_lf=1;
        if(n>=3 && line[0]=='.') {
            p=line+3;while(*p==' ')++p;
            command=addon_upper((WSByte)line[1])*256+addon_upper((WSByte)line[2]);
            if(command==0x4d56){if(f.pf)f.active=1;continue;}
            finish(&f,1);
            if(command==0x5046){f.pf=addon_upper((WSByte)*p)=='D'?2:((addon_upper((WSByte)p[1])=='N')?1:0);f.active=f.pf==1;continue;}
            if(command==0x4c4d){left=addon_upper((WSByte)*p)=='D'?65535:numeric(p,1,240)-1;continue;}
            if(command==0x524d){right=addon_upper((WSByte)*p)=='D'?65535:numeric(p,65,240);continue;}
            if(command==0x4c53){f.spacing=addon_upper((WSByte)*p)=='D'?1:numeric(p,1,9);continue;}
            if(command==0x4f4a){oj=addon_upper((WSByte)*p)=='D'?2:(addon_upper((WSByte)p[1])=='N');continue;}
            if(command==0x494a){f.input_justify=(WSByte)(addon_upper((WSByte)p[1])=='N');continue;}
            emit(&f,line,n);emit(&f,"\r\n",2);continue;
        }
        if(f.pf==1 || f.active) {
            if(!f.columns) {
                i=0;while(i<n && line[i]==' ')++i;f.left=left==65535?i:left;
                f.right=right==65535?api->ruler->right_margin:right;if(f.right<=f.left)f.right=f.left+1;
                f.justify=oj==2?f.input_justify:oj;
            }
            i=0;
            while(i<n) {
                while(i<n && (((WSByte)line[i]&127)==32 || line[i]==9))++i;start=i;display=0;
                while(i<n && (((WSByte)line[i]&127)!=32 && line[i]!=9)){if(((WSByte)line[i]&127)>=32)++display;++i;}
                length=i-start;if(!length)continue;
                if(f.columns && f.left+f.columns+1+display>f.right)finish(&f,0);
                if(f.columns && f.columns<511)f.line[f.columns++]=' ';
                while(start<i) {
                    following=(WSByte)line[start++]&127;
                    if(f.columns==511){f.error=1;break;}
                    if(following==30)continue;f.line[f.columns++]=following;
                }
                if(f.error)break;
            }
            if(!soft){if(f.columns)finish(&f,1);else emit(&f,"\r\n",2);f.active=f.pf==1;}
        } else {emit(&f,line,n);emit(&f,"\r\n",2);}
        if(f.error)break;
    }
    finish(&f,1);if(f.used && file_write(api,(WSByte)f.path,f.bytes,f.used))f.error=1;
    close_file((WSByte)source);if(close_file((WSByte)f.path))f.error=1;file_delete(api,name);
    if(f.error){file_delete(api,api->state->addon_output);return notice(api,"MailMerge formatting/write failed. Source files retained.");}
    return 13;
}
