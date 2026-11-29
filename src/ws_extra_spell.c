#include "ws_extra_common.h"
#include "ws_addon_io.h"
#include "ws_spell_text.h"
static void list_errors(WSExtra *api,const char *name)
{
    AddonReader r;WSOffset p=0;WSByte c;WSWord row=4,column=0;int path=file_open(api,name,1,0),inword=0,join=0;
    if(path<0)return;addon_reader(&r,api,path,api->scratch+4096);
    api->position(3,0);api->text("Misspelled words (Space continues; Ctrl-U stops)");
    while(addon_read(&r,p++,&c,1)==1) {
        if(c=='@'){inword=1;continue;}
        if(inword) {
            if(spell_letter(c) || c==39){api->position((WSByte)row,(WSByte)column++);api->glyph(c&127);join=0;}
            else if(spell_style(c) || (c&127)==30 || (join && (c==141 || c==138 || c==10))){if((c&127)==30)join=1;}
            else {inword=0;column=(column+15)&0xfff0;if(column>=64){column=0;++row;}}
            if(row>=21){int key=api->key();if(key==21 || key==27)break;row=4;api->clear();}
        }
    }
    close_file((WSByte)path);
}
static int summary(WSExtra *api)
{
    WSExtraState *s=api->state;int choice;s->addon_action=0;
    for(;;) {
        api->position(2,0);api->text("Proofreading complete. Words: ");addon_number(api,s->spell_total);api->text("  Misspellings: ");addon_number(api,s->spell_errors);
        if(s->spell_skipped){api->position(21,0);api->text("Oversized words bypassed: ");addon_number(api,s->spell_skipped);}
        api->position(22,0);api->text("L list; Return flag errors and edit; R restart; Ctrl-U cancel");choice=addon_upper((WSByte)api->key());
        if(choice=='L'){list_errors(api,s->addon_output);continue;}
        if(choice==13) {
            s->addon_action=1;strcpy(s->addon_target,s->addon_input);
            if(!s->spell_errors){file_delete(api,s->addon_output);s->addon_output[0]=0;}
            return 12;
        }
        file_delete(api,s->addon_output);api->clear();return choice=='R'?8:1;
    }
}
int ws_extra_entry(WSExtra *api,WSWord token)
{
    WSExtraState *s=api->state;int c;
    if(s->addon_action==3)return summary(api);
    if(!s->spell_dictionary[0])strcpy(s->spell_dictionary,"SPELSTAR.DCT");
    if(!s->addon_input[0] && (!prompt(api," NAME OF FILE TO CHECK / ADD TO DICTIONARY? ",s->addon_input,65) || !s->addon_input[0]))return 1;
    for(;;) {
        api->clear();api->position(1,0);api->text("SpellStar - Release 3.30");
        api->position(4,5);api->text("OPERATIONS");api->position(6,5);api->text("C - Check spelling");
        api->position(8,5);api->text("M - Maintain dictionary");api->position(10,5);api->text("X - Exit to WordStar opening menu");
        api->position(12,0);api->text("Operation? ");c=addon_upper((WSByte)api->key());
        if(c=='X' || c==21 || c==27)return 1;
        if(c=='M'){s->spell_maintenance=1;return 9;}
        if(c!='C' && c!=13)continue;
        for(;;) {
            api->clear();api->position(1,0);api->text("SpellStar - SPELLING CHECK CONTROLS");
            api->position(4,0);api->text("D - Main dictionary: ");api->text(s->spell_dictionary);
            api->position(6,0);api->text("S - Supplement: ");api->text(s->spell_supplement);
            api->position(8,0);api->text("F - File: ");api->text(s->addon_input);
            api->position(12,0);api->text("Return starts; X returns to Operations");c=addon_upper((WSByte)api->key());
            if(c==13)return 11;
            if(c=='X' || c==21 || c==27)break;
            if(c=='D')prompt(api," MAIN DICTIONARY? ",s->spell_dictionary,65);
            if(c=='S')prompt(api," SUPPLEMENTAL DICTIONARY? ",s->spell_supplement,65);
            if(c=='F')prompt(api," FILE TO CHECK? ",s->addon_input,65);
        }
    }
}
