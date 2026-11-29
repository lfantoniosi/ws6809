#include "ws_extra_common.h"
#include "ws_addon_io.h"
int ws_extra_entry(WSExtra *api,WSWord token)
{
    WSExtraState *s=api->state;int good=1;
    if(s->addon_output[0]) {
        if(exists(api,s->addon_target))good=addon_commit(api,s->addon_output,s->addon_target);
        else good=!addon_rename(api,s->addon_output,s->addon_target);
    }
    if(!good){file_delete(api,s->addon_output);return notice(api,"Cannot publish result. Original retained; check backup and path.");}
    if(s->addon_action==2){strcpy(s->spell_dictionary,s->addon_target);notice(api,"Dictionary maintenance completed.");return 8;}
    strcpy(api->disk_name,s->addon_target);s->spell_active=1;s->launch=1;s->launch_document=255;api->clear();return 1;
}
