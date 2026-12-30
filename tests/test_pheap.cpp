#include "../src/pheap.hpp"

#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <utility>

using pheap::Heap;
using pheap::nullhandle;

static void test_invalid_configuration() {
    Heap zero_size(0, 1);
    Heap zero_regions(128, 0);
    Heap oversized_table(16, 100);
    assert(!zero_size.valid());
    assert(!zero_regions.valid());
    assert(!oversized_table.valid());
}

static void test_allocate_free_and_reuse() {
    Heap heap(256, 4);
    assert(heap.valid());
    const auto first = heap.malloc(16);
    const auto second = heap.malloc(24);
    assert(first != nullhandle && second != nullhandle);
    assert(heap.regions_count() == 2);
    assert(heap.size(first) == 16);
    heap.free(first);
    assert(heap.ptr(first) == nullptr);
    assert(heap.regions_count() == 1);
    const auto reused = heap.malloc(8);
    assert(reused == first);
    assert(heap.regions_count() == 2);
    assert(heap.heapused() == 32);
}

static void test_defrag_uses_physical_order() {
    Heap heap(256, 4);
    const auto first = heap.malloc(16);
    const auto second = heap.malloc(16);
    assert(first != nullhandle && second != nullhandle);
    memset(heap.ptr(second), 0x5A, heap.size(second));
    heap.free(first);
    const auto reused = heap.malloc(16);
    assert(reused == first);
    memset(heap.ptr(reused), 0xA5, heap.size(reused));
    heap.defrag();
    for (uintptr_t i = 0; i < 16; ++i) {
        assert(heap.ptr(second)[i] == 0x5A);
        assert(heap.ptr(reused)[i] == 0xA5);
    }
    assert(heap.regions_count() == 2);
}

static void test_table_expansion_preserves_data() {
    Heap heap(512, 2);
    const auto first = heap.malloc(32);
    assert(first != nullhandle);
    memset(heap.ptr(first), 0x3C, 32);
    const auto second = heap.malloc(32);
    assert(second != nullhandle);
    assert(heap.table_capacity() == 3);
    for (uintptr_t i = 0; i < 32; ++i) {
        assert(heap.ptr(first)[i] == 0x3C);
    }
}

static void test_realloc() {
    Heap heap(512, 4);
    const auto first = heap.malloc(24);
    const auto second = heap.malloc(24);
    assert(first != nullhandle && second != nullhandle);
    for (uintptr_t i = 0; i < 24; ++i) {
        heap.ptr(first)[i] = static_cast<uint8_t>(i);
    }
    const auto resized = heap.realloc(first, 48);
    assert(resized != nullhandle);
    assert(heap.size(resized) == 48);
    for (uintptr_t i = 0; i < 24; ++i) {
        assert(heap.ptr(resized)[i] == static_cast<uint8_t>(i));
    }
    assert(heap.ptr(first) == nullptr);
    assert(heap.ptr(second) != nullptr);
    assert(heap.realloc(resized, 8) == resized);
    assert(heap.size(resized) == 8);
    assert(heap.realloc(resized, 0) == nullhandle);
    assert(heap.ptr(resized) == nullptr);
}

static void test_failed_realloc_keeps_original() {
    Heap heap(128, 3);
    const auto first = heap.malloc(16);
    assert(first != nullhandle);
    memset(heap.ptr(first), 0x77, 16);
    assert(heap.realloc(first, 1024) == nullhandle);
    assert(heap.size(first) == 16);
    for (uintptr_t i = 0; i < 16; ++i) {
        assert(heap.ptr(first)[i] == 0x77);
    }
}

static void test_move_ownership() {
    Heap original(256, 4);
    const auto handle = original.malloc(16);
    assert(handle != nullhandle);
    memset(original.ptr(handle), 0x2D, 16);
    Heap moved(static_cast<Heap&&>(original));
    assert(!original.valid());
    assert(moved.valid());
    assert(moved.ptr(handle) != nullptr);
    assert(moved.ptr(handle)[0] == 0x2D);
    Heap assigned(128, 2);
    assigned = static_cast<Heap&&>(moved);
    assert(!moved.valid());
    assert(assigned.valid());
    assert(assigned.ptr(handle)[0] == 0x2D);
}

static void test_no_defrag_allocation() {
    Heap heap(160, 4);
    const auto first = heap.malloc(32);
    const auto second = heap.malloc(32);
    assert(first != nullhandle && second != nullhandle);
    heap.free(first);
    assert(heap.malloc(48, false) == nullhandle);
    assert(heap.malloc(16, false) == first);
}

int main() {
    test_invalid_configuration();
    test_allocate_free_and_reuse();
    test_defrag_uses_physical_order();
    test_table_expansion_preserves_data();
    test_realloc();
    test_failed_realloc_keeps_original();
    test_move_ownership();
    test_no_defrag_allocation();
    return 0;
}
