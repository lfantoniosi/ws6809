/* Choose an existing logical line-ending style without rewriting source data. */
static WSByte ws_line_ending(const WSNavigation *n,WSByte bytes[2])
{
    WSWord p;WSByte c;
    bytes[0]=13;bytes[1]=10;
    for(p=0;p<n->size;++p) {
        c=n->text[p]&127;
        if(c==10){bytes[0]=10;return 1;}
        if(c==13)return p+1<n->size && (n->text[p+1]&127)==10?2:1;
    }
    return 2;
}
