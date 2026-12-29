#pragma once

#include "carma_std.h"

#include "carma_error.h"
#include "carma_make.h"
#include "carma_auto.h"
#include "carma_type_of.h"

////////////////////////////////////////////////////////////////////////////////
// UTILITIES

#define IS_EMPTY(range) ((range).count == 0)

#define BEGIN_POINTER(range) ((range).data)
#define END_POINTER(range) ((range).data + (range).count)

#define FIRST_ITEM(range) CHECK_INTERNAL_VALUE((range).data[0], !IS_EMPTY(range))
#define LAST_ITEM(range) CHECK_INTERNAL_VALUE((range).data[0 + (range).count - 1], !IS_EMPTY(range))

#define STARTS_WITH_ITEM(range, item) (!IS_EMPTY(range) && FIRST_ITEM(range) == (item))
#define ENDS_WITH_ITEM(range, item) (!IS_EMPTY(range) && LAST_ITEM(range) == (item))

#define REMAINING_CAPACITY(darray) ((darray).capacity - (darray).count)

#define ITEM_SIZE(range) sizeof(*(range).data)

#define SWAP(a, b) do { \
    CARMA_AUTO carma_swap_temp_ = (a); \
    (a) = (b); \
    (b) = carma_swap_temp_; \
} while (0)

////////////////////////////////////////////////////////////////////////////////
// MEMBER TYPES

#define POINTER_TYPE(range) CARMA_TYPE_OF((range).data)
#define VALUE_TYPE(range) CARMA_TYPE_OF(*(range).data)
#define INDEX_TYPE(range) CARMA_TYPE_OF((range).count)

////////////////////////////////////////////////////////////////////////////////
// ALLOCATE MEMORY
//
// malloc, calloc and realloc only guarantee the alignment of max_align_t
// (16 bytes on x86-64). Items that need more, such as SIMD vector types,
// are allocated with aligned_alloc instead. Both kinds are released with
// free. The alignment is a compile-time constant, so for ordinary items
// the compiler removes the aligned branch and they keep realloc's speed.

#ifdef __cplusplus
    #define CARMA_ALIGN_OF(type) alignof(type)
#else
    #define CARMA_ALIGN_OF(type) _Alignof(type)
#endif

#define CARMA_ITEM_ALIGNMENT(buffer) CARMA_ALIGN_OF(CARMA_TYPE_OF(*(buffer)))

static inline bool carma_is_over_aligned(size_t alignment) {
    return alignment > CARMA_ALIGN_OF(max_align_t);
}

static inline void* carma_aligned_malloc(size_t alignment, size_t byte_count) {
    void* buffer = NULL;
    if (!carma_is_over_aligned(alignment)) {
        buffer = malloc(byte_count);
    } else {
#ifdef _WIN32
        // The Windows C runtime has no aligned_alloc, and its
        // _aligned_malloc cannot be released with free.
        CARMA_ABORT_FAILURE("Over-aligned items are not supported on Windows\n");
#else
        // aligned_alloc needs a positive multiple of the alignment.
        size_t padded_count = (byte_count + alignment - 1) / alignment * alignment;
        buffer = aligned_alloc(alignment, padded_count == 0 ? alignment : padded_count);
#endif
    }
    // malloc(0) may return NULL, and that is not a failure.
    CHECK_INTERNAL(buffer || byte_count == 0, "malloc failed");
    return buffer;
}

static inline void* carma_aligned_calloc(size_t alignment, size_t count, size_t item_size) {
    if (!carma_is_over_aligned(alignment)) {
        void* buffer = calloc(count, item_size);
        CHECK_INTERNAL(buffer || count == 0 || item_size == 0, "calloc failed");
        return buffer;
    }
    CHECK_INTERNAL(item_size == 0 || count <= SIZE_MAX / item_size, "calloc failed");
    void* buffer = carma_aligned_malloc(alignment, count * item_size);
    memset(buffer, 0, count * item_size);
    return buffer;
}

