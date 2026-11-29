/* Display labels only. The original OS-9 pathname is never shortened. */
static void ws_filename_label(char *out,const char *name,unsigned char lower)
{
    const char *base=name,*p,*dot=0,*end;unsigned char n=0,c,i=0;
    for(p=name;*p && *p!=13;++p)if(*p=='/' || *p==':')base=p+1;
    end=p;
    for(p=base;p<end;++p)if(*p=='.')dot=p;
    for(p=base;p<(dot?dot:end) && i<8;++p,++i) {
        c=(unsigned char)*p;if(c=='.')c='_';if(c>='a' && c<='z')c-=32;
        if(lower && c>='A' && c<='Z')c+=32;out[n++]=(char)c;
    }
    if(dot && dot+1<end) {
        out[n++]='.';
        for(p=dot+1,i=0;p<end && i<3;++p,++i) {
            c=(unsigned char)*p;if(c>='a' && c<='z')c-=32;
            if(lower && c>='A' && c<='Z')c+=32;out[n++]=(char)c;
        }
    }
    out[n]=0;
}
