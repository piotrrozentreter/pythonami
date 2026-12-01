/* 2026 by Piotr Rozentreter (Rozsoft) */

#include "py68k_unicode.h"

#include <stddef.h>
#include <string.h>

#if defined(PY68K_UNICODE)
#include "unicode_data.h"

static Py68U16 py68_unicode_properties(Py68U32 codepoint)
{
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
}

int py68_unicode_is_identifier_start(Py68U32 codepoint)
{
    return (py68_unicode_properties(codepoint) &
            PY68_UNICODE_ID_START) != 0;
}

int py68_unicode_is_identifier_continue(Py68U32 codepoint)
{
    return (py68_unicode_properties(codepoint) &
            PY68_UNICODE_ID_CONTINUE) != 0;
}

int py68_unicode_is_whitespace(Py68U32 codepoint)
{
    return (py68_unicode_properties(codepoint) & PY68_UNICODE_SPACE) != 0;
}

static const Py68UnicodeMapping *py68_unicode_nfkd_mapping(Py68U32 codepoint)
{
    Py68U32 low = 0;
    Py68U32 high = (Py68U32)PY68_UNICODE_NFKD_MAPPING_COUNT;

    while (low < high) {
        Py68U32 middle = low + (high - low) / 2;
        const Py68UnicodeMapping *mapping =
            &py68_unicode_nfkd_mappings[middle];
        if (codepoint < mapping->codepoint)
            high = middle;
        else if (codepoint > mapping->codepoint)
            low = middle + 1;
        else
            return mapping;
    }
    return NULL;
}

static Py68U8 py68_unicode_combining_class(Py68U32 codepoint)
{
    Py68U32 low = 0;
    Py68U32 high = (Py68U32)PY68_UNICODE_COMBINING_CLASS_COUNT;

    while (low < high) {
        Py68U32 middle = low + (high - low) / 2;
        const Py68UnicodeCombiningClass *entry =
            &py68_unicode_combining_classes[middle];
        if (codepoint < entry->codepoint)
            high = middle;
        else if (codepoint > entry->codepoint)
            low = middle + 1;
        else
            return entry->value;
    }
    return 0;
}

static Py68U32 py68_unicode_compose_hangul(Py68U32 first, Py68U32 second)
{
    const Py68U32 s_base = 0xac00UL;
    const Py68U32 l_base = 0x1100UL;
    const Py68U32 v_base = 0x1161UL;
    const Py68U32 t_base = 0x11a7UL;
    const Py68U32 l_count = 19UL;
    const Py68U32 v_count = 21UL;
    const Py68U32 t_count = 28UL;
    const Py68U32 n_count = 588UL;
    const Py68U32 s_count = 11172UL;
    Py68U32 l_index;
    Py68U32 v_index;
    Py68U32 s_index;
    Py68U32 t_index;

    if (first >= l_base && first < l_base + l_count &&
        second >= v_base && second < v_base + v_count) {
        l_index = first - l_base;
        v_index = second - v_base;
        return s_base + (l_index * n_count) + (v_index * t_count);
    }
    if (first >= s_base && first < s_base + s_count) {
        s_index = first - s_base;
        if (s_index % t_count == 0 &&
            second > t_base && second < t_base + t_count) {
            t_index = second - t_base;
            return first + t_index;
        }
    }
    return 0;
}

static Py68U32 py68_unicode_compose_pair(Py68U32 first, Py68U32 second)
{
    Py68U32 low = 0;
    Py68U32 high = (Py68U32)PY68_UNICODE_COMPOSITION_COUNT;

    while (low < high) {
        Py68U32 middle = low + (high - low) / 2;
        const Py68UnicodeComposition *entry =
            &py68_unicode_compositions[middle];
        if (first < entry->first ||
            (first == entry->first && second < entry->second))
            high = middle;
        else if (first > entry->first ||
                 (first == entry->first && second > entry->second))
            low = middle + 1;
        else
            return entry->composite;
    }
    return py68_unicode_compose_hangul(first, second);
}