// Like realloc, but also takes the number of bytes in use: aligned_alloc
// cannot grow a buffer in place, so those bytes are copied to a new one.
static inline void* carma_aligned_realloc(
    void* buffer, size_t alignment, size_t used_byte_count, size_t new_byte_count
) {
    // realloc(buffer, 0) may free buffer and return NULL, or not, and is
    // undefined in C23, so shrinking to nothing is done explicitly.
    if (new_byte_count == 0) {
        free(buffer);
        return NULL;
    }
    if (!carma_is_over_aligned(alignment)) {
        void* result = realloc(buffer, new_byte_count);
        CHECK_INTERNAL(result, "realloc failed");
        return result;
    }
    void* result = carma_aligned_malloc(alignment, new_byte_count);
    size_t copy_count = used_byte_count < new_byte_count ? used_byte_count : new_byte_count;
    if (buffer && copy_count > 0) {
        memcpy(result, buffer, copy_count);
    }
    free(buffer);
    return result;
}

// Resize buffer to new_capacity items, keeping its first count items.
#define CARMA_REALLOC(buffer, count, new_capacity) do { \
    buffer = (CARMA_TYPE_OF(buffer))carma_aligned_realloc( \
        (buffer), \
        CARMA_ITEM_ALIGNMENT(buffer), \
        (count) * sizeof(CARMA_TYPE_OF(*(buffer))), \
        (new_capacity) * sizeof(CARMA_TYPE_OF(*(buffer))) \
    ); \
} while (0)

#define CARMA_MALLOC(buffer, capacity) do { \
    buffer = (CARMA_TYPE_OF(buffer))carma_aligned_malloc( \
        CARMA_ITEM_ALIGNMENT(buffer), \
        (capacity) * sizeof(CARMA_TYPE_OF(*(buffer))) \
    ); \
} while (0)

#define CARMA_CALLOC(buffer, capacity) do { \
    buffer = (CARMA_TYPE_OF(buffer))carma_aligned_calloc( \
        CARMA_ITEM_ALIGNMENT(buffer), \
        (capacity), \
        sizeof(CARMA_TYPE_OF(*(buffer))) \
    ); \
} while (0)

#define INIT_RANGE(range, mycount) do { \
    CARMA_CALLOC((range).data, (mycount)); \
    (range).count = (mycount); \
} while (0)

#define INIT_DARRAY(darray, mycount, mycapacity) do { \
    CARMA_CALLOC((darray).data, (mycapacity)); \
    (darray).count = (mycount); \
    (darray).capacity = (mycapacity); \
} while (0)

#define INIT_2D_ARRAY(array, mywidth, myheight) do { \
    CARMA_CALLOC((array).data, (mywidth) * (myheight)); \
    (array).width = (mywidth); \
    (array).height = (myheight); \
    (array).count = (mywidth) * (myheight); \
} while (0)

#define INIT_3D_ARRAY(array, mywidth, myheight, mydepth) do { \
    CARMA_CALLOC((array).data, (mywidth) * (myheight) * (mydepth)); \
    (array).width = (mywidth); \
    (array).height = (myheight); \
    (array).depth = (mydepth); \
    (array).count = (mywidth) * (myheight) * (mydepth); \
} while (0)

////////////////////////////////////////////////////////////////////////////////
// ALLOCATE FROM ITEMS AS VARGS

#ifdef __cplusplus
    #define MAKE_RANGE(range_type, ...) ([&]() { \
        using T = VALUE_TYPE(MAKE(range_type)); \
        T carray[] = {__VA_ARGS__}; \
        CARMA_AUTO item_size = sizeof(carray[0]); \
        CARMA_AUTO byte_count = sizeof(carray); \
        CARMA_AUTO count = byte_count / item_size; \
        CARMA_AUTO data = (T*)carma_aligned_malloc(CARMA_ALIGN_OF(T), byte_count); \
        memcpy(data, carray, byte_count); \
        return MAKE(range_type, .data=data, .count=count); \
    }())

    #define MAKE_DARRAY(darray_type, ...) ([&]() { \
        using T = VALUE_TYPE(MAKE(darray_type)); \
        T carray[] = {__VA_ARGS__}; \
        CARMA_AUTO item_size = sizeof(carray[0]); \
        CARMA_AUTO byte_count = sizeof(carray); \
        CARMA_AUTO count = byte_count / item_size; \
        CARMA_AUTO data = (T*)carma_aligned_malloc(CARMA_ALIGN_OF(T), byte_count); \
        memcpy(data, carray, byte_count); \
        return MAKE(darray_type, .data=data, .count=count, .capacity=count); \
    }())
