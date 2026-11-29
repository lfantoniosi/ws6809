/* Context-bearing wrappers for application I/O. Keyboard/terminal bytes are
 * deliberately excluded, so drawing the lamp cannot recurse into itself. */
#include "ws_extra.h"
#define open_file os9_open_file
#define read_file os9_read_file
#include "os9_io.h"
#undef open_file
#undef read_file
static int open_file(WSExtra *api,const char *name)
{api->activity(WS_IO_READ,0);return os9_open_file(name);}
static int read_file(WSExtra *api,WSByte path,void *data,WSWord size)
{if(path>2)api->activity(WS_IO_READ,size);return os9_read_file(path,data,size);}
