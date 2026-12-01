/* 2026 by Piotr Rozentreter (Rozsoft) */

#include "py68k_string_methods.h"
#include "py68k_dict.h"
#include "py68k_exception.h"
#include "py68k_list.h"
#include "py68k_runtime.h"
#include "py68k_string.h"
#include "py68k_unicode.h"
#include "py68k_tuple.h"

#if defined(PY68K_UNICODE)
#include "unicode_data.h"
#else
#define PY68_UNICODE_UPPER      0x0001
#define PY68_UNICODE_LOWER      0x0002
#define PY68_UNICODE_TITLE      0x0004
#define PY68_UNICODE_ALPHA      0x0008
#define PY68_UNICODE_DECIMAL    0x0010
#define PY68_UNICODE_DIGIT      0x0020
#define PY68_UNICODE_NUMERIC    0x0040
#define PY68_UNICODE_SPACE      0x0080
#define PY68_UNICODE_PRINTABLE  0x0100
#define PY68_UNICODE_CASED      0x0200
#define PY68_UNICODE_ID_START   0x0400
#define PY68_UNICODE_ID_CONTINUE 0x0800
#define PY68_UNICODE_CASE_IGNORABLE 0x1000
#endif

#include <stddef.h>
#include <string.h>

static void py68_sm_error(Py68Runtime *runtime, Py68ErrorKind kind,
                          const char *message)
{
    Py68Location location;
    location.offset = 0;
    location.line = 0;
    location.column = 0;
    location.length = 0;
    py68_error_set(&runtime->error, kind, location, NULL, message);
}

static Py68U16 py68_sm_unicode_properties(Py68U32 codepoint)
{
#if defined(PY68K_UNICODE)
    Py68U32 low = 0;
    Py68U32 high = (Py68U32)PY68_UNICODE_RANGE_COUNT;
    while (low < high) {
        Py68U32 middle = low + (high - low) / 2;
        const Py68UnicodeRange *range = &py68_unicode_ranges[middle];
        if (codepoint < range->first)
            high = middle;
        else if (codepoint > range->last)
            low = middle + 1;
        else
            return range->properties;
    }
    return 0;
#else
    Py68U16 properties = 0;
    if (codepoint > 0x7f) return 0;
    if (codepoint >= (Py68U32)'A' && codepoint <= (Py68U32)'Z') {
        properties |= PY68_UNICODE_UPPER | PY68_UNICODE_CASED |
                      PY68_UNICODE_ALPHA | PY68_UNICODE_ID_START |
                      PY68_UNICODE_ID_CONTINUE | PY68_UNICODE_PRINTABLE;
    } else if (codepoint >= (Py68U32)'a' && codepoint <= (Py68U32)'z') {
        properties |= PY68_UNICODE_LOWER | PY68_UNICODE_CASED |
                      PY68_UNICODE_ALPHA | PY68_UNICODE_ID_START |
                      PY68_UNICODE_ID_CONTINUE | PY68_UNICODE_PRINTABLE;
    } else if (codepoint >= (Py68U32)'0' && codepoint <= (Py68U32)'9') {
        properties |= PY68_UNICODE_DECIMAL | PY68_UNICODE_DIGIT |
                      PY68_UNICODE_NUMERIC | PY68_UNICODE_ID_CONTINUE |
                      PY68_UNICODE_PRINTABLE;
    } else if (codepoint == (Py68U32)'_') {
        properties |= PY68_UNICODE_ID_START | PY68_UNICODE_ID_CONTINUE |
                      PY68_UNICODE_PRINTABLE;
    } else if (py68_unicode_is_whitespace(codepoint)) {
        properties |= PY68_UNICODE_SPACE;
        if (codepoint == (Py68U32)' ' || codepoint == (Py68U32)'\t')
            properties |= PY68_UNICODE_PRINTABLE;
    } else if (codepoint >= 0x20 && codepoint <= 0x7e) {
        properties |= PY68_UNICODE_PRINTABLE;
    }
    return properties;
#endif
}

#if defined(PY68K_UNICODE)
static const Py68UnicodeMapping *py68_sm_unicode_mapping(Py68U32 codepoint,
                                                          int mode)
{
    const Py68UnicodeMapping *mappings;
    Py68U32 count;
    Py68U32 low = 0;
    Py68U32 high;
    if (mode == 0) {
        mappings = py68_unicode_upper_mappings;
        count = (Py68U32)PY68_UNICODE_UPPER_MAPPING_COUNT;
    } else if (mode == 1) {
        mappings = py68_unicode_lower_mappings;
        count = (Py68U32)PY68_UNICODE_LOWER_MAPPING_COUNT;
    } else if (mode == 2) {
        mappings = py68_unicode_title_mappings;
        count = (Py68U32)PY68_UNICODE_TITLE_MAPPING_COUNT;
    } else {
        mappings = py68_unicode_casefold_mappings;
        count = (Py68U32)PY68_UNICODE_CASEFOLD_MAPPING_COUNT;
    }
    high = count;
    while (low < high) {
        Py68U32 middle = low + (high - low) / 2;
        if (codepoint < mappings[middle].codepoint)
            high = middle;
        else if (codepoint > mappings[middle].codepoint)
            low = middle + 1;
        else
            return &mappings[middle];
    }
    return NULL;
}

static const Py68U32 *py68_sm_unicode_mapping_values(int mode)
{
    if (mode == 0) return py68_unicode_upper_values;
    if (mode == 1) return py68_unicode_lower_values;
    if (mode == 2) return py68_unicode_title_values;
    return py68_unicode_casefold_values;
}

static int py68_sm_is_final_sigma(Py68String *string, Py68U32 next_offset,
                                  int preceded_by_cased)
{
    Py68U32 codepoint;
    if (!preceded_by_cased) return 0;
    while (next_offset < string->length) {
        Py68U16 properties;
        if (py68_string_next_codepoint(string, &next_offset, &codepoint) !=
            PY68_STATUS_OK)
            return 0;
        properties = py68_sm_unicode_properties(codepoint);
        if ((properties & PY68_UNICODE_CASE_IGNORABLE) == 0)
            return (properties & PY68_UNICODE_CASED) == 0;
    }
    return 1;
}
#endif

static Py68U32 py68_sm_utf8_width(Py68U32 codepoint)
{
    if (codepoint <= 0x7f) return 1;
    if (codepoint <= 0x7ff) return 2;
    if (codepoint <= 0xffff) return 3;
    return 4;
}

static Py68Status py68_sm_append_codepoint(Py68U32 codepoint, char *buffer,
                                           Py68U32 capacity,
                                           Py68U32 *length)
{
    Py68U32 width = py68_sm_utf8_width(codepoint);
    if (*length > (Py68U32)~(Py68U32)0 - width)
        return PY68_STATUS_MEMORY_ERROR;
    if (buffer != NULL) {
        if (*length > capacity || width > capacity - *length)
            return PY68_STATUS_INTERNAL_ERROR;
        py68_string_encode_codepoint(codepoint, buffer + *length);
    }
    *length += width;
    return PY68_STATUS_OK;
}

static Py68Status py68_sm_case_pass(Py68String *self, int mode, char *buffer,
                                    Py68U32 *length)
{
    Py68U32 byte_offset = 0;
    Py68U32 output_length = 0;
    Py68U32 codepoint_index = 0;
    Py68U32 codepoint;
    int previous_cased = 0;
    int title_previous_cased = 0;
    while (byte_offset < self->length) {
        Py68U16 properties;
        int mapping_mode = mode;
#if defined(PY68K_UNICODE)
        Py68U32 next_offset;
        int preceded_by_cased = previous_cased;
#endif
        if (py68_string_next_codepoint(self, &byte_offset, &codepoint) !=
            PY68_STATUS_OK)
            return PY68_STATUS_SOURCE_ERROR;
#if defined(PY68K_UNICODE)
        next_offset = byte_offset;
#endif
        properties = py68_sm_unicode_properties(codepoint);
        if (mode == 2) {
            mapping_mode = codepoint_index == 0 ? 2 : 1;
        } else if (mode == 3) {
            if ((properties & (PY68_UNICODE_UPPER | PY68_UNICODE_TITLE)) != 0)
                mapping_mode = 1;
            else if ((properties & PY68_UNICODE_LOWER) != 0)
                mapping_mode = 0;
            else
                mapping_mode = -1;
        } else if (mode == 5) {
            if ((properties & PY68_UNICODE_CASED) == 0) {
                mapping_mode = -1;
            } else {
                mapping_mode = title_previous_cased ? 1 : 2;
            }
        }

        if (mapping_mode == -1) {
            if (py68_sm_append_codepoint(codepoint, buffer, *length,
                                         &output_length) != PY68_STATUS_OK)
                return buffer == NULL ? PY68_STATUS_MEMORY_ERROR
                                      : PY68_STATUS_INTERNAL_ERROR;
#if defined(PY68K_UNICODE)
        } else if (mapping_mode == 1 && codepoint == 0x03a3 &&
                   py68_sm_is_final_sigma(self, next_offset,
                                          preceded_by_cased)) {
            if (py68_sm_append_codepoint(0x03c2, buffer, *length,
                                         &output_length) != PY68_STATUS_OK)
                return buffer == NULL ? PY68_STATUS_MEMORY_ERROR
                                      : PY68_STATUS_INTERNAL_ERROR;
        } else {
            const Py68UnicodeMapping *mapping =
                py68_sm_unicode_mapping(codepoint, mapping_mode);
            if (mapping == NULL) {
                if (py68_sm_append_codepoint(codepoint, buffer, *length,
                                             &output_length) != PY68_STATUS_OK)
                    return buffer == NULL ? PY68_STATUS_MEMORY_ERROR
                                          : PY68_STATUS_INTERNAL_ERROR;
            } else {
                const Py68U32 *values =
                    py68_sm_unicode_mapping_values(mapping_mode);
                Py68U32 item;
                for (item = 0; item < mapping->length; ++item) {
                    if (py68_sm_append_codepoint(
                            values[mapping->offset + item], buffer, *length,
                            &output_length) != PY68_STATUS_OK)
                        return buffer == NULL ? PY68_STATUS_MEMORY_ERROR
                                              : PY68_STATUS_INTERNAL_ERROR;
                }
            }
        }
#else
        } else {
            Py68U32 mapped = codepoint;
            if (mapping_mode == 0 || mapping_mode == 2) {
                if (mapped >= (Py68U32)'a' && mapped <= (Py68U32)'z')
                    mapped = mapped - (Py68U32)'a' + (Py68U32)'A';
            } else if (mapping_mode == 1 || mapping_mode == 4) {
                if (mapped >= (Py68U32)'A' && mapped <= (Py68U32)'Z')
                    mapped = mapped - (Py68U32)'A' + (Py68U32)'a';
            }
            if (py68_sm_append_codepoint(mapped, buffer, *length,
                                         &output_length) != PY68_STATUS_OK)
                return buffer == NULL ? PY68_STATUS_MEMORY_ERROR
                                      : PY68_STATUS_INTERNAL_ERROR;
        }
#endif
        if ((properties & PY68_UNICODE_CASED) != 0) {
            previous_cased = 1;
        } else if ((properties & PY68_UNICODE_CASE_IGNORABLE) == 0) {
            previous_cased = 0;
        }
        if (mode == 5)
            title_previous_cased = (properties & PY68_UNICODE_CASED) != 0;
        ++codepoint_index;
    }
    *length = output_length;
    return PY68_STATUS_OK;
}

