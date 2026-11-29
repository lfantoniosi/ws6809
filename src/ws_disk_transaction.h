static int transaction(WSExtra *api,DiskIO *io,WSStream *s)
{
    WSDisk *d=&api->state->disk;int other=1-d->slot;
    if(!disk_open(api,io))return 0;
    /* Only these exclusively created work files belong to this session. */
    if((d->owned&(1<<other)) && file_delete(api,d->names[other])){disk_close(io);return 0;}
    if(!(d->owned&(1<<other)) && (d->owned&3)) {
        strcpy(d->names[other],d->names[d->slot]);
        d->names[other][strlen(d->names[other])-5]=(char)('0'+other);
    }
    io->destination=file_open(api,d->names[other],3,1);
    if(io->destination<0){disk_close(io);return 0;}
    d->owned|=1<<other;
    s->context=io;s->read=disk_read;s->write=disk_write;s->buffer=api->scratch;return 1;
}
static int publish(WSExtra *api,DiskIO *io,int error,WSOffset total)
{
    if(close_file((WSByte)io->destination))error=WS_STORE_IO;
    if(disk_close(io))error=WS_STORE_IO;
    if(error){disk_notice(api,error);return 0;}
    api->state->disk.slot=1-api->state->disk.slot;api->state->disk.total=total;api->state->disk.patch_head=WS_PATCH_NONE;return 1;
}
