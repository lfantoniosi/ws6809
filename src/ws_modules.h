/* Resident module directory. Non-mapping links retain physical RAM while
 * ordinary links provide callable addresses in the editor's process map. */
typedef struct { const char *name;WSWord header,entry;WSByte retained; } WSModule;
static WSModule modules[]={
    {"WSUI",0,0,0},{"WSEDIT",0,0,0},{"WSFILES",0,0,0},{"WSFMT",0,0,0},{"WSPRINT",0,0,0},
    {"WSRECT",0,0,0},{"WSDISK",0,0,0},{"WSDBLOCK",0,0,0},{"WSDSEARCH",0,0,0},{"WSSTART",0,0,0},{"WSBROWSE",0,0,0},{"WSWINDOW",0,0,0},{"WSMERGE",0,0,0},{"WSSPELL",0,0,0},{"WSDICT",0,0,0},{"WSMFORM",0,0,0},{"WSCHECK",0,0,0},{"WSPUBLISH",0,0,0},{"WSCORRECT",0,0,0},{"WSSAVE",0,0,0},{"WSREPL",0,0,0}
};
static WSWord module_loads,module_links,module_hits;
static int module_service(const char *name,WSByte service,WSWord *header,WSWord *entry)
{
    WSByte error;WSWord h=0,e=0;
    asm { pshs y,u
          ldx :name
          lda #$21
          ldb :service
          cmpb #$21
          beq @retain
          cmpb #$22
          beq @load
          os9 $00
          bra @done
@retain   os9 $21
          bra @done
@load     os9 $22
@done     bcs @error
          tfr u,d
          ldu 2,s
          std :h
          sty :e
          clrb
          bra @store
@error    ldu 2,s
@store    stb :error
          puls y,u }
    *header=h;*entry=e;return error;
}
static void module_unmap(WSModule *m)
{
    WSWord header=m->header;
    asm { pshs u
          ldu :header
          os9 $02
          puls u }
    m->entry=m->header=0;
}
static WSWord module_entry(WSByte group)
{
    WSModule *m=modules+group;WSWord h,e;WSByte i;int error;
    if(m->entry){++module_hits;return m->entry;}
    if(!m->retained) {
        error=module_service(m->name,0x21,&h,&e);
        if(error==221){activity(WS_IO_READ,0);error=module_service(m->name,0x22,&h,&e);if(!error)++module_loads;}
        if(error)return 0;
        m->retained=1;
    }
    error=module_service(m->name,0,&h,&e);
    /* Leave existing links alone whenever the new module also fits. */
    for(i=0;error==207 && i<WS_MODULE_COUNT;++i)if(modules[i].entry) {
        module_unmap(modules+i);error=module_service(m->name,0,&h,&e);
    }
    if(error)return 0;
    m->header=h;m->entry=e;
    if(memcmp((const WSByte *)e-6,"WS69",4) || ((const WSByte *)e)[-2] || ((const WSByte *)e)[-1]!=1) {
        module_unmap(m);return 0;
    }
    ++module_links;return e;
}
static void modules_close(void)
{
    WSByte i;const char *name;
    for(i=0;i<WS_MODULE_COUNT;++i) {
        if(modules[i].entry)module_unmap(modules+i);
        if(modules[i].retained) {
            name=modules[i].name;
            asm { pshs y,u
                  lda #$21
                  ldx :name
                  os9 $1d
                  puls y,u }
            modules[i].retained=0;
        }
    }
}