static int py68_sm_require_string(Py68Runtime *runtime, Py68Value value,
                                  Py68String **out, const char *message)
{
    if (value.type != PY68_VALUE_OBJECT || value.as.object == NULL ||
        value.as.object->type != PY68_OBJECT_STRING) {
        py68_sm_error(runtime, PY68_ERROR_TYPE, message);
        return 0;
    }
    *out = (Py68String *)value.as.object;
    return 1;
}

static Py68Status py68_sm_require_self(Py68Runtime *runtime,
                                       Py68U16 argument_count,
                                       Py68Value *arguments, Py68U16 minimum,
                                       Py68U16 maximum, Py68String **self)
{
    if (argument_count < minimum || argument_count > maximum ||
        !py68_sm_require_string(runtime, arguments[0], self,
                                "string method requires a string"))
        return PY68_STATUS_RUNTIME_ERROR;
    return PY68_STATUS_OK;
}

typedef struct Py68StringSearchRange {
    Py68U32 start;
    Py68U32 end;
    Py68U32 codepoint_start;
    Py68U32 codepoint_end;
    int empty_range;
} Py68StringSearchRange;

static Py68Status py68_sm_search_range(Py68Runtime *runtime, Py68String *self,
                                       Py68U16 argument_count,
                                       Py68Value *arguments,
                                       Py68StringSearchRange *range)
{
    Py68U32 length;
    Py68I32 start = 0;
    Py68I32 end;
    if (py68_string_codepoint_length(self, &length) != PY68_STATUS_OK) {
        py68_sm_error(runtime, PY68_ERROR_VALUE, "string contains invalid UTF-8");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    end = (Py68I32)length;
    if (argument_count >= 3) {
        if (arguments[2].type != PY68_VALUE_INT &&
            arguments[2].type != PY68_VALUE_BOOL) {
            py68_sm_error(runtime, PY68_ERROR_TYPE, "slice indices must be int");
            return PY68_STATUS_RUNTIME_ERROR;
        }
        start = arguments[2].as.integer;
    }
    if (argument_count == 4) {
        if (arguments[3].type != PY68_VALUE_INT &&
            arguments[3].type != PY68_VALUE_BOOL) {
            py68_sm_error(runtime, PY68_ERROR_TYPE, "slice indices must be int");
            return PY68_STATUS_RUNTIME_ERROR;
        }
        end = arguments[3].as.integer;
    }
    if (start < 0) {
        start += (Py68I32)length;
        if (start < 0) start = 0;
    }
    if (end < 0) {
        end += (Py68I32)length;
        if (end < 0) end = 0;
    }
    if ((Py68U32)end > length) end = (Py68I32)length;
    range->empty_range = (Py68U32)start > length || start > end;
    if (range->empty_range) {
        range->start = range->end = 0;
        range->codepoint_start = range->codepoint_end = 0;
        return PY68_STATUS_OK;
    }
    range->codepoint_start = (Py68U32)start;
    range->codepoint_end = (Py68U32)end;
    if (py68_string_byte_offset(self, (Py68U32)start, &range->start) !=
            PY68_STATUS_OK ||
        py68_string_byte_offset(self, (Py68U32)end, &range->end) !=
            PY68_STATUS_OK) {
        py68_sm_error(runtime, PY68_ERROR_VALUE, "string contains invalid UTF-8");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    return PY68_STATUS_OK;
}

static int py68_sm_valid_text(Py68Runtime *runtime, Py68String *string)
{
    Py68U32 length;
    if (py68_string_codepoint_length(string, &length) == PY68_STATUS_OK)
        return 1;
    py68_sm_error(runtime, PY68_ERROR_VALUE, "string contains invalid UTF-8");
    return 0;
}

static Py68I32 py68_sm_search_index(Py68String *self, Py68I32 byte_index)
{
    Py68U32 pos;
    Py68I32 index = 0;
    if (byte_index < 0) return -1;
    for (pos = 0; pos < (Py68U32)byte_index; ++pos) {
        if (((Py68U8)self->data[pos] & 0xc0) != 0x80) ++index;
    }
    return index;
}

static int py68_sm_bytes_equal(const char *a, const char *b, Py68U32 length)
{
    return length == 0 || memcmp(a, b, length) == 0;
}

static Py68I32 py68_sm_find_bytes(const char *hay, const char *needle,
                                  Py68U32 needle_len, Py68U32 start,
                                  Py68U32 end)
{
    Py68U32 pos;
    if (needle_len == 0) return (Py68I32)start;
    if (start > end || needle_len > end - start) return -1;
    for (pos = start; pos + needle_len <= end; ++pos) {
        if (py68_sm_bytes_equal(hay + pos, needle, needle_len))
            return (Py68I32)pos;
    }
    return -1;
}

static Py68I32 py68_sm_rfind_bytes(const char *hay, const char *needle,
                                   Py68U32 needle_len, Py68U32 start,
                                   Py68U32 end)
{
    Py68U32 pos;
    if (needle_len == 0) return (Py68I32)end;
    if (start > end || needle_len > end - start) return -1;
    pos = end - needle_len;
    for (;;) {
        if (pos >= start &&
            py68_sm_bytes_equal(hay + pos, needle, needle_len))
            return (Py68I32)pos;
        if (pos == start) break;
        --pos;
    }
    return -1;
}

static Py68Status py68_sm_map_case(Py68Runtime *runtime, Py68String *self,
                                   int mode, Py68Value *result)
{
    char *buffer;
    Py68U32 length = 0;
    Py68String *out;
    Py68Status status;
    if (!py68_sm_valid_text(runtime, self)) return PY68_STATUS_RUNTIME_ERROR;
    status = py68_sm_case_pass(self, mode, NULL, &length);
    if (status != PY68_STATUS_OK) return status;
    if (length == (Py68U32)~(Py68U32)0) return PY68_STATUS_MEMORY_ERROR;
    buffer = (char *)py68_alloc(&runtime->allocator, PY68_MEM_TEMP, length + 1);
    if (buffer == NULL) return PY68_STATUS_MEMORY_ERROR;
    status = py68_sm_case_pass(self, mode, buffer, &length);
    if (status == PY68_STATUS_OK) {
        buffer[length] = '\0';
        status = py68_string_new_copy(runtime, buffer, length, &out);
    }
    py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer, length + 1);
    if (status != PY68_STATUS_OK) return status;
    *result = py68_value_from_object(&out->base);
    return PY68_STATUS_OK;
}

Py68Status py68_attr_string_upper(Py68Runtime *runtime, Py68U16 argument_count,
                                  Py68Value *arguments, Py68Value *result)
{
    Py68String *self;
    if (py68_sm_require_self(runtime, argument_count, arguments, 1, 1, &self) !=
        PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    return py68_sm_map_case(runtime, self, 0, result);
}

Py68Status py68_attr_string_lower(Py68Runtime *runtime, Py68U16 argument_count,
                                  Py68Value *arguments, Py68Value *result)
{
    Py68String *self;
    if (py68_sm_require_self(runtime, argument_count, arguments, 1, 1, &self) !=
        PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    return py68_sm_map_case(runtime, self, 1, result);
}

Py68Status py68_attr_string_casefold(Py68Runtime *runtime,
                                     Py68U16 argument_count,
                                     Py68Value *arguments, Py68Value *result)
{
    Py68String *self;
    if (py68_sm_require_self(runtime, argument_count, arguments, 1, 1, &self) !=
        PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    return py68_sm_map_case(runtime, self, 4, result);
}

Py68Status py68_attr_string_capitalize(Py68Runtime *runtime,
                                       Py68U16 argument_count,
                                       Py68Value *arguments, Py68Value *result)
{
    Py68String *self;
    if (py68_sm_require_self(runtime, argument_count, arguments, 1, 1, &self) !=
        PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    return py68_sm_map_case(runtime, self, 2, result);
}

Py68Status py68_attr_string_swapcase(Py68Runtime *runtime,
                                     Py68U16 argument_count,
                                     Py68Value *arguments, Py68Value *result)
{
    Py68String *self;
    if (py68_sm_require_self(runtime, argument_count, arguments, 1, 1, &self) !=
        PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    return py68_sm_map_case(runtime, self, 3, result);
}

Py68Status py68_attr_string_title(Py68Runtime *runtime, Py68U16 argument_count,
                                  Py68Value *arguments, Py68Value *result)
{
    Py68String *self;
    if (py68_sm_require_self(runtime, argument_count, arguments, 1, 1, &self) !=
        PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    return py68_sm_map_case(runtime, self, 5, result);
}

static Py68Status py68_sm_parse_sub_range(Py68Runtime *runtime,
                                          Py68U16 argument_count,
                                          Py68Value *arguments,
                                          Py68String **self, Py68String **sub,
                                          Py68StringSearchRange *range)
{
    if (py68_sm_require_self(runtime, argument_count, arguments, 2, 4, self) !=
        PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    if (!py68_sm_require_string(runtime, arguments[1], sub,
                                "substring must be a string"))
        return PY68_STATUS_RUNTIME_ERROR;
    if (!py68_sm_valid_text(runtime, *sub)) return PY68_STATUS_RUNTIME_ERROR;
    return py68_sm_search_range(runtime, *self, argument_count, arguments, range);
}

Py68Status py68_attr_string_find(Py68Runtime *runtime, Py68U16 argument_count,
                                 Py68Value *arguments, Py68Value *result)
{
    Py68String *self;
    Py68String *sub;
    Py68StringSearchRange range;
    Py68I32 found;
    if (py68_sm_parse_sub_range(runtime, argument_count, arguments, &self, &sub,
                                &range) != PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    found = range.empty_range ? -1 :
        py68_sm_find_bytes(self->data, sub->data, sub->length,
                           range.start, range.end);
    *result = py68_value_int(py68_sm_search_index(self, found));
    return PY68_STATUS_OK;
}

Py68Status py68_attr_string_rfind(Py68Runtime *runtime, Py68U16 argument_count,
                                  Py68Value *arguments, Py68Value *result)
{
    Py68String *self;
    Py68String *sub;
    Py68StringSearchRange range;
    Py68I32 found;
    if (py68_sm_parse_sub_range(runtime, argument_count, arguments, &self, &sub,
                                &range) != PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    found = range.empty_range ? -1 :
        py68_sm_rfind_bytes(self->data, sub->data, sub->length,
                            range.start, range.end);
    *result = py68_value_int(py68_sm_search_index(self, found));
    return PY68_STATUS_OK;
}

Py68Status py68_attr_string_index(Py68Runtime *runtime, Py68U16 argument_count,
                                  Py68Value *arguments, Py68Value *result)
{
    Py68Status status =
        py68_attr_string_find(runtime, argument_count, arguments, result);
    if (status != PY68_STATUS_OK) return status;
    if (result->as.integer < 0) {
        py68_sm_error(runtime, PY68_ERROR_VALUE, "substring not found");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    return PY68_STATUS_OK;
}

Py68Status py68_attr_string_rindex(Py68Runtime *runtime, Py68U16 argument_count,
                                   Py68Value *arguments, Py68Value *result)
{
    Py68Status status =
        py68_attr_string_rfind(runtime, argument_count, arguments, result);
    if (status != PY68_STATUS_OK) return status;
    if (result->as.integer < 0) {
        py68_sm_error(runtime, PY68_ERROR_VALUE, "substring not found");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    return PY68_STATUS_OK;
}

Py68Status py68_attr_string_count(Py68Runtime *runtime, Py68U16 argument_count,
                                  Py68Value *arguments, Py68Value *result)
{
    Py68String *self;
    Py68String *sub;
    Py68StringSearchRange range;
    Py68U32 count = 0;
    Py68U32 pos;
    if (py68_sm_parse_sub_range(runtime, argument_count, arguments, &self, &sub,
                                &range) != PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    if (range.empty_range) {
        *result = py68_value_int(0);
        return PY68_STATUS_OK;
    }
    if (sub->length == 0) {
        *result = py68_value_int((Py68I32)(range.codepoint_end -
                                           range.codepoint_start + 1));
        return PY68_STATUS_OK;
    }
    pos = range.start;
    while (sub->length <= range.end - pos) {
        Py68I32 found =
            py68_sm_find_bytes(self->data, sub->data, sub->length,
                               pos, range.end);
        if (found < 0) break;
        ++count;
        pos = (Py68U32)found + sub->length;
    }
    *result = py68_value_int((Py68I32)count);
    return PY68_STATUS_OK;
}

static int py68_sm_prefix_at(Py68String *self, Py68String *prefix, Py68U32 start,
                             Py68U32 end)
{
    if (prefix->length > end - start) return 0;
    return py68_sm_bytes_equal(self->data + start, prefix->data, prefix->length);
}

static int py68_sm_suffix_at(Py68String *self, Py68String *suffix, Py68U32 start,
                             Py68U32 end)
{
    if (suffix->length > end - start) return 0;
    return py68_sm_bytes_equal(self->data + end - suffix->length, suffix->data,
                               suffix->length);
}

static Py68Status py68_sm_startswith_endswith(Py68Runtime *runtime,
                                              Py68U16 argument_count,
                                              Py68Value *arguments,
                                              Py68Value *result, int is_start)
{
    Py68String *self;
    Py68StringSearchRange range;
    Py68Value prefix;
    if (py68_sm_require_self(runtime, argument_count, arguments, 2, 4, &self) !=
        PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    prefix = arguments[1];
    if (py68_sm_search_range(runtime, self, argument_count, arguments, &range) !=
        PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    if (prefix.type == PY68_VALUE_OBJECT && prefix.as.object != NULL &&
        prefix.as.object->type == PY68_OBJECT_STRING) {
        Py68String *p = (Py68String *)prefix.as.object;
        if (!py68_sm_valid_text(runtime, p)) return PY68_STATUS_RUNTIME_ERROR;
        *result = py68_value_bool(!range.empty_range &&
            (is_start ? py68_sm_prefix_at(self, p, range.start, range.end)
                      : py68_sm_suffix_at(self, p, range.start, range.end)));
        return PY68_STATUS_OK;
    }
    if (prefix.type == PY68_VALUE_OBJECT && prefix.as.object != NULL &&
        prefix.as.object->type == PY68_OBJECT_TUPLE) {
        Py68Tuple *tuple = (Py68Tuple *)prefix.as.object;
        Py68U32 index;
        for (index = 0; index < tuple->count; ++index) {
            Py68String *p;
            if (!py68_sm_require_string(runtime, tuple->items[index], &p,
                                        "tuple item must be a string"))
                return PY68_STATUS_RUNTIME_ERROR;
            if (!py68_sm_valid_text(runtime, p)) return PY68_STATUS_RUNTIME_ERROR;
            if (!range.empty_range &&
                (is_start ? py68_sm_prefix_at(self, p, range.start, range.end)
                          : py68_sm_suffix_at(self, p, range.start, range.end))) {
                *result = py68_value_bool(1);
                return PY68_STATUS_OK;
            }
        }
        *result = py68_value_bool(0);
        return PY68_STATUS_OK;
    }
    py68_sm_error(runtime, PY68_ERROR_TYPE,
                  "prefix/suffix must be string or tuple of strings");
    return PY68_STATUS_RUNTIME_ERROR;
}

Py68Status py68_attr_string_startswith(Py68Runtime *runtime,
                                       Py68U16 argument_count,
                                       Py68Value *arguments, Py68Value *result)
{
    return py68_sm_startswith_endswith(runtime, argument_count, arguments,
                                       result, 1);
}

Py68Status py68_attr_string_endswith(Py68Runtime *runtime,
                                     Py68U16 argument_count,
                                     Py68Value *arguments, Py68Value *result)
{
    return py68_sm_startswith_endswith(runtime, argument_count, arguments,
                                       result, 0);
}

static int py68_sm_char_in_set(Py68String *chars, Py68U32 codepoint,
                               int default_space)
{
    Py68U32 offset = 0;
    Py68U32 candidate;
    if (default_space) return py68_unicode_is_whitespace(codepoint);
    while (offset < chars->length) {
        if (py68_string_next_codepoint(chars, &offset, &candidate) !=
            PY68_STATUS_OK)
            return 0;
        if (candidate == codepoint) return 1;
    }
    return 0;
}

static Py68Status py68_sm_strip_impl(Py68Runtime *runtime, Py68String *self,
                                     Py68String *chars,
                                     int default_space, int left, int right,
                                     Py68Value *result)
{
    Py68U32 offset = 0;
    Py68U32 codepoint;
    Py68U32 start = 0;
    Py68U32 end = 0;
    int found_nonmatching = 0;
    Py68String *out;
    Py68Status status;
    if (!py68_sm_valid_text(runtime, self) ||
        (!default_space && !py68_sm_valid_text(runtime, chars)))
        return PY68_STATUS_RUNTIME_ERROR;
    while (offset < self->length) {
        Py68U32 codepoint_start = offset;
        if (py68_string_next_codepoint(self, &offset, &codepoint) !=
            PY68_STATUS_OK) {
            py68_sm_error(runtime, PY68_ERROR_VALUE,
                          "string contains invalid UTF-8");
            return PY68_STATUS_RUNTIME_ERROR;
        }
        if (!py68_sm_char_in_set(chars, codepoint, default_space)) {
            if (!found_nonmatching) start = codepoint_start;
            end = offset;
            found_nonmatching = 1;
        }
    }
    if (!found_nonmatching) {
        start = end = 0;
    } else {
        if (!left) start = 0;
        if (!right) end = self->length;
    }
    status = py68_string_new_copy(runtime, self->data + start, end - start, &out);
    if (status != PY68_STATUS_OK) return status;
    *result = py68_value_from_object(&out->base);
    return PY68_STATUS_OK;
}

static Py68Status py68_sm_strip_args(Py68Runtime *runtime,
                                     Py68U16 argument_count,
                                     Py68Value *arguments, int left, int right,
                                     Py68Value *result)
{
    Py68String *self;
    Py68String *chars = NULL;
    int default_space = 1;
    if (py68_sm_require_self(runtime, argument_count, arguments, 1, 2, &self) !=
        PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    if (argument_count == 2) {
        Py68String *set;
        if (arguments[1].type == PY68_VALUE_NONE) {
            default_space = 1;
        } else if (py68_sm_require_string(runtime, arguments[1], &set,
                                          "strip chars must be a string")) {
            chars = set;
            default_space = 0;
        } else {
            return PY68_STATUS_RUNTIME_ERROR;
        }
    }
    return py68_sm_strip_impl(runtime, self, chars, default_space,
                              left, right, result);
}

Py68Status py68_attr_string_strip(Py68Runtime *runtime, Py68U16 argument_count,
                                  Py68Value *arguments, Py68Value *result)
{
    return py68_sm_strip_args(runtime, argument_count, arguments, 1, 1, result);
}

Py68Status py68_attr_string_lstrip(Py68Runtime *runtime, Py68U16 argument_count,
                                   Py68Value *arguments, Py68Value *result)
{
    return py68_sm_strip_args(runtime, argument_count, arguments, 1, 0, result);
}

Py68Status py68_attr_string_rstrip(Py68Runtime *runtime, Py68U16 argument_count,
                                   Py68Value *arguments, Py68Value *result)
{
    return py68_sm_strip_args(runtime, argument_count, arguments, 0, 1, result);
}

Py68Status py68_attr_string_removeprefix(Py68Runtime *runtime,
                                         Py68U16 argument_count,
                                         Py68Value *arguments,
                                         Py68Value *result)
{
    Py68String *self;
    Py68String *prefix;
    Py68String *out;
    Py68Status status;
    if (py68_sm_require_self(runtime, argument_count, arguments, 2, 2, &self) !=
            PY68_STATUS_OK ||
        !py68_sm_require_string(runtime, arguments[1], &prefix,
                                "prefix must be a string"))
        return PY68_STATUS_RUNTIME_ERROR;
    if (prefix->length <= self->length &&
        py68_sm_bytes_equal(self->data, prefix->data, prefix->length))
        status = py68_string_new_copy(runtime, self->data + prefix->length,
                                      self->length - prefix->length, &out);
    else
        status = py68_string_new_copy(runtime, self->data, self->length, &out);
    if (status != PY68_STATUS_OK) return status;
    *result = py68_value_from_object(&out->base);
    return PY68_STATUS_OK;
}

Py68Status py68_attr_string_removesuffix(Py68Runtime *runtime,
                                         Py68U16 argument_count,
                                         Py68Value *arguments,
                                         Py68Value *result)
{
    Py68String *self;
    Py68String *suffix;
    Py68String *out;
    Py68Status status;
    if (py68_sm_require_self(runtime, argument_count, arguments, 2, 2, &self) !=
            PY68_STATUS_OK ||
        !py68_sm_require_string(runtime, arguments[1], &suffix,
                                "suffix must be a string"))
        return PY68_STATUS_RUNTIME_ERROR;
    if (suffix->length <= self->length &&
        py68_sm_bytes_equal(self->data + self->length - suffix->length,
                            suffix->data, suffix->length))
        status = py68_string_new_copy(runtime, self->data,
                                      self->length - suffix->length, &out);
    else
        status = py68_string_new_copy(runtime, self->data, self->length, &out);
    if (status != PY68_STATUS_OK) return status;
    *result = py68_value_from_object(&out->base);
    return PY68_STATUS_OK;
}

static Py68Status py68_sm_append_slice(Py68Runtime *runtime, Py68List *list,
                                       Py68String *self, Py68U32 start,
                                       Py68U32 end)
{
    Py68String *part;
    Py68Status status =
        py68_string_new_copy(runtime, self->data + start, end - start, &part);
    if (status != PY68_STATUS_OK) return status;
    status = py68_list_append_copy(runtime, list, py68_value_from_object(&part->base));
    py68_object_release(runtime, &part->base);
    return status;
}

/* offset points just past a valid UTF-8 code point. */
static Py68Status py68_sm_previous_codepoint(Py68String *string,
                                             Py68U32 *offset,
                                             Py68U32 *codepoint)
{
    Py68U32 start;
    Py68U32 width;
    Py68U8 first;
    if (*offset == 0 || *offset > string->length)
        return PY68_STATUS_SOURCE_ERROR;
    start = *offset - 1;
    while (start > 0 &&
           (((Py68U8)string->data[start] & 0xc0) == 0x80))
        --start;
    first = (Py68U8)string->data[start];
    if (first < 0x80) {
        width = 1;
        *codepoint = first;
    } else if (first < 0xe0) {
        width = 2;
        *codepoint = ((Py68U32)(first & 0x1f) << 6) |
                     ((Py68U8)string->data[start + 1] & 0x3f);
    } else if (first < 0xf0) {
        width = 3;
        *codepoint = ((Py68U32)(first & 0x0f) << 12) |
                     (((Py68U8)string->data[start + 1] & 0x3f) << 6) |
                     ((Py68U8)string->data[start + 2] & 0x3f);
    } else {
        width = 4;
        *codepoint = ((Py68U32)(first & 0x07) << 18) |
                     (((Py68U8)string->data[start + 1] & 0x3f) << 12) |
                     (((Py68U8)string->data[start + 2] & 0x3f) << 6) |
                     ((Py68U8)string->data[start + 3] & 0x3f);
    }
    if (start + width != *offset) return PY68_STATUS_SOURCE_ERROR;
    *offset = start;
    return PY68_STATUS_OK;
}

static Py68Status py68_sm_split_ws(Py68Runtime *runtime, Py68String *self,
                                   Py68I32 maxsplit, int from_right,
                                   Py68Value *result)
{
    Py68List *list;
    Py68List *reverse_list = NULL;
    Py68U32 index;
    Py68I32 splits = 0;
    Py68Status status;

    if (!py68_sm_valid_text(runtime, self)) return PY68_STATUS_RUNTIME_ERROR;
    status = py68_list_new(runtime, &list);
    if (status != PY68_STATUS_OK) return status;
    if (!from_right) {
        index = 0;
        while (index < self->length) {
            Py68U32 start;
            Py68U32 codepoint;
            while (index < self->length) {
                if (py68_string_next_codepoint(self, &index, &codepoint) !=
                    PY68_STATUS_OK) {
                    py68_object_release(runtime, &list->base);
                    py68_sm_error(runtime, PY68_ERROR_VALUE,
                                  "string contains invalid UTF-8");
                    return PY68_STATUS_RUNTIME_ERROR;
                }
                if (!py68_unicode_is_whitespace(codepoint)) {
                    index -= (codepoint <= 0x7f ? 1UL :
                              codepoint <= 0x7ff ? 2UL :
                              codepoint <= 0xffff ? 3UL : 4UL);
                    break;
                }
            }
            if (index >= self->length) break;
            if (maxsplit >= 0 && splits >= maxsplit) {
                status = py68_sm_append_slice(runtime, list, self, index,
                                              self->length);
                if (status != PY68_STATUS_OK) {
                    py68_object_release(runtime, &list->base);
                    return status;
                }
                break;
            }
            start = index;
            while (index < self->length) {
                Py68U32 codepoint_start = index;
                if (py68_string_next_codepoint(self, &index, &codepoint) !=
                    PY68_STATUS_OK) {
                    py68_object_release(runtime, &list->base);
                    py68_sm_error(runtime, PY68_ERROR_VALUE,
                                  "string contains invalid UTF-8");
                    return PY68_STATUS_RUNTIME_ERROR;
                }
                if (py68_unicode_is_whitespace(codepoint)) {
                    index = codepoint_start;
                    break;
                }
            }
            status = py68_sm_append_slice(runtime, list, self, start, index);
            if (status != PY68_STATUS_OK) {
                py68_object_release(runtime, &list->base);
                return status;
            }
            ++splits;
        }
        *result = py68_value_from_object(&list->base);
        return PY68_STATUS_OK;
    }

    status = py68_list_new(runtime, &reverse_list);
    if (status != PY68_STATUS_OK) {
        py68_object_release(runtime, &list->base);
        return status;
    }
    {
        Py68U32 end = self->length;
        Py68U32 codepoint;
        while (end > 0) {
            Py68U32 previous = end;
            if (py68_sm_previous_codepoint(self, &previous, &codepoint) !=
                PY68_STATUS_OK) {
                py68_object_release(runtime, &reverse_list->base);
                py68_object_release(runtime, &list->base);
                py68_sm_error(runtime, PY68_ERROR_VALUE,
                              "string contains invalid UTF-8");
                return PY68_STATUS_RUNTIME_ERROR;
            }
            if (!py68_unicode_is_whitespace(codepoint)) break;
            end = previous;
        }
        if (end != 0 && maxsplit == 0) {
            status = py68_sm_append_slice(runtime, reverse_list, self, 0,
                                          end);
        } else {
            while (end > 0 && status == PY68_STATUS_OK) {
                Py68U32 start = end;
                Py68U32 previous;
                while (start > 0) {
                    previous = start;
                    if (py68_sm_previous_codepoint(self, &previous,
                                                   &codepoint) !=
                        PY68_STATUS_OK) {
                        status = PY68_STATUS_RUNTIME_ERROR;
                        break;
                    }
                    if (py68_unicode_is_whitespace(codepoint)) break;
                    start = previous;
                }
                if (status != PY68_STATUS_OK) break;
                status = py68_sm_append_slice(runtime, reverse_list, self,
                                              start, end);
                if (status != PY68_STATUS_OK) break;
                ++splits;
                end = start;
                while (end > 0) {
                    previous = end;
                    if (py68_sm_previous_codepoint(self, &previous,
                                                   &codepoint) !=
                        PY68_STATUS_OK) {
                        status = PY68_STATUS_RUNTIME_ERROR;
                        break;
                    }
                    if (!py68_unicode_is_whitespace(codepoint)) break;
                    end = previous;
                }
                if (status != PY68_STATUS_OK) break;
                if (maxsplit >= 0 && splits >= maxsplit) {
                    if (end > 0)
                        status = py68_sm_append_slice(runtime, reverse_list,
                                                      self, 0, end);
                    end = 0;
                }
            }
        }
    }
    if (status == PY68_STATUS_OK) {
        Py68U32 item;
        for (item = reverse_list->count; item > 0; --item) {
            status = py68_list_append_copy(
                runtime, list, reverse_list->items[item - 1]);
            if (status != PY68_STATUS_OK) break;
        }
    }
    py68_object_release(runtime, &reverse_list->base);
    if (status != PY68_STATUS_OK) {
        py68_object_release(runtime, &list->base);
        return status;
    }
    *result = py68_value_from_object(&list->base);
    return PY68_STATUS_OK;
}

static Py68Status py68_sm_split_sep(Py68Runtime *runtime, Py68String *self,
                                    Py68String *sep, Py68I32 maxsplit,
                                    int from_right, Py68Value *result)
{
    Py68List *list;
    Py68Status status;
    Py68U32 start = 0;
    Py68I32 splits = 0;
    if (sep->length == 0) {
        py68_sm_error(runtime, PY68_ERROR_VALUE, "empty separator");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    status = py68_list_new(runtime, &list);
    if (status != PY68_STATUS_OK) return status;
    if (!from_right) {
        while (start <= self->length) {
            Py68I32 found;
            if (maxsplit >= 0 && splits >= maxsplit) {
                status = py68_sm_append_slice(runtime, list, self, start,
                                              self->length);
                if (status != PY68_STATUS_OK) {
                    py68_object_release(runtime, &list->base);
                    return status;
                }
                break;
            }
            found = py68_sm_find_bytes(self->data, sep->data,
                                       sep->length, start, self->length);
            if (found < 0) {
                status = py68_sm_append_slice(runtime, list, self, start,
                                              self->length);
                if (status != PY68_STATUS_OK) {
                    py68_object_release(runtime, &list->base);
                    return status;
                }
                break;
            }
            status = py68_sm_append_slice(runtime, list, self, start,
                                          (Py68U32)found);
            if (status != PY68_STATUS_OK) {
                py68_object_release(runtime, &list->base);
                return status;
            }
            start = (Py68U32)found + sep->length;
            ++splits;
        }
    } else {
        /* Collect from the right then reverse. */
        Py68U32 end = self->length;
        Py68List *temp;
        Py68U32 index;
        status = py68_list_new(runtime, &temp);
        if (status != PY68_STATUS_OK) {
            py68_object_release(runtime, &list->base);
            return status;
        }
        while (end > 0) {
            Py68I32 found;
            if (maxsplit >= 0 && splits >= maxsplit) {
                status = py68_sm_append_slice(runtime, temp, self, 0, end);
                if (status != PY68_STATUS_OK) {
                    py68_object_release(runtime, &temp->base);
                    py68_object_release(runtime, &list->base);
                    return status;
                }
                break;
            }
            found = py68_sm_rfind_bytes(self->data, sep->data,
                                        sep->length, 0, end);
            if (found < 0) {
                status = py68_sm_append_slice(runtime, temp, self, 0, end);
                if (status != PY68_STATUS_OK) {
                    py68_object_release(runtime, &temp->base);
                    py68_object_release(runtime, &list->base);
                    return status;
                }
                break;
            }
            status = py68_sm_append_slice(runtime, temp, self,
                                          (Py68U32)found + sep->length, end);
            if (status != PY68_STATUS_OK) {
                py68_object_release(runtime, &temp->base);
                py68_object_release(runtime, &list->base);
                return status;
            }
            end = (Py68U32)found;
            ++splits;
            if (end == 0) {
                status = py68_sm_append_slice(runtime, temp, self, 0, 0);
                if (status != PY68_STATUS_OK) {
                    py68_object_release(runtime, &temp->base);
                    py68_object_release(runtime, &list->base);
                    return status;
                }
                break;
            }
        }
        if (temp->count == 0) {
            status = py68_sm_append_slice(runtime, temp, self, 0, self->length);
            if (status != PY68_STATUS_OK) {
                py68_object_release(runtime, &temp->base);
                py68_object_release(runtime, &list->base);
                return status;
            }
        }
        for (index = temp->count; index > 0; --index) {
            status = py68_list_append_copy(runtime, list,
                                           temp->items[index - 1]);
            if (status != PY68_STATUS_OK) {
                py68_object_release(runtime, &temp->base);
                py68_object_release(runtime, &list->base);
                return status;
            }
        }
        py68_object_release(runtime, &temp->base);
    }
    *result = py68_value_from_object(&list->base);
    return PY68_STATUS_OK;
}

static Py68Status py68_sm_split_common(Py68Runtime *runtime,
                                       Py68U16 argument_count,
                                       Py68Value *arguments, int from_right,
                                       Py68Value *result)
{
    Py68String *self;
    Py68I32 maxsplit = -1;
    if (py68_sm_require_self(runtime, argument_count, arguments, 1, 3, &self) !=
        PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    if (argument_count >= 3) {
        if (arguments[2].type != PY68_VALUE_INT &&
            arguments[2].type != PY68_VALUE_BOOL) {
            py68_sm_error(runtime, PY68_ERROR_TYPE, "maxsplit must be int");
            return PY68_STATUS_RUNTIME_ERROR;
        }
        maxsplit = arguments[2].as.integer;
    }
    if (argument_count == 1 ||
        (argument_count >= 2 && arguments[1].type == PY68_VALUE_NONE)) {
        return py68_sm_split_ws(runtime, self, maxsplit, from_right, result);
    }
    {
        Py68String *sep;
        if (!py68_sm_require_string(runtime, arguments[1], &sep,
                                    "separator must be a string"))
            return PY68_STATUS_RUNTIME_ERROR;
        return py68_sm_split_sep(runtime, self, sep, maxsplit, from_right,
                                 result);
    }
}

Py68Status py68_attr_string_split(Py68Runtime *runtime, Py68U16 argument_count,
                                  Py68Value *arguments, Py68Value *result)
{
    return py68_sm_split_common(runtime, argument_count, arguments, 0, result);
}

Py68Status py68_attr_string_rsplit(Py68Runtime *runtime, Py68U16 argument_count,
                                   Py68Value *arguments, Py68Value *result)
{
    return py68_sm_split_common(runtime, argument_count, arguments, 1, result);
}

Py68Status py68_attr_string_splitlines(Py68Runtime *runtime,
                                       Py68U16 argument_count,
                                       Py68Value *arguments, Py68Value *result)
{
    Py68String *self;
    Py68List *list;
    Py68U32 index = 0;
    int keepends = 0;
    Py68Status status;
    if (py68_sm_require_self(runtime, argument_count, arguments, 1, 2, &self) !=
        PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    if (argument_count == 2) {
        if (arguments[1].type != PY68_VALUE_BOOL &&
            arguments[1].type != PY68_VALUE_INT) {
            py68_sm_error(runtime, PY68_ERROR_TYPE, "keepends must be bool/int");
            return PY68_STATUS_RUNTIME_ERROR;
        }
        keepends = arguments[1].as.integer != 0;
    }
    if (!py68_sm_valid_text(runtime, self)) return PY68_STATUS_RUNTIME_ERROR;
    status = py68_list_new(runtime, &list);
    if (status != PY68_STATUS_OK) return status;
    while (index < self->length) {
        Py68U32 start = index;
        Py68U32 end = self->length;
        while (index < self->length) {
            Py68U32 codepoint_start = index;
            Py68U32 codepoint;
            if (py68_string_next_codepoint(self, &index, &codepoint) !=
                PY68_STATUS_OK) {
                py68_object_release(runtime, &list->base);
                py68_sm_error(runtime, PY68_ERROR_VALUE,
                              "string contains invalid UTF-8");
                return PY68_STATUS_RUNTIME_ERROR;
            }
            if (codepoint == 0x000a || codepoint == 0x000d ||
                codepoint == 0x000b || codepoint == 0x000c
#if defined(PY68K_UNICODE)
                || (codepoint >= 0x001c && codepoint <= 0x001e) ||
                codepoint == 0x0085 || codepoint == 0x2028 ||
                codepoint == 0x2029
#endif
                ) {
                end = codepoint_start;
                if (codepoint == 0x000d && index < self->length &&
                    (Py68U8)self->data[index] == (Py68U8)'\n')
                    ++index;
                if (keepends) end = index;
                break;
            }
        }
        status = py68_sm_append_slice(runtime, list, self, start, end);
        if (status != PY68_STATUS_OK) {
            py68_object_release(runtime, &list->base);
            return status;
        }
    }
    *result = py68_value_from_object(&list->base);
    return PY68_STATUS_OK;
}

static Py68Status py68_sm_partition(Py68Runtime *runtime, Py68String *self,
                                    Py68String *sep, int from_right,
                                    Py68Value *result)
{
    Py68Tuple *tuple;
    Py68String *before;
    Py68String *middle;
    Py68String *after;
    Py68I32 found;
    Py68Status status;
    if (sep->length == 0) {
        py68_sm_error(runtime, PY68_ERROR_VALUE, "empty separator");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    found = from_right
                ? py68_sm_rfind_bytes(self->data, sep->data,
                                      sep->length, 0, self->length)
                : py68_sm_find_bytes(self->data, sep->data,
                                     sep->length, 0, self->length);
    status = py68_tuple_new(runtime, 3, &tuple);
    if (status != PY68_STATUS_OK) return status;
    if (found < 0) {
        if (from_right) {
            status = py68_string_new_copy(runtime, "", 0, &before);
            if (status == PY68_STATUS_OK)
                status = py68_string_new_copy(runtime, "", 0, &middle);
            if (status == PY68_STATUS_OK)
                status = py68_string_new_copy(runtime, self->data, self->length,
                                              &after);
        } else {
            status = py68_string_new_copy(runtime, self->data, self->length,
                                          &before);
            if (status == PY68_STATUS_OK)
                status = py68_string_new_copy(runtime, "", 0, &middle);
            if (status == PY68_STATUS_OK)
                status = py68_string_new_copy(runtime, "", 0, &after);
        }
    } else {
        status = py68_string_new_copy(runtime, self->data, (Py68U32)found,
                                      &before);
        if (status == PY68_STATUS_OK)
            status = py68_string_new_copy(runtime, sep->data, sep->length,
                                          &middle);
        if (status == PY68_STATUS_OK)
            status = py68_string_new_copy(
                runtime, self->data + (Py68U32)found + sep->length,
                self->length - (Py68U32)found - sep->length, &after);
    }
    if (status != PY68_STATUS_OK) {
        py68_object_release(runtime, &tuple->base);
        return status;
    }
    tuple->items[0] = py68_value_from_object(&before->base);
    tuple->items[1] = py68_value_from_object(&middle->base);
    tuple->items[2] = py68_value_from_object(&after->base);
    *result = py68_value_from_object(&tuple->base);
    return PY68_STATUS_OK;
}

Py68Status py68_attr_string_partition(Py68Runtime *runtime,
                                      Py68U16 argument_count,
                                      Py68Value *arguments, Py68Value *result)
{
    Py68String *self;
    Py68String *sep;
    if (py68_sm_require_self(runtime, argument_count, arguments, 2, 2, &self) !=
            PY68_STATUS_OK ||
        !py68_sm_require_string(runtime, arguments[1], &sep,
                                "separator must be a string"))
        return PY68_STATUS_RUNTIME_ERROR;
    return py68_sm_partition(runtime, self, sep, 0, result);
}

Py68Status py68_attr_string_rpartition(Py68Runtime *runtime,
                                       Py68U16 argument_count,
                                       Py68Value *arguments, Py68Value *result)
{
    Py68String *self;
    Py68String *sep;
    if (py68_sm_require_self(runtime, argument_count, arguments, 2, 2, &self) !=
            PY68_STATUS_OK ||
        !py68_sm_require_string(runtime, arguments[1], &sep,
                                "separator must be a string"))
        return PY68_STATUS_RUNTIME_ERROR;
    return py68_sm_partition(runtime, self, sep, 1, result);
}

Py68Status py68_attr_string_join(Py68Runtime *runtime, Py68U16 argument_count,
                                 Py68Value *arguments, Py68Value *result)
{
    Py68String *self;
    Py68Value *items = NULL;
    Py68U32 count = 0;
    Py68U32 index;
    Py68U32 total = 0;
    char *buffer;
    Py68U32 offset = 0;
    Py68String *out;
    Py68Status status;
    if (py68_sm_require_self(runtime, argument_count, arguments, 2, 2, &self) !=
        PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    if (arguments[1].type != PY68_VALUE_OBJECT || arguments[1].as.object == NULL) {
        py68_sm_error(runtime, PY68_ERROR_TYPE, "join argument must be list or tuple");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    if (arguments[1].as.object->type == PY68_OBJECT_LIST) {
        Py68List *list = (Py68List *)arguments[1].as.object;
        items = list->items;
        count = list->count;
    } else if (arguments[1].as.object->type == PY68_OBJECT_TUPLE) {
        Py68Tuple *tuple = (Py68Tuple *)arguments[1].as.object;
        items = tuple->items;
        count = tuple->count;
    } else {
        py68_sm_error(runtime, PY68_ERROR_TYPE, "join argument must be list or tuple");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    for (index = 0; index < count; ++index) {
        Py68String *part;
        if (!py68_sm_require_string(runtime, items[index], &part,
                                    "sequence item must be a string"))
            return PY68_STATUS_RUNTIME_ERROR;
        if (index > 0) {
            if (total > (Py68U32)~(Py68U32)0 - self->length) {
                py68_sm_error(runtime, PY68_ERROR_OVERFLOW, "join result too large");
                return PY68_STATUS_RUNTIME_ERROR;
            }
            total += self->length;
        }
        if (total > (Py68U32)~(Py68U32)0 - part->length) {
            py68_sm_error(runtime, PY68_ERROR_OVERFLOW, "join result too large");
            return PY68_STATUS_RUNTIME_ERROR;
        }
        total += part->length;
    }
    buffer = (char *)py68_alloc(&runtime->allocator, PY68_MEM_TEMP, total + 1);
    if (buffer == NULL) return PY68_STATUS_MEMORY_ERROR;
    for (index = 0; index < count; ++index) {
        Py68String *part = (Py68String *)items[index].as.object;
        if (index > 0 && self->length != 0) {
            memcpy(buffer + offset, self->data, self->length);
            offset += self->length;
        }
        if (part->length != 0) {
            memcpy(buffer + offset, part->data, part->length);
            offset += part->length;
        }
    }
    buffer[total] = '\0';
    status = py68_string_new_copy(runtime, buffer, total, &out);
    py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer, total + 1);
    if (status != PY68_STATUS_OK) return status;
    *result = py68_value_from_object(&out->base);
    return PY68_STATUS_OK;
}

Py68Status py68_attr_string_replace(Py68Runtime *runtime,
                                    Py68U16 argument_count,
                                    Py68Value *arguments, Py68Value *result)
{
    Py68String *self;
    Py68String *old_s;
    Py68String *new_s;
    Py68I32 count = -1;
    Py68U32 capacity;
    Py68U32 length = 0;
    char *buffer;
    Py68U32 pos = 0;
    Py68U32 match_count = 0;
    Py68U32 character_count;
    Py68I32 replacements = 0;
    Py68String *out;
    Py68Status status;
    if (py68_sm_require_self(runtime, argument_count, arguments, 3, 4, &self) !=
            PY68_STATUS_OK ||
        !py68_sm_require_string(runtime, arguments[1], &old_s,
                                "old must be a string") ||
        !py68_sm_require_string(runtime, arguments[2], &new_s,
                                "new must be a string"))
        return PY68_STATUS_RUNTIME_ERROR;
    if (argument_count == 4) {
        if (arguments[3].type != PY68_VALUE_INT &&
            arguments[3].type != PY68_VALUE_BOOL) {
            py68_sm_error(runtime, PY68_ERROR_TYPE, "count must be int");
            return PY68_STATUS_RUNTIME_ERROR;
        }
        count = arguments[3].as.integer;
    }
    if (!py68_sm_valid_text(runtime, self) ||
        !py68_sm_valid_text(runtime, old_s) ||
        !py68_sm_valid_text(runtime, new_s))
        return PY68_STATUS_RUNTIME_ERROR;
    if (count == 0) {
        status = py68_string_new_copy(runtime, self->data, self->length, &out);
        if (status != PY68_STATUS_OK) return status;
        *result = py68_value_from_object(&out->base);
        return PY68_STATUS_OK;
    }
    if (old_s->length == 0) {
        status = py68_string_codepoint_length(self, &character_count);
        if (status != PY68_STATUS_OK) return status;
        match_count = character_count + 1;
        if (count >= 0 && match_count > (Py68U32)count)
            match_count = (Py68U32)count;
    } else {
        while (pos <= self->length && (count < 0 || match_count < (Py68U32)count)) {
            Py68I32 found = py68_sm_find_bytes(self->data, old_s->data,
                                               old_s->length, pos, self->length);
            if (found < 0) break;
            ++match_count;
            pos = (Py68U32)found + old_s->length;
        }
    }
    capacity = self->length - match_count * old_s->length;
    if (new_s->length != 0 &&
        match_count > ((Py68U32)~(Py68U32)0 - 1 - capacity) / new_s->length) {
        py68_sm_error(runtime, PY68_ERROR_OVERFLOW, "replacement result too large");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    capacity += match_count * new_s->length + 1;
    pos = 0;
    buffer = (char *)py68_alloc(&runtime->allocator, PY68_MEM_TEMP, capacity);
    if (buffer == NULL) return PY68_STATUS_MEMORY_ERROR;
    if (old_s->length == 0) {
        /* Insert new around every character, including ends: 'abc'+'-' -> -a-b-c- */
        while (pos <= self->length) {
            if (count >= 0 && replacements >= count) {
                if (pos < self->length) {
                    memcpy(buffer + length, self->data + pos, self->length - pos);
                    length += self->length - pos;
                }
                break;
            }
            if (new_s->length != 0) {
                memcpy(buffer + length, new_s->data, new_s->length);
                length += new_s->length;
            }
            ++replacements;
            if (pos == self->length) break;
            buffer[length++] = self->data[pos++];
            while (pos < self->length &&
                   ((Py68U8)self->data[pos] & 0xc0) == 0x80)
                buffer[length++] = self->data[pos++];
        }
    } else {
        while (pos <= self->length) {
            Py68I32 found;
            if (count >= 0 && replacements >= count) {
                memcpy(buffer + length, self->data + pos, self->length - pos);
                length += self->length - pos;
                break;
            }
            found = py68_sm_find_bytes(self->data, old_s->data,
                                       old_s->length, pos, self->length);
            if (found < 0) {
                memcpy(buffer + length, self->data + pos, self->length - pos);
                length += self->length - pos;
                break;
            }
            if ((Py68U32)found > pos) {
                memcpy(buffer + length, self->data + pos, (Py68U32)found - pos);
                length += (Py68U32)found - pos;
            }
            if (new_s->length != 0) {
                memcpy(buffer + length, new_s->data, new_s->length);
                length += new_s->length;
            }
            pos = (Py68U32)found + old_s->length;
            ++replacements;
        }
    }
    status = py68_string_new_copy(runtime, buffer, length, &out);
    py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer, capacity);
    if (status != PY68_STATUS_OK) return status;
    *result = py68_value_from_object(&out->base);
    return PY68_STATUS_OK;
}

static Py68Status py68_sm_get_fillchar(Py68Runtime *runtime, Py68Value value,
                                       const char **fill, Py68U32 *fill_length)
{
    Py68String *string;
    Py68U32 length;
    if (!py68_sm_require_string(runtime, value, &string,
                                "fillchar must be a string"))
        return PY68_STATUS_RUNTIME_ERROR;
    if (py68_string_codepoint_length(string, &length) != PY68_STATUS_OK) {
        py68_sm_error(runtime, PY68_ERROR_VALUE, "string contains invalid UTF-8");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    if (length != 1) {
        py68_sm_error(runtime, PY68_ERROR_TYPE,
                      "fillchar must be exactly one character");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    *fill = string->data;
    *fill_length = string->length;
    return PY68_STATUS_OK;
}

static Py68Status py68_sm_pad(Py68Runtime *runtime, Py68String *self,
                              Py68I32 width, const char *fill,
                              Py68U32 fill_length, int mode,
                              Py68Value *result)
{
    Py68U32 target;
    Py68U32 pad;
    Py68U32 character_length;
    Py68U32 left;
    Py68U32 right;
    char *buffer;
    Py68U32 index;
    Py68String *out;
    Py68Status status;
    if (py68_string_codepoint_length(self, &character_length) != PY68_STATUS_OK) {
        py68_sm_error(runtime, PY68_ERROR_VALUE, "string contains invalid UTF-8");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    if (width <= (Py68I32)character_length) {
        status = py68_string_new_copy(runtime, self->data, self->length, &out);
        if (status != PY68_STATUS_OK) return status;
        *result = py68_value_from_object(&out->base);
        return PY68_STATUS_OK;
    }
    pad = (Py68U32)width - character_length;
    if (pad > ((Py68U32)~(Py68U32)0 - 1 - self->length) / fill_length) {
        py68_sm_error(runtime, PY68_ERROR_OVERFLOW, "padded string too large");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    target = self->length + pad * fill_length;
    if (mode == 0) {
        left = pad / 2 + (pad & (Py68U32)width & 1);
        right = pad - left;
    } else if (mode == 1) {
        left = 0;
        right = pad;
    } else {
        left = pad;
        right = 0;
    }
    buffer = (char *)py68_alloc(&runtime->allocator, PY68_MEM_TEMP, target + 1);
    if (buffer == NULL) return PY68_STATUS_MEMORY_ERROR;
    for (index = 0; index < left; ++index)
        memcpy(buffer + index * fill_length, fill, fill_length);
    if (self->length != 0)
        memcpy(buffer + left * fill_length, self->data, self->length);
    for (index = 0; index < right; ++index)
        memcpy(buffer + left * fill_length + self->length + index * fill_length,
               fill, fill_length);
    buffer[target] = '\0';
    status = py68_string_new_copy(runtime, buffer, target, &out);
    py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer, target + 1);
    if (status != PY68_STATUS_OK) return status;
    *result = py68_value_from_object(&out->base);
    return PY68_STATUS_OK;
}

static Py68Status py68_sm_align(Py68Runtime *runtime, Py68U16 argument_count,
                                Py68Value *arguments, int mode,
                                Py68Value *result)
{
    Py68String *self;
    Py68I32 width;
    const char *fill = " ";
    Py68U32 fill_length = 1;
    if (py68_sm_require_self(runtime, argument_count, arguments, 2, 3, &self) !=
        PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    if (arguments[1].type != PY68_VALUE_INT &&
        arguments[1].type != PY68_VALUE_BOOL) {
        py68_sm_error(runtime, PY68_ERROR_TYPE, "width must be int");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    width = arguments[1].as.integer;
    if (argument_count == 3) {
        if (py68_sm_get_fillchar(runtime, arguments[2], &fill, &fill_length) !=
            PY68_STATUS_OK)
            return PY68_STATUS_RUNTIME_ERROR;
    }
    return py68_sm_pad(runtime, self, width, fill, fill_length, mode, result);
}

Py68Status py68_attr_string_center(Py68Runtime *runtime, Py68U16 argument_count,
                                   Py68Value *arguments, Py68Value *result)
{
    return py68_sm_align(runtime, argument_count, arguments, 0, result);
}

Py68Status py68_attr_string_ljust(Py68Runtime *runtime, Py68U16 argument_count,
                                  Py68Value *arguments, Py68Value *result)
{
    return py68_sm_align(runtime, argument_count, arguments, 1, result);
}

Py68Status py68_attr_string_rjust(Py68Runtime *runtime, Py68U16 argument_count,
                                  Py68Value *arguments, Py68Value *result)
{
    return py68_sm_align(runtime, argument_count, arguments, 2, result);
}

Py68Status py68_attr_string_zfill(Py68Runtime *runtime, Py68U16 argument_count,
                                  Py68Value *arguments, Py68Value *result)
{
    Py68String *self;
    Py68I32 width;
    Py68U32 sign = 0;
    char *buffer;
    Py68U32 target;
    Py68U32 pad;
    Py68U32 character_length;
    Py68U32 index;
    Py68String *out;
    Py68Status status;
    if (py68_sm_require_self(runtime, argument_count, arguments, 2, 2, &self) !=
        PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    if (arguments[1].type != PY68_VALUE_INT &&
        arguments[1].type != PY68_VALUE_BOOL) {
        py68_sm_error(runtime, PY68_ERROR_TYPE, "width must be int");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    width = arguments[1].as.integer;
    if (py68_string_codepoint_length(self, &character_length) != PY68_STATUS_OK) {
        py68_sm_error(runtime, PY68_ERROR_VALUE, "string contains invalid UTF-8");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    if (width <= (Py68I32)character_length) {
        status = py68_string_new_copy(runtime, self->data, self->length, &out);
        if (status != PY68_STATUS_OK) return status;
        *result = py68_value_from_object(&out->base);
        return PY68_STATUS_OK;
    }
    if (self->length > 0 &&
        (self->data[0] == '+' || self->data[0] == '-'))
        sign = 1;
    pad = (Py68U32)width - character_length;
    if (pad > (Py68U32)~(Py68U32)0 - 1 - self->length) {
        py68_sm_error(runtime, PY68_ERROR_OVERFLOW, "padded string too large");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    target = self->length + pad;
    buffer = (char *)py68_alloc(&runtime->allocator, PY68_MEM_TEMP, target + 1);
    if (buffer == NULL) return PY68_STATUS_MEMORY_ERROR;
    if (sign) buffer[0] = self->data[0];
    for (index = 0; index < pad; ++index) buffer[sign + index] = '0';
    if (self->length > sign)
        memcpy(buffer + sign + pad, self->data + sign, self->length - sign);
    buffer[target] = '\0';
    status = py68_string_new_copy(runtime, buffer, target, &out);
    py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer, target + 1);
    if (status != PY68_STATUS_OK) return status;
    *result = py68_value_from_object(&out->base);
    return PY68_STATUS_OK;
}

Py68Status py68_attr_string_expandtabs(Py68Runtime *runtime,
                                       Py68U16 argument_count,
                                       Py68Value *arguments, Py68Value *result)
{
    Py68String *self;
    Py68I32 tabsize = 8;
    Py68U32 index;
    Py68U32 col;
    Py68U32 length;
    Py68U32 capacity;
    char *buffer = NULL;
    int pass;
    Py68String *out;
    Py68Status status;
    if (py68_sm_require_self(runtime, argument_count, arguments, 1, 2, &self) !=
        PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    if (argument_count == 2) {
        if (arguments[1].type != PY68_VALUE_INT &&
            arguments[1].type != PY68_VALUE_BOOL) {
            py68_sm_error(runtime, PY68_ERROR_TYPE, "tabsize must be int");
            return PY68_STATUS_RUNTIME_ERROR;
        }
        tabsize = arguments[1].as.integer;
    }
    if (tabsize < 0) tabsize = 0;
    if (!py68_sm_valid_text(runtime, self)) return PY68_STATUS_RUNTIME_ERROR;
    capacity = 0;
    for (pass = 0; pass < 2; ++pass) {
        col = 0;
        length = 0;
        for (index = 0; index < self->length; ++index) {
            unsigned char c = (unsigned char)self->data[index];
            if (c == '\t') {
                Py68U32 spaces;
                if (tabsize == 0) continue;
                spaces = (Py68U32)tabsize - (col % (Py68U32)tabsize);
                if (spaces > (Py68U32)~(Py68U32)0 - 1 - length) {
                    if (buffer != NULL)
                        py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer,
                                  capacity);
                    py68_sm_error(runtime, PY68_ERROR_OVERFLOW,
                                  "expanded string too large");
                    return PY68_STATUS_RUNTIME_ERROR;
                }
                if (buffer != NULL) memset(buffer + length, ' ', spaces);
                length += spaces;
                col += spaces;
            } else {
                if (length == (Py68U32)~(Py68U32)0 - 1) {
                    if (buffer != NULL)
                        py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer,
                                  capacity);
                    py68_sm_error(runtime, PY68_ERROR_OVERFLOW,
                                  "expanded string too large");
                    return PY68_STATUS_RUNTIME_ERROR;
                }
                if (buffer != NULL) buffer[length] = (char)c;
                ++length;
                if (c == '\n' || c == '\r')
                    col = 0;
                else if ((c & 0xc0) != 0x80)
                    ++col;
            }
        }
        if (pass == 0) {
            capacity = length + 1;
            buffer = (char *)py68_alloc(&runtime->allocator, PY68_MEM_TEMP,
                                        capacity);
            if (buffer == NULL) return PY68_STATUS_MEMORY_ERROR;
        }
    }
    status = py68_string_new_copy(runtime, buffer, length, &out);
    py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer, capacity);
    if (status != PY68_STATUS_OK) return status;
    *result = py68_value_from_object(&out->base);
    return PY68_STATUS_OK;
}

Py68Status py68_attr_string_translate(Py68Runtime *runtime,
                                      Py68U16 argument_count,
                                      Py68Value *arguments, Py68Value *result)
{
    Py68String *self;
    Py68Dict *table;
    Py68U32 index;
    Py68U32 capacity;
    Py68U32 length = 0;
    char *buffer;
    Py68String *out;
    Py68Status status;
    if (py68_sm_require_self(runtime, argument_count, arguments, 2, 2, &self) !=
        PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    if (arguments[1].type != PY68_VALUE_OBJECT || arguments[1].as.object == NULL ||
        arguments[1].as.object->type != PY68_OBJECT_DICT) {
        py68_sm_error(runtime, PY68_ERROR_TYPE, "translate table must be a dict");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    table = (Py68Dict *)arguments[1].as.object;
    capacity = self->length * 4 + 1;
    if (capacity < self->length + 1) capacity = self->length + 1;
    buffer = (char *)py68_alloc(&runtime->allocator, PY68_MEM_TEMP, capacity);
    if (buffer == NULL) return PY68_STATUS_MEMORY_ERROR;
    for (index = 0; index < self->length; ++index) {
        Py68Value mapped;
        unsigned char c = (unsigned char)self->data[index];
        status = py68_dict_get_copy(runtime, table, py68_value_int((Py68I32)c),
                                    &mapped);
        if (status == PY68_STATUS_OK) {
            if (mapped.type == PY68_VALUE_NONE) {
                /* delete */
            } else if (mapped.type == PY68_VALUE_INT ||
                       mapped.type == PY68_VALUE_BOOL) {
                if (mapped.as.integer < 0 || mapped.as.integer > 255) {
                    py68_value_release(runtime, mapped);
                    py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer,
                              capacity);
                    py68_sm_error(runtime, PY68_ERROR_VALUE,
                                  "translation code must be 0..255");
                    return PY68_STATUS_RUNTIME_ERROR;
                }
                if (length + 1 > capacity) {
                    py68_value_release(runtime, mapped);
                    py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer,
                              capacity);
                    return PY68_STATUS_MEMORY_ERROR;
                }
                buffer[length++] = (char)mapped.as.integer;
            } else if (mapped.type == PY68_VALUE_OBJECT &&
                       mapped.as.object != NULL &&
                       mapped.as.object->type == PY68_OBJECT_STRING) {
                Py68String *repl = (Py68String *)mapped.as.object;
                if (length + repl->length > capacity) {
                    char *grown;
                    Py68U32 new_cap = capacity * 2 + repl->length + 1;
                    grown = (char *)py68_realloc(&runtime->allocator,
                                                 PY68_MEM_TEMP, buffer, capacity,
                                                 new_cap);
                    if (grown == NULL) {
                        py68_value_release(runtime, mapped);
                        py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer,
                                  capacity);
                        return PY68_STATUS_MEMORY_ERROR;
                    }
                    buffer = grown;
                    capacity = new_cap;
                }
                if (repl->length != 0)
                    memcpy(buffer + length, repl->data, repl->length);
                length += repl->length;
            } else {
                py68_value_release(runtime, mapped);
                py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer, capacity);
                py68_sm_error(runtime, PY68_ERROR_TYPE,
                              "translation value must be int, str, or None");
                return PY68_STATUS_RUNTIME_ERROR;
            }
            py68_value_release(runtime, mapped);
        } else {
            if (length + 1 > capacity) {
                py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer, capacity);
                return PY68_STATUS_MEMORY_ERROR;
            }
            buffer[length++] = (char)c;
        }
    }
    status = py68_string_new_copy(runtime, buffer, length, &out);
    py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer, capacity);
    if (status != PY68_STATUS_OK) return status;
    *result = py68_value_from_object(&out->base);
    return PY68_STATUS_OK;
}

static Py68Status py68_sm_classifier(Py68Runtime *runtime,
                                     Py68U16 argument_count,
                                     Py68Value *arguments, Py68Value *result,
                                     int kind)
{
    Py68String *self;
    Py68U32 byte_offset = 0;
    Py68U32 codepoint_index = 0;
    Py68U32 codepoint;
    int cased = 0;
    int previous_cased = 0;
    int ok = 1;
    if (py68_sm_require_self(runtime, argument_count, arguments, 1, 1, &self) !=
        PY68_STATUS_OK)
        return PY68_STATUS_RUNTIME_ERROR;
    if (kind == 2 || kind == 9) {
        /* isascii / isprintable: empty is True */
        if (self->length == 0) {
            *result = py68_value_bool(1);
            return PY68_STATUS_OK;
        }
    } else if (self->length == 0) {
        *result = py68_value_bool(0);
        return PY68_STATUS_OK;
    }
    if (kind != 2 && !py68_sm_valid_text(runtime, self))
        return PY68_STATUS_RUNTIME_ERROR;
    if (kind == 2) {
        Py68U32 index;
        for (index = 0; index < self->length; ++index) {
            if ((Py68U8)self->data[index] >= 128) {
                *result = py68_value_bool(0);
                return PY68_STATUS_OK;
            }
        }
        *result = py68_value_bool(1);
        return PY68_STATUS_OK;
    }
    while (byte_offset < self->length) {
        Py68U16 properties;
        if (py68_string_next_codepoint(self, &byte_offset, &codepoint) !=
            PY68_STATUS_OK)
            return PY68_STATUS_RUNTIME_ERROR;
        properties = py68_sm_unicode_properties(codepoint);
        if (kind == 0) {
            if ((properties & (PY68_UNICODE_ALPHA | PY68_UNICODE_DECIMAL |
                               PY68_UNICODE_DIGIT | PY68_UNICODE_NUMERIC)) == 0)
                ok = 0;
        } else if (kind == 1) {
            if ((properties & PY68_UNICODE_ALPHA) == 0) ok = 0;
        } else if (kind == 3) {
            if ((properties & PY68_UNICODE_DECIMAL) == 0) ok = 0;
        } else if (kind == 4) {
            if ((properties & PY68_UNICODE_DIGIT) == 0) ok = 0;
        } else if (kind == 7) {
            if ((properties & PY68_UNICODE_NUMERIC) == 0) ok = 0;
        } else if (kind == 5) {
            if (codepoint_index == 0) {
                if ((properties & PY68_UNICODE_ID_START) == 0) ok = 0;
            } else if ((properties & PY68_UNICODE_ID_CONTINUE) == 0) {
                ok = 0;
            }
        } else if (kind == 6) {
            if ((properties & PY68_UNICODE_CASED) != 0) {
                cased = 1;
                if ((properties & PY68_UNICODE_LOWER) == 0) ok = 0;
            }
        } else if (kind == 8) {
            if ((properties & PY68_UNICODE_CASED) != 0) {
                cased = 1;
                if ((properties & PY68_UNICODE_UPPER) == 0) ok = 0;
            }
        } else if (kind == 9) {
            if ((properties & PY68_UNICODE_PRINTABLE) == 0) ok = 0;
        } else if (kind == 10) {
            if ((properties & PY68_UNICODE_SPACE) == 0) ok = 0;
        } else if (kind == 11) {
            if ((properties & PY68_UNICODE_CASED) != 0) {
                if (previous_cased) {
                    if ((properties & PY68_UNICODE_LOWER) == 0) ok = 0;
                } else if ((properties & (PY68_UNICODE_UPPER |
                                          PY68_UNICODE_TITLE)) == 0) {
                    ok = 0;
                }
                cased = 1;
                previous_cased = 1;
            } else {
                previous_cased = 0;
            }
        }
        ++codepoint_index;
        if (!ok) break;
    }
    if (kind == 6 || kind == 8 || kind == 11) {
        *result = py68_value_bool(ok && cased);
    } else {
        *result = py68_value_bool(ok);
    }
    return PY68_STATUS_OK;
}

Py68Status py68_attr_string_isalnum(Py68Runtime *runtime,
                                    Py68U16 argument_count,
                                    Py68Value *arguments, Py68Value *result)
{
    return py68_sm_classifier(runtime, argument_count, arguments, result, 0);
}
Py68Status py68_attr_string_isalpha(Py68Runtime *runtime,
                                    Py68U16 argument_count,
                                    Py68Value *arguments, Py68Value *result)
{
    return py68_sm_classifier(runtime, argument_count, arguments, result, 1);
}
Py68Status py68_attr_string_isascii(Py68Runtime *runtime,
                                    Py68U16 argument_count,
                                    Py68Value *arguments, Py68Value *result)
{
    return py68_sm_classifier(runtime, argument_count, arguments, result, 2);
}
Py68Status py68_attr_string_isdecimal(Py68Runtime *runtime,
                                      Py68U16 argument_count,
                                      Py68Value *arguments, Py68Value *result)
{
    return py68_sm_classifier(runtime, argument_count, arguments, result, 3);
}
Py68Status py68_attr_string_isdigit(Py68Runtime *runtime,
                                    Py68U16 argument_count,
                                    Py68Value *arguments, Py68Value *result)
{
    return py68_sm_classifier(runtime, argument_count, arguments, result, 4);
}
Py68Status py68_attr_string_isidentifier(Py68Runtime *runtime,
                                         Py68U16 argument_count,
                                         Py68Value *arguments,
                                         Py68Value *result)
{
    return py68_sm_classifier(runtime, argument_count, arguments, result, 5);
}
Py68Status py68_attr_string_islower(Py68Runtime *runtime,
                                    Py68U16 argument_count,
                                    Py68Value *arguments, Py68Value *result)
{
    return py68_sm_classifier(runtime, argument_count, arguments, result, 6);
}
Py68Status py68_attr_string_isnumeric(Py68Runtime *runtime,
                                      Py68U16 argument_count,
                                      Py68Value *arguments, Py68Value *result)
{
    return py68_sm_classifier(runtime, argument_count, arguments, result, 7);
}
Py68Status py68_attr_string_isprintable(Py68Runtime *runtime,
                                        Py68U16 argument_count,
                                        Py68Value *arguments,
                                        Py68Value *result)
{
    return py68_sm_classifier(runtime, argument_count, arguments, result, 9);
}
Py68Status py68_attr_string_isspace(Py68Runtime *runtime,
                                    Py68U16 argument_count,
                                    Py68Value *arguments, Py68Value *result)
{
    return py68_sm_classifier(runtime, argument_count, arguments, result, 10);
}
Py68Status py68_attr_string_istitle(Py68Runtime *runtime,
                                    Py68U16 argument_count,
                                    Py68Value *arguments, Py68Value *result)
{
    return py68_sm_classifier(runtime, argument_count, arguments, result, 11);
}
Py68Status py68_attr_string_isupper(Py68Runtime *runtime,
                                    Py68U16 argument_count,
                                    Py68Value *arguments, Py68Value *result)
{
    return py68_sm_classifier(runtime, argument_count, arguments, result, 8);
}

static void py68_sm_append_escape(char *buffer, Py68U32 *length,
                                  unsigned char c, int escape_high)
{
    const char *hex = "0123456789abcdef";
    if (c == '\\') {
        buffer[(*length)++] = '\\';
        buffer[(*length)++] = '\\';
    } else if (c == '\'') {
        buffer[(*length)++] = '\\';
        buffer[(*length)++] = '\'';
    } else if (c == '\n') {
        buffer[(*length)++] = '\\';
        buffer[(*length)++] = 'n';
    } else if (c == '\t') {
        buffer[(*length)++] = '\\';
        buffer[(*length)++] = 't';
    } else if (c == '\r') {
        buffer[(*length)++] = '\\';
        buffer[(*length)++] = 'r';
    } else if (c < 0x20 || c == 0x7f || (escape_high && c >= 0x80)) {
        buffer[(*length)++] = '\\';
        buffer[(*length)++] = 'x';
        buffer[(*length)++] = hex[(c >> 4) & 0xf];
        buffer[(*length)++] = hex[c & 0xf];
    } else {
        buffer[(*length)++] = (char)c;
    }
}

Py68Status py68_string_repr_escape(Py68Runtime *runtime, Py68String *string,
                                   int escape_high, Py68String **result)
{
    Py68U32 capacity = string->length * 4 + 3;
    char *buffer;
    Py68U32 length = 0;
    Py68U32 index;
    Py68Status status;
    buffer = (char *)py68_alloc(&runtime->allocator, PY68_MEM_TEMP, capacity);
    if (buffer == NULL) return PY68_STATUS_MEMORY_ERROR;
    buffer[length++] = '\'';
    for (index = 0; index < string->length; ++index)
        py68_sm_append_escape(buffer, &length, (unsigned char)string->data[index],
                              escape_high);
    buffer[length++] = '\'';
    status = py68_string_new_copy(runtime, buffer, length, result);
    py68_free(&runtime->allocator, PY68_MEM_TEMP, buffer, capacity);
    return status;
}

Py68Status py68_builtin_maketrans(Py68Runtime *runtime, Py68U16 argument_count,
                                  Py68Value *arguments, Py68Value *result)
{
    Py68Dict *dict;
    Py68Status status;
    if (argument_count < 1 || argument_count > 3) {
        py68_sm_error(runtime, PY68_ERROR_TYPE, "maketrans expects 1 to 3 arguments");
        return PY68_STATUS_RUNTIME_ERROR;
    }
    status = py68_dict_new(runtime, &dict);
    if (status != PY68_STATUS_OK) return status;
    if (argument_count == 1) {
        if (arguments[0].type != PY68_VALUE_OBJECT ||
            arguments[0].as.object == NULL ||
            arguments[0].as.object->type != PY68_OBJECT_DICT) {
            py68_object_release(runtime, &dict->base);
            py68_sm_error(runtime, PY68_ERROR_TYPE,
                          "maketrans single argument must be a dict");
            return PY68_STATUS_RUNTIME_ERROR;
        }
        {
            Py68Dict *source = (Py68Dict *)arguments[0].as.object;
            Py68U32 index;
            for (index = 0; index < source->capacity; ++index) {
                if (source->entries[index].used != 1) continue;
                status = py68_dict_set_copy(runtime, dict,
                                            source->entries[index].key,
                                            source->entries[index].value);
                if (status != PY68_STATUS_OK) {
                    py68_object_release(runtime, &dict->base);
                    return status;
                }
            }
        }
    } else {
        Py68String *from;
        Py68String *to;
        Py68U32 index;
        if (!py68_sm_require_string(runtime, arguments[0], &from,
                                    "maketrans x must be a string") ||
            !py68_sm_require_string(runtime, arguments[1], &to,
                                    "maketrans y must be a string")) {
            py68_object_release(runtime, &dict->base);
            return PY68_STATUS_RUNTIME_ERROR;
        }
        if (from->length != to->length) {
            py68_object_release(runtime, &dict->base);
            py68_sm_error(runtime, PY68_ERROR_VALUE,
                          "maketrans x and y must be same length");
            return PY68_STATUS_RUNTIME_ERROR;
        }
        for (index = 0; index < from->length; ++index) {
            status = py68_dict_set_copy(
                runtime, dict,
                py68_value_int((Py68I32)(unsigned char)from->data[index]),
                py68_value_int((Py68I32)(unsigned char)to->data[index]));
            if (status != PY68_STATUS_OK) {
                py68_object_release(runtime, &dict->base);
                return status;
            }
        }
        if (argument_count == 3) {
            Py68String *delchars;
            if (!py68_sm_require_string(runtime, arguments[2], &delchars,
                                        "maketrans z must be a string")) {
                py68_object_release(runtime, &dict->base);
                return PY68_STATUS_RUNTIME_ERROR;
            }
            for (index = 0; index < delchars->length; ++index) {
                status = py68_dict_set_copy(
                    runtime, dict,
                    py68_value_int(
                        (Py68I32)(unsigned char)delchars->data[index]),
                    py68_value_none());
                if (status != PY68_STATUS_OK) {
                    py68_object_release(runtime, &dict->base);
                    return status;
                }
            }
        }
    }
    *result = py68_value_from_object(&dict->base);
    return PY68_STATUS_OK;
}
