/* 2026 by Piotr Rozentreter (Rozsoft) */

#include "py68k_string.h"
#include "py68k_runtime.h"

#include <string.h>

#define PY68_FNV_OFFSET 2166136261UL
#define PY68_FNV_PRIME 16777619UL

Py68U32 py68_string_hash_bytes(const char *data, Py68U32 length)
{
    Py68U32 hash = PY68_FNV_OFFSET;
    Py68U32 index;
    for (index = 0; index < length; ++index) {
        hash ^= (Py68U8)data[index];
        hash *= PY68_FNV_PRIME;
    }
    return hash;
}

static int py68_string_decode_utf8(const char *data, Py68U32 length,
                                   Py68U32 offset, Py68U32 *codepoint,
                                   Py68U32 *width)
{
    Py68U8 first;
    Py68U8 second;
    Py68U8 third;
    Py68U8 fourth;
    if (offset >= length) return 0;
    first = (Py68U8)data[offset];
    if (first <= 0x7f) {
        *codepoint = first;
        *width = 1;
        return 1;
    }
    if (first >= 0xc2 && first <= 0xdf && length - offset >= 2) {
        second = (Py68U8)data[offset + 1];
        if ((second & 0xc0) != 0x80) return 0;
        *codepoint = ((Py68U32)(first & 0x1f) << 6) |
                     (Py68U32)(second & 0x3f);
        *width = 2;
        return 1;
    }
    if (first >= 0xe0 && first <= 0xef && length - offset >= 3) {
        second = (Py68U8)data[offset + 1];
        third = (Py68U8)data[offset + 2];
        if ((third & 0xc0) != 0x80 ||
            (first == 0xe0 && (second < 0xa0 || second > 0xbf)) ||
            (first == 0xed && (second < 0x80 || second > 0x9f)) ||
            (first != 0xe0 && first != 0xed && (second & 0xc0) != 0x80))
            return 0;
        *codepoint = ((Py68U32)(first & 0x0f) << 12) |
                     ((Py68U32)(second & 0x3f) << 6) |
                     (Py68U32)(third & 0x3f);
        *width = 3;
        return 1;
    }
    if (first >= 0xf0 && first <= 0xf4 && length - offset >= 4) {
        second = (Py68U8)data[offset + 1];
        third = (Py68U8)data[offset + 2];
        fourth = (Py68U8)data[offset + 3];
        if ((third & 0xc0) != 0x80 || (fourth & 0xc0) != 0x80 ||
            (first == 0xf0 && (second < 0x90 || second > 0xbf)) ||
            (first == 0xf4 && (second < 0x80 || second > 0x8f)) ||
            (first != 0xf0 && first != 0xf4 && (second & 0xc0) != 0x80))
            return 0;
        *codepoint = ((Py68U32)(first & 0x07) << 18) |
                     ((Py68U32)(second & 0x3f) << 12) |
                     ((Py68U32)(third & 0x3f) << 6) |
                     (Py68U32)(fourth & 0x3f);
        *width = 4;
        return 1;
    }
    return 0;
}

static int py68_string_measure_utf8(const char *data, Py68U32 length,
                                    Py68U32 *codepoint_length)
{
    Py68U32 offset = 0;
    Py68U32 count = 0;
    while (offset < length) {
        Py68U32 codepoint;
        Py68U32 width;
        if (!py68_string_decode_utf8(data, length, offset, &codepoint, &width))
            return 0;
        (void)codepoint;
        offset += width;
        ++count;
    }
    *codepoint_length = count;
    return 1;
}

Py68Status py68_string_new_copy(Py68Runtime *runtime, const char *data,
                                Py68U32 length, Py68String **result)
{
    Py68String *string;
    Py68U32 size;
    Py68U32 codepoint_length = 0;
    int utf8_valid = py68_string_measure_utf8(data, length, &codepoint_length);
    if (length > (Py68U32)~(Py68U32)0 - (Py68U32)sizeof(Py68String)) {
        return PY68_STATUS_MEMORY_ERROR;
    }
    size = (Py68U32)sizeof(Py68String) + length;
    string = (Py68String *)py68_alloc(&runtime->allocator, PY68_MEM_STRING,
                                      size);
    if (string == NULL) return PY68_STATUS_MEMORY_ERROR;
    string->base.type = PY68_OBJECT_STRING;
    string->base.flags = 0;
    string->base.reference_count = 1;
    string->base.next_object = runtime->live_objects;
    runtime->live_objects = &string->base;
    string->length = length;
    string->codepoint_length = codepoint_length;
    string->hash = py68_string_hash_bytes(data, length);
    string->utf8_valid = (Py68U16)utf8_valid;
    if (length != 0) memcpy(string->data, data, length);
    string->data[length] = '\0';
    *result = string;
    return PY68_STATUS_OK;
}