#else
    #define CARMA_MAKE_ARRAY_LITERAL(range_type, ...) \
        ((VALUE_TYPE(MAKE(range_type))[]){ __VA_ARGS__ })
    #define CARMA_COUNT_HOMOGENEOUS_VARGS_BYTES(range_type, ...) sizeof(CARMA_MAKE_ARRAY_LITERAL(range_type, __VA_ARGS__))
    #define CARMA_COUNT_HOMOGENEOUS_VARGS(range_type, ...) CARMA_COUNT_HOMOGENEOUS_VARGS_BYTES(range_type, __VA_ARGS__) / ITEM_SIZE(MAKE(range_type))

    #define CARMA_COPY_HOMOGENEOUS_VARGS(range_type, ...) (POINTER_TYPE(MAKE(range_type)))memcpy(\
        carma_aligned_malloc(\
            CARMA_ALIGN_OF(VALUE_TYPE(MAKE(range_type))),\
            CARMA_COUNT_HOMOGENEOUS_VARGS_BYTES(range_type, __VA_ARGS__)\
        ),\
        CARMA_MAKE_ARRAY_LITERAL(range_type, __VA_ARGS__),\
        CARMA_COUNT_HOMOGENEOUS_VARGS_BYTES(range_type, __VA_ARGS__)\
    )

    #define MAKE_RANGE(range_type, ...) MAKE(range_type,\
        .data=CARMA_COPY_HOMOGENEOUS_VARGS(range_type, __VA_ARGS__),\
        .count=CARMA_COUNT_HOMOGENEOUS_VARGS(range_type, __VA_ARGS__)\
    )

    #define MAKE_DARRAY(darray_type, ...) MAKE(darray_type,\
        .data=CARMA_COPY_HOMOGENEOUS_VARGS(darray_type, __VA_ARGS__),\
        .count=CARMA_COUNT_HOMOGENEOUS_VARGS(darray_type, __VA_ARGS__),\
        .capacity=CARMA_COUNT_HOMOGENEOUS_VARGS(darray_type, __VA_ARGS__)\
    )
#endif

////////////////////////////////////////////////////////////////////////////////
// FREE MEMORY

#define FREE_RANGE(range) do { \
    free((range).data); \
    (range).data = NULL; \
    (range).count = 0; \
} while (0)

#define FREE_DARRAY(darray) do { \
    free((darray).data); \
    (darray).data = NULL; \
    (darray).count = 0; \
    (darray).capacity = 0; \
} while (0)

#define FREE_2D_ARRAY(array) do { \
    free((array).data); \
    (array).data = NULL; \
    (array).width = 0; \
    (array).height = 0; \
    (array).count = 0; \
} while (0)

#define FREE_3D_ARRAY(array) do { \
    free((array).data); \
    (array).data = NULL; \
    (array).width = 0; \
    (array).height = 0; \
    (array).depth = 0; \
    (array).count = 0; \
} while (0)

////////////////////////////////////////////////////////////////////////////////
// RANGE ALGORITHMS

#define FOR_EACH(iterator, range) \
    for (CARMA_AUTO iterator = BEGIN_POINTER(range); iterator != END_POINTER(range); ++iterator)

#define FOR_EACH_BACKWARD(iterator, range) \
    for (CARMA_AUTO iterator = END_POINTER(range); iterator != BEGIN_POINTER(range);) \
        if (--iterator || true)
    
#define FOR_EACH2(iterator0, iterator1, range0, range1) \
    CARMA_AUTO iterator0 = BEGIN_POINTER(range0); \
    CARMA_AUTO iterator1 = BEGIN_POINTER(range1); \
    for (; iterator0 != END_POINTER(range0) && iterator1 != END_POINTER(range1); ++iterator0, ++iterator1)

#define FOR_EACH_BACKWARD2(iterator0, iterator1, range0, range1) \
    CARMA_AUTO iterator0 = END_POINTER(range0); \
    CARMA_AUTO iterator1 = END_POINTER(range1); \
    for (; iterator0 != BEGIN_POINTER(range0) && iterator1 != BEGIN_POINTER(range1);) \
    if ((--iterator0 && --iterator1) || true)

#define FOR_EACH3(iterator0, iterator1, iterator2, range0, range1, range2) \
    CARMA_AUTO iterator0 = BEGIN_POINTER(range0); \
    CARMA_AUTO iterator1 = BEGIN_POINTER(range1); \
    CARMA_AUTO iterator2 = BEGIN_POINTER(range2); \
    for (; iterator0 != END_POINTER(range0) && iterator1 != END_POINTER(range1) && iterator2 != END_POINTER(range2); ++iterator0, ++iterator1, ++iterator2)
    
