/* Resident $1B15/$1B1B/$1B2F and $1EE1..$1FB5 reconstructed as typed C.
 * Control streams are WordStar's message data format, not CPU instructions.
 */
#include "ws_message.h"

typedef struct { WSByte source; WSWord offset; } Position;

static const WSByte *bytes(WSMessage *m, Position p)
{
    if (p.source == 0 && p.offset < m->resident_size)
        return m->resident_text + p.offset;
    if (p.source == 1 && p.offset < m->messages_size)
        return m->messages + p.offset;
    if (p.source == 2 && p.offset < m->literal_size)
        return m->literal + p.offset;
    m->error = 1;
    return 0;
}

static WSByte read_byte(WSMessage *m, Position p)
{
    if (p.source == 1 && m->read_message) {
        if (p.offset >= m->messages_size) {m->error=1;return 0;}
        return m->read_message(m->context,p.offset);
    }
    const WSByte *data = bytes(m, p);
    return data ? *data : 0;
}

static WSWord read_word(WSMessage *m, Position p)
{
    WSWord low = read_byte(m, p);
    ++p.offset;
    return low | ((WSWord)read_byte(m, p) << 8);
}

static Position resolve(WSMessage *m, Position reference)
{
    WSWord displacement = read_word(m, reference);
    reference.offset += displacement;
    return reference;
}

static Position catalog(WSMessage *m, WSWord offset)
{
    Position result;
    result.source = 1; result.offset = 0;
    if (offset + 1 >= m->catalog_size) {
        m->error = 2;
        return result;
    }
    result.offset = ((WSWord)m->catalog[offset] | ((WSWord)m->catalog[offset + 1] << 8)) - 256;
    return result;
}

static Position reference_at(WSMessage *m, WSWord address)
{
    Position result;
    result.source = 0; result.offset = 0;
    if (address >= 0x37c4 && address < 0x3912)
        return catalog(m, address - 0x37c4);
    if (address >= 0x0834 && address + 1 < 0x0834 + m->resident_size) {
        result.offset = address - 0x0834;
        return resolve(m, result);
    }
    m->error = 3;
    return result;
}

static WSByte variable(WSMessage *m, WSWord address)
{
    if (address >= 0x021b && address <= 0x0226)
        return m->options[address - 0x021b];
    if (address == 0x3624) return m->document_flag;
    if (address == 0x3625) return m->printing_flag;
    if (address == 0x3626) return m->print_paused;
    m->error = 4;
    return 0;
}

static void print_stream(WSMessage *, Position);

static void print_reference(WSMessage *m, WSWord address)
{
    print_stream(m, reference_at(m, address));
}

/* $1840..$187D, used by message controls $19/$1A. */
static void print_filename(WSMessage *m, WSByte omit_drive)
{
    WSByte buffer[16], count = 0, index, value;
    if (omit_drive)
        m->input_fcb[0] = 0;
    value = m->input_fcb[0];
    if (value) {
        buffer[count++] = value + 64;
        buffer[count++] = ':';
    }
    for (index = 1; index <= 8; ++index) {
        value = m->input_fcb[index] & 127;
        if (value != 32) buffer[count++] = value;
    }
    if ((m->input_fcb[9] & 127) != 32) {
        buffer[count++] = '.';
        for (index = 9; index < 12; ++index) {
            value = m->input_fcb[index] & 127;
            if (value != 32) buffer[count++] = value;
        }
    }
    for (index = 0; index < count; ++index)
        ws_screen_glyph(m->screen, buffer[index] ^ 128);
}

static void print_stream(WSMessage *m, Position p)
{
    WSByte character, step;
    WSWord operand;
    Position reference;
    while (!m->error && (character = read_byte(m, p)) != 0) {
        if (character == 14) {
            ws_screen_next_line(m->screen);
        } else if (character >= 15 && character <= 21) {
            print_reference(m, 0x0834 + 2 * character);
        } else if (character == 22) {
            print_reference(m, m->document_flag ? 0x0844 : 0x0846);
        } else if (character == 23) {
            print_reference(m, !m->printing_flag ? 0x0848 : (!m->print_paused ? 0x084a : 0x084c));
        } else if (character == 24) {
            for (step = 0; step < 4; ++step)
                m->prompt_action(m->context, step);
        } else if (character == 25 || character == 26) {
            print_filename(m, character == 25);
        } else if (character >= 1 && character <= 5) {
            ++p.offset;
            operand = read_word(m, p);
            ++p.offset;
            if (character == 1) {
                print_reference(m, operand);
            } else if (character == 2) {
                reference = p; --reference.offset;
                reference.offset += operand;
                print_stream(m, resolve(m, reference));
            } else if (character == 3) {
                p = reference_at(m, operand);
                --p.offset;
            } else if (character == 4) {
                if (operand < 0x0834 || operand >= 0x0834 + m->resident_size) {
                    m->error = 5;
                } else {
                    reference.source = 0; reference.offset = operand - 0x0834;
                    while (!m->error && (step = read_byte(m, reference)) != 0) {
                        ws_screen_glyph(m->screen, step ^ 128);
                        ++reference.offset;
                    }
                }
            } else {
                print_reference(m, variable(m, operand) ? 0x0850 : 0x084e);
            }
        } else {
            ws_screen_glyph(m->screen, character ^ 128);
        }
        ++p.offset;
    }
}

void ws_print_catalog(WSMessage *m, WSWord offset)
{
    print_stream(m, catalog(m, offset));
}

void ws_print_message_stream(WSMessage *m, WSByte source, WSWord offset)
{
    Position p;
    p.source = source; p.offset = offset;
    print_stream(m, p);
}
