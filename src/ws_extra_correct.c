/* SpellStar correction actions documented in the original training guide:
 * F fix in the editor; B bypass; I ignore; D/S select dictionary additions. */
#include "ws_extra_common.h"
#include "ws_addon_io.h"
#include "ws_spell_text.h"
static int add_name(WSExtra *api,char *out)
{
    const char *source=api->disk_name;WSWord i,last=0,dot=0,end;
    for(i=0;source[i] && source[i]!=13;++i){if(source[i]=='/'){last=i+1;dot=0;}else if(source[i]=='.')dot=i;}
    end=dot?dot:i;if(end-last>25)end=last+25;if(end>61)return 0;
    memcpy(out,source,end);strcpy(out+end,".ADD");return 1;
}
static int selected(WSExtra *api,const char *file,const char *word)
{
    AddonReader reader;WSByte record[2];char text[40];WSOffset offset=0;int path=file_open(api,file,1,0),got;
    if(path<0)return 0;addon_reader(&reader,api,path,api->scratch+5120);
    while((got=addon_read(&reader,offset,record,2))==2) {
        if(record[0]==26)break;
        if(!record[1] || record[1]>38)break;
        if(addon_read(&reader,offset+2,(WSByte *)text,record[1])!=record[1])break;
        text[record[1]]=0;offset+=2+record[1];
        if((record[0]=='D' || record[0]=='S' || record[0]=='I') && !strcmp(text,word)){close_file((WSByte)path);return 1;}
    }
    close_file((WSByte)path);return 0;
}
static int append(WSExtra *api,const char *file,const char *word,WSByte action)
{
    WSByte record[41];AddonReader reader;WSOffset offset=0;int path=file_open(api,file,3,0),got;
    if(path==-216)path=file_open(api,file,3,1);if(path<0)return 0;
    addon_reader(&reader,api,path,api->scratch+5120);
    while((got=addon_read(&reader,offset,record,2))>0) {
        if(record[0]==26)break;
        if(got!=2 || (record[0]!='D' && record[0]!='S' && record[0]!='I') || !record[1] || record[1]>38 || addon_read(&reader,offset+2,record+2,record[1])!=record[1]){close_file((WSByte)path);return 0;}
        offset+=2+record[1];
    }
    if(got<0 || seek32((WSByte)path,offset)){close_file((WSByte)path);return 0;}
    record[0]=action;record[1]=(WSByte)strlen(word);memcpy(record+2,word,record[1]);
    record[record[1]+2]=26;got=file_write(api,(WSByte)path,record,record[1]+3);if(close_file((WSByte)path))got=1;
    return !got;
}
int ws_extra_entry(WSExtra *api,WSWord token)
{
    WSNavigation *n=api->navigation;char word[40],file[66];WSWord length=0,span=0,p=n->position;WSByte c;int action,join=0,paired=0;
    while(p+span<n->size && length<38) {
        c=addon_upper(n->text[p+span]);
        if(spell_letter(c) || c==39){word[length++]=(char)c;join=paired=0;}
        else if(spell_style(c)){}
        else if(c==30)join=1;
        else if(join && n->text[p+span]>=128 && (c==13 || c==10))paired=c==13;
        else if(paired && c==10)paired=0;
        else break;
        ++span;
    }
    word[length]=0;api->state->spell_prompt=0;
    if(!length || !add_name(api,file))return 1;
    strcpy(api->state->spell_words,file);
    if(selected(api,file,word))return 14;
    for(;;) {
        api->position(1,0);api->text("SpellStar  F Fix  B Bypass  I Ignore  D Dictionary  S Supplement");
        api->position(23,0);api->text("Word: ");api->text(word);api->text("  Action (F/B/I/D/S)? ");
        action=addon_upper((WSByte)api->key());
        if(action=='F' || action==21 || action==27){api->clear();return 1;}
        if(action=='B') {
            c='@';if(!api->replace(n,p,p,&c,1))return notice(api,"Cannot retain spelling flag: buffer full.");
            n->position=p+span+1;api->clear();return 14;
        }
        if(action=='D' || action=='S' || action=='I') {
            if(action!='I' && !confirm(api,action=='D'?"Add to dictionary?":"Add to supplement?"))continue;
            if(!append(api,file,word,(WSByte)action))return notice(api,"Cannot write spelling selections. Word retained in text.");
            api->clear();return 14;
        }
    }
}
