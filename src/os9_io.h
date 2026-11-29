/* Native OS-9 file operations. */
#ifndef OS9_READ_MODE
#define OS9_READ_MODE 1
#endif
static int open_file(const char *name)
{
    unsigned char path = 0, error;
    asm {
        lda #OS9_READ_MODE
        ldx :name
        os9 $84
        bcs @error
        sta :path
        clrb
@error
        stb :error
    }
    return error ? -1 : (int)path;
}

static int read_file(unsigned char path, void *destination, unsigned short size)
{
    unsigned short count = 0;
    unsigned char error;
    asm {
        lda :path
        ldx :destination
        pshs y
        ldy :size
        os9 $89
        bcs @error
        sty :count
        clrb
@error
        stb :error
        puls y
    }
    if (error == 211) return 0;
    return error ? -1 : (int)count;
}

static int read_exact(unsigned char path, unsigned char *destination, unsigned short size)
{
    int count;
    while (size) {
        count = read_file(path, destination, size);
        if (count <= 0 || count > size) return 0;
        destination += count; size -= count;
    }
    return 1;
}

static int close_file(unsigned char path)
{
    unsigned char error;
    asm {
        lda :path
        os9 $8f
        bcs @error
        clrb
@error
        stb :error
    }
    return error;
}

