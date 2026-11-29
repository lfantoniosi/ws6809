/* Native SpellStar operations; original entry $034D, checker $151F/$194D.
 * The original dictionary is decoded by ws_dictionary.c, never emulated. */
#include "ws_extra_common.h"
#include "ws_addon_io.h"
#include "ws_spell_text.h"
#include "ws_dictionary.h"
typedef struct {WSExtra *api;int path,error;WSByte data[256];WSWord used;} SpellOutput;
static void output(SpellOutput *o,const WSByte *bytes,WSWord n)
{
    while(n--){o->data[o->used++]=*bytes++;if(o->used==256){if(!o->error)o->error=file_write(o->api,(WSByte)o->path,o->data,256);o->used=0;}}
}
static int dictionary(WSExtra *api,const char *name,AddonReader *r,WSDictionary *d,WSByte *header,WSByte *buffer)
{
    int path=file_open(api,name,1,0);
    if(path<0)path=file_open(api,name,5,0);
    if(path<0)return 0;addon_reader(r,api,path,buffer);d->context=r;d->read=addon_read;d->header=header;
    if(ws_dictionary_init(d))return 1;close_file((WSByte)path);return 0;
}
int ws_extra_entry(WSExtra *api,WSWord token)
{
    WSExtraState *s=api->state;WSDictionary main,supp;AddonReader mr,sr,input;SpellOutput out;
    char word[40];WSByte raw[80],c,mark='@';WSWord length,stored;WSOffset offset=0,total=0,errors=0,skipped=0;
    int source,path,has_supp=0,found,got,choice,bol=1,dot=0,join=0,paired=0,overflow=0,marked=0;
    if(!dictionary(api,s->spell_dictionary,&mr,&main,api->scratch,api->scratch+4096))return notice(api,"Cannot read main dictionary.");
    if(s->spell_supplement[0]) {
        has_supp=dictionary(api,s->spell_supplement,&sr,&supp,api->scratch+2048,api->scratch+4608);
        if(!has_supp){close_file((WSByte)mr.path);return notice(api,"Cannot read supplemental dictionary.");}
    }
    source=file_open(api,s->addon_input,1,0);path=source<0?-1:addon_temp(api,s->addon_input,s->addon_output);
    if(source<0 || path<0){if(source>=0)close_file((WSByte)source);close_file((WSByte)mr.path);if(has_supp)close_file((WSByte)sr.path);return notice(api,"Cannot open source or create spelling work file.");}
    addon_reader(&input,api,source,api->scratch+5120);memset(&out,0,sizeof(out));out.api=api;out.path=path;
    api->clear();api->position(1,0);api->text("SpellStar - Checking ");api->text(s->addon_input);api->flush();
    word[0]=0;got=addon_read(&input,offset++,&c,1);
    while(got==1 && c!=26 && !out.error) {
        if(api->pending()){choice=api->key();if(choice==21 || choice==27){out.error=-3;break;}}
        if(bol){dot=(c=='.');bol=0;}
        if(!dot && spell_letter(c)) {
            length=stored=0;join=paired=overflow=0;
            while(got==1) {
                if(spell_letter(c) || c==39){if(length<38)word[length]=(char)addon_upper(c);if(length<39)++length;join=paired=0;}
                else if(spell_style(c)){}
                else if((c&127)==30)join=1;
                else if(join && c>=128 && ((c&127)==13 || (c&127)==10))paired=(c&127)==13;
                else if(paired && (c&127)==10)paired=0;
                else break;
                if(stored==80){output(&out,raw,stored);stored=0;overflow=1;}
                raw[stored++]=c;got=addon_read(&input,offset++,&c,1);
            }
            word[length<38?length:38]=0;++total;
            found=length>=39 || overflow?1:ws_dictionary_find(&main,word);
            if(length>=39 || overflow)++skipped;
            if(found==0 && has_supp)found=ws_dictionary_find(&supp,word);
            if(found<0){if(!out.error)out.error=-1;break;}
            if(!found){if(!marked)output(&out,&mark,1);++errors;}
            output(&out,raw,stored);marked=0;
        } else {
            output(&out,&c,1);if(c=='@')marked=1;else if(!spell_style(c))marked=0;if((c&127)==13 || (c&127)==10){bol=1;dot=0;}
            got=addon_read(&input,offset++,&c,1);
        }
    }
    if(got<0 && !out.error)out.error=-2;
    if(out.used && !out.error)out.error=file_write(api,(WSByte)path,out.data,out.used);
    choice=close_file((WSByte)path);if(choice && !out.error)out.error=choice;
    close_file((WSByte)source);close_file((WSByte)mr.path);if(has_supp)close_file((WSByte)sr.path);
    if(out.error){
        file_delete(api,s->addon_output);api->position(3,0);
        api->text(out.error==-1?"Spelling dictionary lookup failed.":out.error==-2?"Spelling source read failed.":out.error==-3?"Spelling cancelled.":"Spelling work file error ");
        if(out.error>0)addon_number(api,(WSOffset)out.error);
        api->position(4,0);api->text("Word: ");api->text(word);api->text("  Source byte: ");addon_number(api,offset);
        notice(api,"Original file retained.");return 1;
    }
    s->spell_total=total;s->spell_errors=errors;s->spell_skipped=skipped;s->addon_action=3;
    return 8;
}
