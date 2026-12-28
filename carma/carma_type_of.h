#pragma once

#if defined(__GNUC__) || defined(__clang__)
    // We use __typeof__ instead of typeof so that it works in strict modes like -std=c11 and -std=c++17.
    #define CARMA_TYPE_OF(x) __typeof__(x)
#elif defined(__cplusplus)
    #define CARMA_TYPE_OF(x) decltype(x)
#endif