static int py68_string_hex_value(char character, int *value)
{
    if (character >= '0' && character <= '9') {
        *value = character - '0';
        return 1;
    }
    if (character >= 'a' && character <= 'f') {
        *value = 10 + (character - 'a');
        return 1;
    }
    if (character >= 'A' && character <= 'F') {
        *value = 10 + (character - 'A');
        return 1;
    }
    return 0;
}

static int py68_string_read_hex(const char *data, Py68U32 length,
                                Py68U32 *index, Py68U32 digits,
                                Py68U32 *codepoint)
{
    Py68U32 value = 0;
    Py68U32 digit;
    if (*index > length || digits > length - *index) return 0;
    for (digit = 0; digit < digits; ++digit) {
        int hex_value;
        if (!py68_string_hex_value(data[*index + digit], &hex_value))
            return 0;
        value = (value << 4) | (Py68U32)hex_value;
    }
    *index += digits;
    *codepoint = value;
    return 1;
}

Py68U32 py68_string_encode_codepoint(Py68U32 codepoint, char *buffer)
{
    if (codepoint <= 0x7f) {
        buffer[0] = (char)codepoint;
        return 1;
    }
    if (codepoint <= 0x7ff) {
        buffer[0] = (char)(0xc0 | (codepoint >> 6));
        buffer[1] = (char)(0x80 | (codepoint & 0x3f));
        return 2;
    }
    if (codepoint <= 0xffff) {
        buffer[0] = (char)(0xe0 | (codepoint >> 12));
        buffer[1] = (char)(0x80 | ((codepoint >> 6) & 0x3f));
        buffer[2] = (char)(0x80 | (codepoint & 0x3f));
        return 3;
    }
    buffer[0] = (char)(0xf0 | (codepoint >> 18));
    buffer[1] = (char)(0x80 | ((codepoint >> 12) & 0x3f));
    buffer[2] = (char)(0x80 | ((codepoint >> 6) & 0x3f));
    buffer[3] = (char)(0x80 | (codepoint & 0x3f));
    return 4;
}

Py68Status py68_string_new_from_codepoint(Py68Runtime *runtime,
                                          Py68U32 codepoint,
                                          Py68String **result)
{
    char buffer[4];
    Py68U32 length;
    if (codepoint > 0x10ffff ||
        (codepoint >= 0xd800 && codepoint <= 0xdfff))
        return PY68_STATUS_SOURCE_ERROR;
    length = py68_string_encode_codepoint(codepoint, buffer);
    return py68_string_new_copy(runtime, buffer, length, result);
}

Py68Status py68_string_codepoint_length(Py68String *string,
                                        Py68U32 *length)
{
    if (string == NULL || length == NULL) return PY68_STATUS_INTERNAL_ERROR;
    if (!string->utf8_valid) return PY68_STATUS_SOURCE_ERROR;
    *length = string->codepoint_length;
    return PY68_STATUS_OK;
}

Py68Status py68_string_codepoint_at(Py68String *string, Py68U32 index,
                                    Py68U32 *codepoint)
{
    Py68U32 offset = 0;
    Py68U32 current = 0;
    if (string == NULL || codepoint == NULL) return PY68_STATUS_INTERNAL_ERROR;
    if (!string->utf8_valid) return PY68_STATUS_SOURCE_ERROR;
    if (index >= string->codepoint_length) return PY68_STATUS_SOURCE_ERROR;
    while (current < index) {
        Py68U32 width;
        if (!py68_string_decode_utf8(string->data, string->length, offset,
                                     codepoint, &width))
            return PY68_STATUS_SOURCE_ERROR;
        offset += width;
        ++current;
    }
    {
        Py68U32 width;
        if (!py68_string_decode_utf8(string->data, string->length, offset,
                                     codepoint, &width))
            return PY68_STATUS_SOURCE_ERROR;
    }
    return PY68_STATUS_OK;
}

Py68Status py68_string_next_codepoint(Py68String *string,
                                      Py68U32 *byte_offset,
                                      Py68U32 *codepoint)
{
    Py68U32 width;
    if (string == NULL || byte_offset == NULL || codepoint == NULL)
        return PY68_STATUS_INTERNAL_ERROR;
    if (!string->utf8_valid || *byte_offset >= string->length)
        return PY68_STATUS_SOURCE_ERROR;
    if (!py68_string_decode_utf8(string->data, string->length, *byte_offset,
                                 codepoint, &width))
        return PY68_STATUS_SOURCE_ERROR;
    *byte_offset += width;
    return PY68_STATUS_OK;
}