#define FOR_INDEX(index, range) \
    for (INDEX_TYPE(range) index = 0; index < (range).count; ++index)

#define FOR_MIN(it, range) \
    CARMA_AUTO it = (range).data; \
    FOR_EACH(internal_it, (range)) { \
        it = *it < *internal_it ? it : internal_it; \
    } \
    if (it != END_POINTER(range))

#define FOR_MAX(it, range) \
    CARMA_AUTO it = (range).data; \
    FOR_EACH(internal_it, (range)) { \
        it = *it < *internal_it ? internal_it : it; \
    } \
    if (it != END_POINTER(range))

#define SUB_RANGE(range, start_index, new_count) \
    MAKE(CARMA_TYPE_OF(range), .data=(range).data + (start_index), .count=(new_count))

#define FILL(range, value) FOR_EACH(it, (range)) *it = (value)

#define COPY(source_range, target_range) do { \
    FOR_EACH2(_source, _target, (source_range), (target_range)) \
        *_target = *_source; \
} while (0)

#define COPY_BACKWARD(source_range, target_range) do { \
    FOR_EACH_BACKWARD2(_source, _target, (source_range), (target_range)) \
        *_target = *_source; \
} while (0)

#define REPLACE(range, old_item, new_item) do { \
    FOR_EACH(item, range) { \
        if (*item == old_item) { \
            *item = new_item; \
        } \
    } \
} while(0)

#define COUNT_BYTES(range) (sizeof(VALUE_TYPE(range)) * (range).count)
    
static inline bool carma_are_bits_equal(
    const void* data0,
    const void* data1,
    size_t byte_count0,
    size_t byte_count1
) {
    if (byte_count0 != byte_count1) {
        return false;
    }
    // Empty ranges may have null data, and memcmp must not get null.
    if (byte_count0 == 0) {
        return true;
    }
    return memcmp(data0, data1, byte_count0) == 0;
}

#define ARE_EQUAL(range0, range1) \
    carma_are_bits_equal((range0).data, (range1).data, COUNT_BYTES(range0), COUNT_BYTES(range1))

////////////////////////////////////////////////////////////////////////////////
// RANGE ALGORITHMS - DROP
// TODO: think about capacity when calling drop functions with a darray.
// Document behavior.

#define DROP_FRONT(range) do { \
    CHECK_INTERNAL(!IS_EMPTY(range), "Error calling DROP_FRONT on empty range"); \
    (range).data++; \
    (range).count--; \
} while (0)

#define DROP_BACK(range) do { \
    CHECK_INTERNAL(!IS_EMPTY(range), "Error calling DROP_BACK on empty range"); \
    (range).count--; \
} while (0)

#define DROP_FRONT_WHILE_ITEM(range, item) \
    while (!IS_EMPTY(range) && FIRST_ITEM(range) == item) { \
        DROP_FRONT(range); \
    }

#define DROP_FRONT_UNTIL_ITEM(range, item) \
    while (!IS_EMPTY(range) && FIRST_ITEM(range) != item) { \
        DROP_FRONT(range); \
    }

#define DROP_BACK_WHILE_ITEM(range, item) \
    while (!IS_EMPTY(range) && LAST_ITEM(range) == item) { \
        DROP_BACK(range); \
    }

#define DROP_BACK_UNTIL_ITEM(range, item) \
    while (!IS_EMPTY(range) && LAST_ITEM(range) != item) { \
        DROP_BACK(range); \
    }

#define DROP_FRONT_WHILE(range, predicate) \
    while (!IS_EMPTY(range) && (predicate)(FIRST_ITEM(range))) { \
        DROP_FRONT(range); \
    }

#define DROP_FRONT_UNTIL(range, predicate) \
    while (!IS_EMPTY(range) && !(predicate)(FIRST_ITEM(range))) { \
        DROP_FRONT(range); \
    }

#define DROP_BACK_WHILE(range, predicate) \
    while (!IS_EMPTY(range) && (predicate)(LAST_ITEM(range))) { \
        DROP_BACK(range); \
    }

#define DROP_BACK_UNTIL(range, predicate) \
    while (!IS_EMPTY(range) && !(predicate)(LAST_ITEM(range))) { \
        DROP_BACK(range); \
    }

