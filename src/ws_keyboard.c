/* Reviewed source reconstruction; original/WS.COM $181A..$1822 and
 * $2E1F..$2EBA. See disassembly and raw Ghidra output in build/recovery.
 * Each original call boundary is represented by a native typed callback;
 * their actual display/keyboard implementations are not replaced here.
 */
#include "ws_keyboard.h"

WSByte ws_key_uppercase(WSByte character)
{
    if (character >= 'a' && character < '{')
        return character & 0xdf;
    return character;
}

void ws_read_key_command(const WSByte *table, WSKeyboardState *state,
                          const WSKeyboardIO *io, WSKeyCommand *result)
{
    const WSByte *record;
    WSByte first, second, character;
    WSWord token;
    result->matched = 0;
    result->is_message = 0;
    result->token = 0;

    /* $2E1F..$2E3D: primary empty polls restart preparation. */
    do {
        state->first_key = 0;
        state->second_key = 0;
        state->third_key = 0;
        state->prefix_status = 0;
        io->prepare(io->context, state);
        state->accepting_primary = 255;
        io->idle(io->context, state);
    } while (!io->poll(io->context, state, &character));
    state->first_key = character;
    first = character;

    /* $2E45..$2E57: opening-menu letters become control-key equivalents.
     * CR is rejected before table lookup in that mode. Editing uses raw keys.
     */
    if (!state->editing) {
        if (first == 13)
            return;
        first = ws_key_uppercase(first) & 0x3f;
    }

    record = table;
    while (record[0] && record[0] != first)
        record += 4;
    if (!record[0])
        return;

    /* $2E69..$2E83: retry prefix polling without primary preparation.
     * The original uses a bytewise AND, not a boolean editing-mode test.
     */
    if (record[1]) {
        do {
            token = (WSWord)record[2] | ((WSWord)record[3] << 8);
            if ((state->editing & record[1]) == 255)
                io->show_prefix(io->context, state, token);
            state->accepting_primary = 0;
        } while (!io->poll(io->context, state, &character));
        state->second_key = character;
        second = ws_key_uppercase(character);

        /* $2E8D..$2EA1: control/letter aliases ignore bit 6. Prefix records
         * need not be contiguous; skip other primary keys until the terminator.
         */
        while (((record[1] ^ second) & 0xbf) != 0) {
            do {
                record += 4;
                if (!record[0])
                    return;
            } while (record[0] != first);
        }
    }

    token = (WSWord)record[2] | ((WSWord)record[3] << 8);
    result->matched = 1;
    result->token = token;
    result->is_message = (token >> 8) == 0;
}