Py68Status py68_string_new_from_escaped(Py68Runtime *runtime, const char *data,
                                        Py68U32 length, Py68String **result)
{
    char *buffer;
    Py68U32 index = 0;
    Py68U32 out = 0;
    Py68U32 capacity;
    Py68U32 codepoint_length;
    Py68Status status;
    if (length == (Py68U32)~(Py68U32)0)
        return PY68_STATUS_MEMORY_ERROR;
    capacity = length + 1;
    buffer = (char *)py68_alloc(&runtime->allocator, PY68_MEM_TEMP, capacity);
    if (buffer == NULL) return PY68_STATUS_MEMORY_ERROR;
    while (index < length) {
        char c = data[index++];
        if (c != '\\') {
            buffer[out++] = c;
            continue;
        }
        if (index >= length) {
            py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer, capacity);
            return PY68_STATUS_SOURCE_ERROR;
        }
        c = data[index++];
        if (c == '\\' || c == '\'' || c == '"') {
            buffer[out++] = c;
        } else if (c == 'n') {
            buffer[out++] = '\n';
        } else if (c == 'r') {
            buffer[out++] = '\r';
        } else if (c == 't') {
            buffer[out++] = '\t';
        } else if (c == 'x') {
            Py68U32 codepoint;
            if (!py68_string_read_hex(data, length, &index, 2, &codepoint)) {
                py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer, capacity);
                return PY68_STATUS_SOURCE_ERROR;
            }
            out += py68_string_encode_codepoint(codepoint, buffer + out);
        } else if (c == 'u' || c == 'U') {
            Py68U32 codepoint;
            Py68U32 digits = c == 'u' ? 4 : 8;
            if (!py68_string_read_hex(data, length, &index, digits,
                                      &codepoint) ||
                codepoint > 0x10ffff ||
                (codepoint >= 0xd800 && codepoint <= 0xdfff)) {
                py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer, capacity);
                return PY68_STATUS_SOURCE_ERROR;
            }
            out += py68_string_encode_codepoint(codepoint, buffer + out);
        } else {
            py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer, capacity);
            return PY68_STATUS_SOURCE_ERROR;
        }
    }
    buffer[out] = '\0';
    if (!py68_string_measure_utf8(buffer, out, &codepoint_length)) {
        py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer, capacity);
        return PY68_STATUS_SOURCE_ERROR;
    }
    status = py68_string_new_copy(runtime, buffer, out, result);
    py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer, capacity);
    return status;
}

Py68Status py68_string_concat(Py68Runtime *runtime, Py68String *left,
                              Py68String *right, Py68String **result)
{
    Py68U32 length;
    char *buffer;
    Py68Status status;
    if (left->length > (Py68U32)~(Py68U32)0 - right->length)
        return PY68_STATUS_MEMORY_ERROR;
    length = left->length + right->length;
    buffer = (char *)py68_alloc(&runtime->allocator, PY68_MEM_TEMP, length + 1);
    if (buffer == NULL) return PY68_STATUS_MEMORY_ERROR;
    if (left->length != 0) memcpy(buffer, left->data, left->length);
    if (right->length != 0) memcpy(buffer + left->length, right->data,
                                   right->length);
    buffer[length] = '\0';
    status = py68_string_new_copy(runtime, buffer, length, result);
    py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer, length + 1);
    return status;
}

static Py68Status py68_string_normalize_index(Py68String *string, Py68I32 index,
                                              Py68U32 *normalized)
{
    Py68U32 length;
    Py68I32 result = index;
    if (py68_string_codepoint_length(string, &length) != PY68_STATUS_OK)
        return PY68_STATUS_SOURCE_ERROR;
    if (result < 0) result += (Py68I32)length;
    if (result < 0 || (Py68U32)result >= length)
        return PY68_STATUS_SOURCE_ERROR;
    *normalized = (Py68U32)result;
    return PY68_STATUS_OK;
}

