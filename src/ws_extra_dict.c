/* Dictionary maintenance uses a sorted native index; the supplied packed
 * dictionary remains a valid input and is never modified in place. */
#include "ws_extra_common.h"
#include "ws_addon_io.h"
#include "ws_dictionary.h"
static int put(WSExtra *api,int path,WSOffset offset,const void *data,WSWord size)
{return seek32((WSByte)path,offset) || file_write(api,(WSByte)path,data,size);}
static int resize(int path,WSOffset size)
{
    WSByte error,p=(WSByte)path;WSWord high=(WSWord)(size>>16),low=(WSWord)size;
    asm { lda :p
          ldb #2
          ldx :high
          pshs u
          ldu :low
          os9 $8e
          puls u
          bcs @error
          clrb
@error    stb :error }
    return error;
}
/* Combine toggles each distinct input word once, as the original sort does. */
static int seen(WSExtra *api,int path,WSOffset end,const char *word,WSByte selected)
{
    AddonReader r;WSDictionary d;char old[40];int got;
    addon_reader(&r,api,path,api->scratch+4608);memset(&d,0,sizeof(d));d.context=&r;d.read=addon_read;d.header=api->scratch+2048;
    if(!ws_dictionary_init(&d))return 0;
    while(d.offset<end && (got=ws_dictionary_next(&d,old))>0)if((d.kind!=3 || d.letter==selected) && !strcmp(old,word))return 1;
    return 0;
}
static int update(WSExtra *api,int path,WSWord *count,const char *word,WSByte mode)
{
    WSWord lo=0,hi=*count,mid,width;WSOffset start,end;char value[40];int cmp,found=0;
    while(lo<hi) {
        mid=lo+(hi-lo)/2;if(seek32((WSByte)path,8UL+(WSOffset)mid*40) || read_file(api,(WSByte)path,(WSByte *)value,40)!=40)return 0;
        value[39]=0;cmp=ws_dictionary_compare(value,word);if(!cmp){lo=mid;found=1;break;}if(cmp<0)lo=mid+1;else hi=mid;
    }
    if((mode=='A' && found) || (mode=='T' && !found))return 1;
    start=8UL+(WSOffset)lo*40;end=8UL+(WSOffset)*count*40;
    if(found) {
        while(start+40<end){width=end-start-40>512?512:(WSWord)(end-start-40);if(seek32((WSByte)path,start+40) || read_file(api,(WSByte)path,api->scratch+5120,width)!=width || put(api,path,start,api->scratch+5120,width))return 0;start+=width;}
        --*count;return !resize(path,end-40);
    }
    if(*count==65535)return 0;
    while(end>start){width=end-start>512?512:(WSWord)(end-start);end-=width;if(seek32((WSByte)path,end) || read_file(api,(WSByte)path,api->scratch+5120,width)!=width || put(api,path,end+40,api->scratch+5120,width))return 0;}
    memset(value,0,40);strcpy(value,word);if(put(api,path,start,value,40))return 0;++*count;return 1;
}
static int maintain(WSExtra *api,char mode,const char *target,WSByte list)
{
    WSExtraState *s=api->state;WSDictionary d;AddonReader reader;WSWord count=0;WSByte header[8]={'W','S','D','1',0,0,0,0};
    char temporary[66],word[40];int path,in=-1,words=-1,got=0,error=0;WSWord row=4;WSOffset before=0;
    path=addon_temp(api,target,temporary);if(path<0)return notice(api,"Cannot create dictionary work file.");
    if(file_write(api,(WSByte)path,header,8))error=1;
    if(mode!='N' && !error) {
        in=file_open(api,s->spell_dictionary,1,0);if(in<0)in=file_open(api,s->spell_dictionary,5,0);
        if(in<0)error=1;
        else {
            addon_reader(&reader,api,in,api->scratch+4096);d.context=&reader;d.read=addon_read;d.header=api->scratch;
            if(!ws_dictionary_init(&d))error=1;
            else while((got=ws_dictionary_next(&d,word))>0) {
                WSWord n=(WSWord)strlen(word);memset(word+n,0,40-n);
                if(count==65535 || file_write(api,(WSByte)path,word,40)){error=1;break;}++count;
                if(list&1){api->position((WSByte)row++,0);api->text(word);if(row==22){if(api->key()==21){error=1;break;}api->clear();row=4;}}
            }
            if(got<0)error=1;close_file((WSByte)in);
        }
    }
    if(close_file((WSByte)path))error=1;
    path=error?-1:file_open(api,temporary,3,0);
    if(path<0)error=1;
    if(!error && mode!='L') {
        words=file_open(api,s->spell_words,1,0);
        if(words<0)error=1;
        else {
            addon_reader(&reader,api,words,api->scratch+4096);memset(&d,0,sizeof(d));d.context=&reader;d.read=addon_read;d.header=api->scratch;
            if(!ws_dictionary_init(&d))error=1;
            while((got=ws_dictionary_next(&d,word))>0) {
                if(d.kind==3 && d.letter!=(list&2?'S':'D')){before=d.offset;continue;}
                if(!(mode=='C' && seen(api,words,before,word,(WSByte)(list&2?'S':'D'))) && !update(api,path,&count,word,(WSByte)(mode=='N'?'A':mode))){error=1;break;}
                before=d.offset;
            }
            if(got<0)error=1;close_file((WSByte)words);
        }
    }
    header[4]=(WSByte)(count>>8);header[5]=(WSByte)count;
    if(path>=0){if(put(api,path,0,header,8))error=1;if(close_file((WSByte)path))error=1;}
    if(error){file_delete(api,temporary);return notice(api,"Dictionary update failed. Original dictionary retained.");}
    strcpy(s->addon_output,temporary);strcpy(s->addon_target,target);s->addon_action=2;
    return 12;
}
int ws_extra_entry(WSExtra *api,WSWord token)
{
    WSExtraState *s=api->state;char target[66],mode='A';WSByte list=0;int c;
    strcpy(s->spell_words,s->addon_input);strcpy(target,s->spell_dictionary);
    for(;;) {
        api->clear();api->position(1,0);api->text("SpellStar - DICTIONARY MAINTENANCE");
        api->position(4,0);api->text("F - Word file: ");api->text(s->spell_words);
        api->position(6,0);api->text("D - Dictionary: ");api->text(s->spell_dictionary);
        api->position(8,0);api->text("U - New/updated dictionary: ");api->text(target);
        api->position(10,0);api->text("N new; A add; T delete; C combine add/delete; L list");
        api->position(12,0);api->text("Selected: ");api->glyph((WSByte)mode);api->text(list&1?"  listing on":"  listing off");
        api->position(13,0);api->text(list&2?"S - Use S words from .ADD: YES":"S - Use S words from .ADD: NO");
        api->position(14,0);api->text("Return starts; X returns to Operations");c=addon_upper((WSByte)api->key());
        if(c=='X' || c==21 || c==27)return 8;
        if(c=='F')prompt(api," WORD FILE? ",s->spell_words,65);
        if(c=='D')prompt(api," DICTIONARY TO UPDATE? ",s->spell_dictionary,65);
        if(c=='U')prompt(api," NEW / UPDATED DICTIONARY? ",target,65);
        if(c=='N' || c=='A' || c=='T' || c=='C')mode=(char)c;
        if(c=='L')list^=1;
        if(c=='S')list^=2;
        if(c==13){if(target[0])return maintain(api,mode,target,list);return 8;}
    }
}