////////////////////////////////////////////////////////////////////////////////
// DYNAMIC ARRAY ALGORITHMS

#define RESERVE(dynamic_array, new_capacity) do { \
    (dynamic_array).capacity = (new_capacity); \
    if ((dynamic_array).count > (new_capacity)) { \
        (dynamic_array).count = (new_capacity); \
    } \
    CARMA_REALLOC((dynamic_array).data, (dynamic_array).count, (new_capacity)); \
} while (0)

#define CARMA_DOUBLED_CAPACITY(capacity) \
    (capacity) == 0 \
        ? 2 \
        : (capacity) <= SIZE_MAX / 2 \
            ? (capacity) * 2 \
            : (CARMA_ABORT_FAILURE("No room to double capacity") , (capacity))

#define RESERVE_EXPONENTIAL_GROWTH(dynamic_array, min_required_capacity) do { \
    while ((dynamic_array).capacity < (min_required_capacity)) { \
        (dynamic_array).capacity = CARMA_DOUBLED_CAPACITY((dynamic_array).capacity); \
    } \
    RESERVE((dynamic_array), (dynamic_array).capacity); \
} while (0)

#define APPEND(dynamic_array, item) do { \
    if ((dynamic_array).count == (dynamic_array).capacity) { \
        (dynamic_array).capacity = CARMA_DOUBLED_CAPACITY((dynamic_array).capacity); \
        CARMA_REALLOC((dynamic_array).data, (dynamic_array).count, (dynamic_array).capacity); \
    } \
    ((dynamic_array).data)[(dynamic_array).count] = (item); \
    (dynamic_array).count++; \
} while (0)

#define PREPEND(dynamic_array, item) INSERT_INDEX((dynamic_array), 0, (item))

#define CONCAT(dynamic_array, range) do { \
    CARMA_AUTO _new_count = (dynamic_array).count + (range).count; \
    if (_new_count > (dynamic_array).capacity) { \
        RESERVE_EXPONENTIAL_GROWTH((dynamic_array), _new_count); \
    } \
    COPY(range, SUB_RANGE(dynamic_array, (dynamic_array).count, (range).count)); \
    (dynamic_array).count = _new_count; \
} while (0)

#define INSERT_INDEX(dynamic_array, index, item) do { \
    APPEND((dynamic_array), (item)); \
    COPY_BACKWARD( \
        SUB_RANGE((dynamic_array), (index), (dynamic_array).count - 1 - (index)), \
        SUB_RANGE((dynamic_array), (index) + 1, (dynamic_array).count - 1 - (index)) \
    ); \
    (dynamic_array).data[(index)] = (item); \
} while (0)

#define INSERT_RANGE(dynamic_array, index, range) do { \
    CARMA_AUTO old_count = (dynamic_array).count; \
    CARMA_AUTO new_count = (dynamic_array).count + (range).count; \
    CARMA_AUTO tail_count = old_count - (index); \
    if (new_count > (dynamic_array).capacity) { \
        RESERVE_EXPONENTIAL_GROWTH((dynamic_array), new_count); \
    } \
    (dynamic_array).count = new_count; \
    COPY_BACKWARD( \
        SUB_RANGE((dynamic_array), (index), tail_count), \
        SUB_RANGE((dynamic_array), (index) + (range).count, tail_count) \
    ); \
    COPY( \
        range, \
        SUB_RANGE((dynamic_array), (index), (range).count) \
    ); \
} while (0)

////////////////////////////////////////////////////////////////////////////////
// ERASE ALGORITHMS FOR DYNAMIC ARRAYS

#define CLEAR(dynamic_array) do {(dynamic_array).count = 0;} while (0)

#define ERASE_INDEX(dynamic_array, index) do { \
    CHECK_INTERNAL(IS_INSIDE_ARRAY((dynamic_array), (index)), "Cannot erase index outside of array"); \
    --(dynamic_array).count; \
    if ((index) != (dynamic_array).count) { \
        (dynamic_array).data[index] = (dynamic_array).data[(dynamic_array).count]; \
    } \
} while (0)