Py68Status py68_string_byte_offset(Py68String *string,
                                   Py68U32 codepoint_index,
                                   Py68U32 *byte_offset)
{
    Py68U32 offset = 0;
    Py68U32 index;
    if (string == NULL || byte_offset == NULL) return PY68_STATUS_INTERNAL_ERROR;
    if (!string->utf8_valid || codepoint_index > string->codepoint_length)
        return PY68_STATUS_SOURCE_ERROR;
    for (index = 0; index < codepoint_index; ++index) {
        Py68U32 codepoint;
        Py68U32 width;
        if (!py68_string_decode_utf8(string->data, string->length, offset,
                                     &codepoint, &width))
            return PY68_STATUS_SOURCE_ERROR;
        offset += width;
    }
    *byte_offset = offset;
    return PY68_STATUS_OK;
}

Py68Status py68_string_get_char(Py68Runtime *runtime, Py68String *string,
                                Py68I32 index, Py68String **result)
{
    Py68U32 normalized;
    Py68U32 offset;
    Py68U32 codepoint;
    Py68U32 width;
    if (py68_string_normalize_index(string, index, &normalized) !=
        PY68_STATUS_OK)
        return PY68_STATUS_SOURCE_ERROR;
    if (py68_string_byte_offset(string, normalized, &offset) !=
        PY68_STATUS_OK)
        return PY68_STATUS_SOURCE_ERROR;
    if (!py68_string_decode_utf8(string->data, string->length, offset,
                                 &codepoint, &width))
        return PY68_STATUS_SOURCE_ERROR;
    return py68_string_new_copy(runtime, string->data + offset, width, result);
}

Py68Status py68_string_next_char(Py68Runtime *runtime, Py68String *string,
                                 Py68U32 *byte_offset, Py68String **result)
{
    Py68U32 codepoint;
    Py68U32 width;
    Py68Status status;
    if (string == NULL || byte_offset == NULL || result == NULL)
        return PY68_STATUS_INTERNAL_ERROR;
    if (!string->utf8_valid || *byte_offset >= string->length)
        return PY68_STATUS_SOURCE_ERROR;
    if (!py68_string_decode_utf8(string->data, string->length, *byte_offset,
                                 &codepoint, &width))
        return PY68_STATUS_SOURCE_ERROR;
    status = py68_string_new_copy(runtime, string->data + *byte_offset, width,
                                  result);
    if (status == PY68_STATUS_OK) *byte_offset += width;
    return status;
}

Py68Status py68_string_slice(Py68Runtime *runtime, Py68String *string,
                             Py68I32 start, Py68I32 end, int start_omitted,
                             int end_omitted, Py68String **result)
{
    Py68U32 codepoint_length;
    Py68I32 length;
    Py68I32 slice_start = start_omitted ? 0 : start;
    Py68I32 slice_end;
    Py68U32 byte_start = 0;
    Py68U32 byte_end = 0;
    if (py68_string_codepoint_length(string, &codepoint_length) !=
        PY68_STATUS_OK)
        return PY68_STATUS_SOURCE_ERROR;
    length = (Py68I32)codepoint_length;
    slice_end = end_omitted ? length : end;
    if (slice_start < 0) slice_start += length;
    if (slice_end < 0) slice_end += length;
    if (slice_start < 0) slice_start = 0;
    if (slice_end < 0) slice_end = 0;
    if (slice_start > length) slice_start = length;
    if (slice_end > length) slice_end = length;
    if (slice_end < slice_start) slice_end = slice_start;
    if (py68_string_byte_offset(string, (Py68U32)slice_start, &byte_start) !=
            PY68_STATUS_OK ||
        py68_string_byte_offset(string, (Py68U32)slice_end, &byte_end) !=
            PY68_STATUS_OK)
        return PY68_STATUS_SOURCE_ERROR;
    return py68_string_new_copy(runtime, string->data + byte_start,
                                byte_end - byte_start, result);
}

int py68_string_contains(Py68String *haystack, Py68String *needle)
{
    Py68U32 pos = 0;
    if (needle->length == 0) return 1;
    if (needle->length > haystack->length) return 0;
    if (haystack->utf8_valid && needle->utf8_valid) {
        while (pos < haystack->length) {
            Py68U32 codepoint;
            Py68U32 width;
            if (needle->length <= haystack->length - pos &&
                memcmp(haystack->data + pos, needle->data, needle->length) == 0)
                return 1;
            if (!py68_string_decode_utf8(haystack->data, haystack->length, pos,
                                         &codepoint, &width))
                return 0;
            pos += width;
        }
        return 0;
    }
    for (pos = 0; pos + needle->length <= haystack->length; ++pos) {
        if (memcmp(haystack->data + pos, needle->data, needle->length) == 0)
            return 1;
    }
    return 0;
}
