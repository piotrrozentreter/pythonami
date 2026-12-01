#ifndef PY68K_UNICODE_H
#define PY68K_UNICODE_H

#include "py68k_memory.h"
#include "py68k_status.h"

int py68_unicode_is_identifier_start(Py68U32 codepoint);
int py68_unicode_is_identifier_continue(Py68U32 codepoint);
int py68_unicode_is_whitespace(Py68U32 codepoint);

/* The returned buffer is owned by the caller and uses PY68_MEM_TEMP. */
Py68Status py68_unicode_nfkc_normalize(Py68Allocator *allocator,
                                       const Py68U8 *input,
                                       Py68U32 input_length,
                                       Py68U8 **output,
                                       Py68U32 *output_length);

#endif
