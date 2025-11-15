#include "quickalloc_manager.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#ifdef _WIN32
#include <malloc.h> // for _aligned_malloc, _aligned_realloc, _aligned_free
#endif

static const size_t ALIGNMENT = 256;

struct quickalloc_s {
    pthread_mutex_t mutex;
    bool initialized;
};

static quickalloc_s* global_mgr = NULL;

// Error reporting
static void report_error(const char* msg) {
    fprintf(stderr, "QuickAlloc error: %s\n", msg);
    abort();
}

// Internal allocation logic, now robust
static void* quickalloc_alloc_internal(quickalloc_s* mgr, void* ptr, size_t size, size_t* granted) {
    if (!mgr || !mgr->initialized) report_error("Manager not initialized");
    pthread_mutex_lock(&mgr->mutex);

    void* ret = NULL;
    if (size == 0) { // Free
        printf("DEBUG: Free ptr %p\n", ptr);
        if (ptr) {
#ifdef _WIN32
            _aligned_free(ptr);
#else
            free(ptr);
#endif
        }
        ret = NULL;
        if (granted) *granted = 0;
    } else if (!ptr) { // Fresh Alloc
        printf("DEBUG: Alloc size %zu\n", size);
#ifdef _WIN32
        ret = _aligned_malloc(size, ALIGNMENT);
#else
        ret = aligned_alloc(ALIGNMENT, size);
#endif
        if (!ret) report_error("Failed to allocate memory");
        if (granted) *granted = size;
    } else { // Realloc
        printf("DEBUG: Realloc ptr %p to size %zu\n", ptr, size);
#ifdef _WIN32
        ret = _aligned_realloc(ptr, size, ALIGNMENT);
#else
        ret = realloc(ptr, size);
#endif
        if (!ret) report_error("Failed to reallocate memory");
        if (granted) *granted = size;
    }
    pthread_mutex_unlock(&mgr->mutex);
    return ret;
}

// Manager lifecycle
static void quickalloc_init_internal(quickalloc_s* mgr) {
    if (!mgr) return;
    pthread_mutex_init(&mgr->mutex, NULL);
    mgr->initialized = true;
}

quickalloc_s* quickalloc_create_default(void) {
    quickalloc_s* mgr = (quickalloc_s*)malloc(sizeof(quickalloc_s));
    if (!mgr) report_error("Allocation of quickalloc_s failed");
    memset(mgr, 0, sizeof(quickalloc_s));
    quickalloc_init_internal(mgr);
    return mgr;
}

void quickalloc_discard(quickalloc_s* mgr) {
    if (!mgr) return;
    pthread_mutex_destroy(&mgr->mutex);
    free(mgr);
}

// Global manager wrappers
void quickalloc_init(void) {
    if (!global_mgr) global_mgr = quickalloc_create_default();
}

void quickalloc_destroy(void) {
    if (global_mgr) {
        quickalloc_discard(global_mgr);
        global_mgr = NULL;
    }
}

// Public APIs
void* QuickAlloc_alloc(void* ptr, size_t size, size_t* granted) {
    if (!global_mgr) report_error("Global manager not initialized");
    return quickalloc_alloc_internal(global_mgr, ptr, size, granted);
}
void* QuickAlloc_malloc(size_t size) {
    return QuickAlloc_alloc(NULL, size, NULL);
}
void QuickAlloc_free(void* ptr) {
    QuickAlloc_alloc(ptr, 0, NULL);
}
void* QuickAlloc_realloc(void* ptr, size_t size) {
    return QuickAlloc_alloc(ptr, size, NULL);
}