#define ERASE_INDEX_ORDERED(dynamic_array, index) do { \
    CHECK_INTERNAL(IS_INSIDE_ARRAY((dynamic_array), (index)), "Cannot erase index outside of array"); \
    COPY( \
        SUB_RANGE((dynamic_array), (index) + 1, (dynamic_array).count - index - 1), \
        SUB_RANGE((dynamic_array), (index), (dynamic_array).count - index - 1) \
    ); \
    ERASE_BACK(dynamic_array); \
} while (0)

#define ERASE_MANY_ORDERED(dynamic_array, index, erase_count) do { \
    COPY( \
        SUB_RANGE((dynamic_array), (index) + (erase_count), (dynamic_array).count - (index) - (erase_count)), \
        SUB_RANGE((dynamic_array), (index), (dynamic_array).count - (index) - (erase_count)) \
    ); \
    (dynamic_array).count -= (erase_count); \
} while (0)

#define ERASE_BACK(dynamic_array) do { \
    CHECK_INTERNAL(!IS_EMPTY(dynamic_array), "Error calling ERASE_BACK on empty dynamic array"); \
    (dynamic_array).count--; \
} while (0)

#define ERASE_FRONT(dynamic_array) ERASE_INDEX_ORDERED((dynamic_array), 0)

#define ERASE_IF(dynamic_array, predicate) do { \
    CARMA_AUTO a = (dynamic_array).data; \
    CARMA_AUTO b = (dynamic_array).data + (dynamic_array).count; \
    while (a < b) { \
        for (; a < b && !(predicate)(*a); ++a) { \
        } \
        for (; a < b && (predicate)(*(b - 1)); --b) { \
        } \
        if (a + 1 < b) { \
            *a = *(b - 1); \
            ++a; \
            --b; \
        } \
    } \
    (dynamic_array).count = a - (dynamic_array).data; \
} while (0)

////////////////////////////////////////////////////////////////////////////////
// MULTI DIMENSIONAL ARRAY ALGORITHMS

#define FOR_X(x, array) \
    for (INDEX_TYPE(array) x = 0; x < (array).width; ++x)

#define FOR_Y(y, array) \
    for (INDEX_TYPE(array) y = 0; y < (array).height; ++y)

#define FOR_Z(z, array) \
    for (INDEX_TYPE(array) z = 0; z < (array).depth; ++z)

#define IS_INSIDE_ARRAY(array, i) \
    (0 <= (i) && (i) < (array).count)

#define IS_INSIDE_ARRAY2D(array, x, y) \
    (0 <= (x) && (x) < (array).width && 0 <= (y) && (y) < (array).height)

#define IS_INSIDE_ARRAY3D(array, x, y, z) \
    (0 <= (x) && (x) < (array).width && 0 <= (y) && (y) < (array).height && 0 <= (z) && (z) < (array).depth)

#define AT_INDEX(array, i) \
    ((array).data[(i)])

#define AT_XY(array, x, y) \
    ((array).data[(array).width * (y) + (x)])

#define AT_XYZ(array, x, y, z) \
    ((array).data[(array).height * (array).width * (z) + (array).width * (y) + (x)])

#define AT_INDEX_OR(array, i, default_value) \
    (IS_INSIDE_ARRAY((array), (i)) ? AT_INDEX((array), (i)) : (default_value))

#define AT_XY_OR(array, x, y, default_value) \
    (IS_INSIDE_ARRAY2D((array), (x), (y)) ? AT_XY((array), (x), (y)) : (default_value))

#define AT_XYZ_OR(array, x, y, z, default_value) \
    (IS_INSIDE_ARRAY3D((array), (x), (y), (z)) ? AT_XYZ((array), (x), (y), (z)) : (default_value))

#define FLIP_IMAGE_X(image) do { \
    CARMA_AUTO width = (image).width; \
    CARMA_AUTO height = (image).height; \
    for (INDEX_TYPE(image) y = 0; y < height; ++y) \
        for (INDEX_TYPE(image) x = 0; x < width / 2; ++x) \
            SWAP(AT_XY((image), x, y), AT_XY((image), width - 1 - x, y)); \
} while(0)

#define FLIP_IMAGE_Y(image) do { \
    CARMA_AUTO width = (image).width; \
    CARMA_AUTO height = (image).height; \
    for (INDEX_TYPE(image) y = 0; y < height / 2; ++y) \
        for (INDEX_TYPE(image) x = 0; x < width; ++x) \
            SWAP(AT_XY((image), x, y), AT_XY((image), x, height - 1 - y)); \
} while(0)
