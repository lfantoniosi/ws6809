static int disk_command(WSExtra *api,WSWord token)
{
    WSDisk *d=&api->state->disk;WSNavigation *n=api->navigation;WSOffset p=d->base+n->position,target=p;WSByte kind;WSWord index;
    d->token=token;
    if(token==WS_SAVE)return flush_window(api)?2:255;
    if(token==0x6a9c || token==0x6a9d) {
        kind=token==0x6a9c?1:2;
        if((d->flags&kind) && (kind==1?d->begin:d->end)==p)d->flags&=(WSByte)~kind;
        else {if(kind==1){d->begin=p;n->block_column_begin=api->column(n);}else {d->end=p;n->block_column_end=api->column(n);}d->flags|=kind;}
        n->block_hidden=0;project(api);return 1;
    }
    if(token>=0x6aa1 && token<=0x6aaa){index=token-0x6aa1;d->saved[index]=p;d->saved_flags|=1<<index;return 1;}
    if(token==0x6b98)target=0;
    else if(token==0x6b9e)target=d->total+n->size-d->cached;
    else if(token==0x6b5a || token==0x6b5b){kind=token==0x6b5a?1:2;if(!(d->flags&kind))return disk_notice(api,WS_STORE_RANGE);target=kind==1?d->begin:d->end;}
    else if(token>=0x6b5c && token<=0x6b68 && token!=0x6b5e) {
        index=token<0x6b5e?token-0x6b5c+10:token-0x6b5f;
        if(!(d->saved_flags&(1<<index)))return notice(api,"Bookmark is not set.");target=d->saved[index];d->saved[index]=p;
    }
    else if(token==0x020c || token==0x020e || token==0x0210) {
        if(!n->column_mode)return flush_window(api)?2:1;
        if(d->begin<d->base || d->end>d->base+n->size)return notice(api,"Column block exceeds the active window. No text changed.");
        return 0;
    }
    else if(token==0x020a) {
        char name[66];if(d->flags!=3 || d->begin>=d->end)return disk_notice(api,WS_STORE_RANGE);
        if(n->column_mode){if(d->begin<d->base || d->end>d->base+n->size)return notice(api,"Column block exceeds the active window. No text changed.");return 0;}
        return flush_window(api)?2:1;
    }
    else return 0;
    if(target>=d->base && (target<d->base+n->size || (target==d->base+n->size && d->base+d->cached==d->total))) {
        n->position=(WSWord)(target-d->base);return 1;
    }
    if(!flush_window(api))return 1;
    return window_request(api,target,WS_WINDOW_BEHIND,0);
}
