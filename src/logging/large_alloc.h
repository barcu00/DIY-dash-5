#pragma once

#include <cstddef>
#include <cstdlib>
#include <new>
#include <utility>

#if defined(ESP_PLATFORM)
#include <esp_heap_caps.h>
#endif

// Large or long-lived objects go to PSRAM on the device so that internal
// RAM (tight on the 7 inch board) stays free. Falls back to the normal heap.
inline void* allocateLarge(std::size_t bytes) {
#if defined(ESP_PLATFORM)
    void* memory = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (memory != nullptr) return memory;
#endif
    return std::malloc(bytes);
}

inline void releaseLarge(void* memory) { std::free(memory); }

template <typename T, typename... Args>
T* createLarge(Args&&... args) {
    void* memory = allocateLarge(sizeof(T));
    return memory ? new (memory) T(std::forward<Args>(args)...) : nullptr;
}

template <typename T>
void destroyLarge(T* object) {
    if (object == nullptr) return;
    object->~T();
    releaseLarge(object);
}
