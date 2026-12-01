/* 2026 by Piotr Rozentreter (Rozsoft) */

#ifndef PY68K_STRING_H
#define PY68K_STRING_H

#include "py68k_object.h"
#include "py68k_status.h"

struct Py68String {
    Py68Object base;
    Py68U32 length;
    Py68U32 codepoint_length;
    Py68U32 hash;
    Py68U16 utf8_valid;
    char data[1];
};
typedef struct Py68String Py68String;

Py68Status py68_string_new_copy(struct Py68Runtime *runtime,
                                const char *data, Py68U32 length,
                                Py68String **result);
/* Decode Python68K string-literal escapes, including \x, \u and \U. */
Py68Status py68_string_new_from_escaped(struct Py68Runtime *runtime,
                                        const char *data, Py68U32 length,
                                        Py68String **result);
Py68Status py68_string_new_from_codepoint(struct Py68Runtime *runtime,
                                          Py68U32 codepoint,
                                          Py68String **result);
Py68Status py68_string_codepoint_length(Py68String *string,
                                        Py68U32 *length);
Py68Status py68_string_codepoint_at(Py68String *string, Py68U32 index,
                                    Py68U32 *codepoint);
Py68Status py68_string_next_codepoint(Py68String *string,
                                      Py68U32 *byte_offset,
                                      Py68U32 *codepoint);
Py68U32 py68_string_encode_codepoint(Py68U32 codepoint, char *buffer);
Py68Status py68_string_byte_offset(Py68String *string, Py68U32 index,
                                    Py68U32 *byte_offset);
Py68U32 py68_string_hash_bytes(const char *data, Py68U32 length);
Py68Status py68_string_concat(struct Py68Runtime *runtime,
                              Py68String *left, Py68String *right,
                              Py68String **result);
Py68Status py68_string_get_char(struct Py68Runtime *runtime,
                                Py68String *string, Py68I32 index,
                                Py68String **result);
Py68Status py68_string_next_char(struct Py68Runtime *runtime,
                                 Py68String *string, Py68U32 *byte_offset,
                                 Py68String **result);
Py68Status py68_string_slice(struct Py68Runtime *runtime,
                             Py68String *string, Py68I32 start, Py68I32 end,
                             int start_omitted, int end_omitted,
                             Py68String **result);
/* Substring search; empty needle is always found (Python membership). */
int py68_string_contains(Py68String *haystack, Py68String *needle);

#endif
