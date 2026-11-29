/* WordStar print styles do not split a spelling word. */
static int spell_letter(WSByte c)
{c&=127;if(c>='a' && c<='z')c-=32;return c>='A' && c<='Z';}
static int spell_style(WSByte c)
{c&=127;return c==1 || c==2 || c==4 || c==8 || c==14 || c==19 || c==20 || c==22 || c==24 || c==25;}