static int py68_unicode_decode_utf8(const Py68U8 *input, Py68U32 length,
                                    Py68U32 offset, Py68U32 *codepoint,
                                    Py68U32 *width)
{
    Py68U8 first;
    Py68U8 second;
    Py68U8 third;
    Py68U8 fourth;

    if (offset >= length) return 0;
    first = input[offset];
    if (first < 0x80) {
        *codepoint = first;
        *width = 1;
        return 1;
    }
    if (first >= 0xc2 && first <= 0xdf && length - offset >= 2) {
        second = input[offset + 1];
        if (second < 0x80 || second > 0xbf) return 0;
        *codepoint = ((Py68U32)(first & 0x1f) << 6) |
                     (Py68U32)(second & 0x3f);
        *width = 2;
        return 1;
    }
    if (first >= 0xe0 && first <= 0xef && length - offset >= 3) {
        second = input[offset + 1];
        third = input[offset + 2];
        if (third < 0x80 || third > 0xbf ||
            (first == 0xe0 && (second < 0xa0 || second > 0xbf)) ||
            (first == 0xed && (second < 0x80 || second > 0x9f)) ||
            (first != 0xe0 && first != 0xed &&
             (second < 0x80 || second > 0xbf)))
            return 0;
        *codepoint = ((Py68U32)(first & 0x0f) << 12) |
                     ((Py68U32)(second & 0x3f) << 6) |
                     (Py68U32)(third & 0x3f);
        *width = 3;
        return 1;
    }
    if (first >= 0xf0 && first <= 0xf4 && length - offset >= 4) {
        second = input[offset + 1];
        third = input[offset + 2];
        fourth = input[offset + 3];
        if (third < 0x80 || third > 0xbf ||
            fourth < 0x80 || fourth > 0xbf ||
            (first == 0xf0 && (second < 0x90 || second > 0xbf)) ||
            (first == 0xf4 && (second < 0x80 || second > 0x8f)) ||
            (first != 0xf0 && first != 0xf4 &&
             (second < 0x80 || second > 0xbf)))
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

static Py68Status py68_unicode_grow_codepoints(Py68Allocator *allocator,
                                               Py68U32 **items,
                                               Py68U32 *capacity,
                                               Py68U32 needed)
{
    Py68U32 next_capacity;
    Py68U32 old_size;
    Py68U32 new_size;
    Py68U32 *replacement;

    if (needed <= *capacity) return PY68_STATUS_OK;
    next_capacity = *capacity == 0 ? 16 : *capacity;
    while (next_capacity < needed) {
        if (next_capacity > (Py68U32)~(Py68U32)0 / 2)
            return PY68_STATUS_MEMORY_ERROR;
        next_capacity *= 2;
    }
    if (next_capacity > (Py68U32)~(Py68U32)0 /
                        (Py68U32)sizeof(Py68U32))
        return PY68_STATUS_MEMORY_ERROR;
    old_size = *capacity * (Py68U32)sizeof(Py68U32);
    new_size = next_capacity * (Py68U32)sizeof(Py68U32);
    replacement = (Py68U32 *)py68_realloc(
        allocator, PY68_MEM_TEMP, *items, old_size, new_size);
    if (replacement == NULL) return PY68_STATUS_MEMORY_ERROR;
    *items = replacement;
    *capacity = next_capacity;
    return PY68_STATUS_OK;
}

static Py68Status py68_unicode_append_ordered(Py68Allocator *allocator,
                                              Py68U32 **items,
                                              Py68U32 *count,
                                              Py68U32 *capacity,
                                              Py68U32 codepoint)
{
    Py68Status status;
    Py68U8 combining;
    Py68U32 position;

    if (*count == (Py68U32)~(Py68U32)0)
        return PY68_STATUS_MEMORY_ERROR;
    status = py68_unicode_grow_codepoints(allocator, items, capacity,
                                          *count + 1);
    if (status != PY68_STATUS_OK) return status;
    combining = py68_unicode_combining_class(codepoint);
    position = *count;
    if (combining != 0) {
        while (position > 0) {
            Py68U8 previous =
                py68_unicode_combining_class((*items)[position - 1]);
            if (previous == 0 || previous <= combining) break;
            (*items)[position] = (*items)[position - 1];
            --position;
        }
    }
    (*items)[position] = codepoint;
    ++*count;
    return PY68_STATUS_OK;
}

static Py68U32 py68_unicode_utf8_width(Py68U32 codepoint)
{
    if (codepoint <= 0x7f) return 1;
    if (codepoint <= 0x7ff) return 2;
    if (codepoint <= 0xffff) return 3;
    return 4;
}

static Py68U32 py68_unicode_encode_utf8(Py68U32 codepoint, Py68U8 *output)
{
    if (codepoint <= 0x7f) {
        output[0] = (Py68U8)codepoint;
        return 1;
    }
    if (codepoint <= 0x7ff) {
        output[0] = (Py68U8)(0xc0 | (codepoint >> 6));
        output[1] = (Py68U8)(0x80 | (codepoint & 0x3f));
        return 2;
    }
    if (codepoint <= 0xffff) {
        output[0] = (Py68U8)(0xe0 | (codepoint >> 12));
        output[1] = (Py68U8)(0x80 | ((codepoint >> 6) & 0x3f));
        output[2] = (Py68U8)(0x80 | (codepoint & 0x3f));
        return 3;
    }
    output[0] = (Py68U8)(0xf0 | (codepoint >> 18));
    output[1] = (Py68U8)(0x80 | ((codepoint >> 12) & 0x3f));
    output[2] = (Py68U8)(0x80 | ((codepoint >> 6) & 0x3f));
    output[3] = (Py68U8)(0x80 | (codepoint & 0x3f));
    return 4;
}

Py68Status py68_unicode_nfkc_normalize(Py68Allocator *allocator,
                                       const Py68U8 *input,
                                       Py68U32 input_length,
                                       Py68U8 **output,
                                       Py68U32 *output_length)
{
    Py68U32 *codepoints = NULL;
    Py68U32 count = 0;
    Py68U32 capacity = 0;
    Py68U32 input_offset = 0;
    Py68U32 read_index;
    Py68U32 write_index;
    Py68U32 starter_position = 0;
    Py68U32 output_bytes = 0;
    Py68U32 byte_offset;
    Py68U8 last_combining = 0;
    int starter_available = 0;
    Py68U8 *result = NULL;
    Py68Status status = PY68_STATUS_OK;

    if (allocator == NULL || output == NULL || output_length == NULL ||
        (input == NULL && input_length != 0))
        return PY68_STATUS_INTERNAL_ERROR;
    *output = NULL;
    *output_length = 0;

    while (input_offset < input_length) {
        Py68U32 codepoint;
        Py68U32 width;
        const Py68UnicodeMapping *mapping;
        Py68U32 item;
        if (!py68_unicode_decode_utf8(input, input_length, input_offset,
                                      &codepoint, &width)) {
            status = PY68_STATUS_SOURCE_ERROR;
            goto cleanup;
        }
        mapping = py68_unicode_nfkd_mapping(codepoint);
        if (mapping == NULL) {
            status = py68_unicode_append_ordered(
                allocator, &codepoints, &count, &capacity, codepoint);
            if (status != PY68_STATUS_OK) goto cleanup;
        } else {
            for (item = 0; item < mapping->length; ++item) {
                status = py68_unicode_append_ordered(
                    allocator, &codepoints, &count, &capacity,
                    py68_unicode_nfkd_values[mapping->offset + item]);
                if (status != PY68_STATUS_OK) goto cleanup;
            }
        }
        input_offset += width;
    }

    write_index = 0;
    last_combining = 0;
    for (read_index = 0; read_index < count; ++read_index) {
        Py68U32 codepoint = codepoints[read_index];
        Py68U8 combining = py68_unicode_combining_class(codepoint);
        Py68U32 composite = 0;
        if (starter_available &&
            (last_combining < combining || last_combining == 0))
            composite = py68_unicode_compose_pair(
                codepoints[starter_position], codepoint);
        if (composite != 0) {
            codepoints[starter_position] = composite;
        } else {
            if (combining == 0) {
                starter_position = write_index;
                starter_available = 1;
            }
            codepoints[write_index++] = codepoint;
            last_combining = combining;
        }
    }
    count = write_index;

    for (read_index = 0; read_index < count; ++read_index) {
        Py68U32 width = py68_unicode_utf8_width(codepoints[read_index]);
        if (output_bytes > (Py68U32)~(Py68U32)0 - width - 1) {
            status = PY68_STATUS_MEMORY_ERROR;
            goto cleanup;
        }
        output_bytes += width;
    }
    result = (Py68U8 *)py68_alloc(allocator, PY68_MEM_TEMP, output_bytes + 1);
    if (result == NULL) {
        status = PY68_STATUS_MEMORY_ERROR;
        goto cleanup;
    }
    byte_offset = 0;
    for (read_index = 0; read_index < count; ++read_index)
        byte_offset += py68_unicode_encode_utf8(codepoints[read_index],
                                                result + byte_offset);
    result[byte_offset] = 0;
    *output = result;
    *output_length = byte_offset;
    result = NULL;

cleanup:
    if (result != NULL)
        py68_free(allocator, PY68_MEM_TEMP, result, output_bytes + 1);
    py68_free(allocator, PY68_MEM_TEMP, codepoints,
              capacity * (Py68U32)sizeof(Py68U32));
    return status;
}

#else /* !PY68K_UNICODE */

int py68_unicode_is_identifier_start(Py68U32 codepoint)
{
    return (codepoint >= (Py68U32)'A' && codepoint <= (Py68U32)'Z') ||
           (codepoint >= (Py68U32)'a' && codepoint <= (Py68U32)'z') ||
           codepoint == (Py68U32)'_';
}

int py68_unicode_is_identifier_continue(Py68U32 codepoint)
{
    return py68_unicode_is_identifier_start(codepoint) ||
           (codepoint >= (Py68U32)'0' && codepoint <= (Py68U32)'9');
}

int py68_unicode_is_whitespace(Py68U32 codepoint)
{
    return codepoint == (Py68U32)' ' || codepoint == (Py68U32)'\t' ||
           codepoint == (Py68U32)'\n' || codepoint == (Py68U32)'\r' ||
           codepoint == (Py68U32)'\f' || codepoint == (Py68U32)'\v';
}

Py68Status py68_unicode_nfkc_normalize(Py68Allocator *allocator,
                                       const Py68U8 *input,
                                       Py68U32 input_length,
                                       Py68U8 **output,
                                       Py68U32 *output_length)
{
    Py68U8 *result;

    if (allocator == NULL || output == NULL || output_length == NULL ||
        (input == NULL && input_length != 0))
        return PY68_STATUS_INTERNAL_ERROR;
    *output = NULL;
    *output_length = 0;
    result = (Py68U8 *)py68_alloc(allocator, PY68_MEM_TEMP, input_length + 1);
    if (result == NULL) return PY68_STATUS_MEMORY_ERROR;
    if (input_length != 0) memcpy(result, input, input_length);
    result[input_length] = 0;
    *output = result;
    *output_length = input_length;
    return PY68_STATUS_OK;
}

#endif /* PY68K_UNICODE */
