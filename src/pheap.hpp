/*
 * Copyright (c) 2026 The Koroche
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#ifndef PHEAP_HPP
#define PHEAP_HPP

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

namespace pheap {

/** Handle of a memory region. Handle zero is reserved as nullhandle. */
typedef uintptr_t vhandle_t;

/** Null handle of a memory region. */
constexpr vhandle_t nullhandle = 0;

typedef struct {
    uintptr_t offset;
    uintptr_t size;
} vregion_t;

class Heap {
private:
    uint8_t* _heap;
    uintptr_t _heap_size;
    uintptr_t _heap_end;
    uintptr_t _heap_tablesize;
    vhandle_t _regions_count;
    bool _allocated;

    inline vregion_t* get_table() const {
        return reinterpret_cast<vregion_t*>(_heap);
    }

    void release() {
        if (_allocated && _heap != nullptr) {
            ::free(_heap);
        }
        _heap = nullptr;
        _heap_size = 0;
        _heap_end = 0;
        _heap_tablesize = 0;
        _regions_count = 0;
        _allocated = false;
    }

    bool expandTable() {
        const uintptr_t entry_size = sizeof(vregion_t);

        if (_heap == nullptr || _heap_end > _heap_size ||
            entry_size > _heap_size - _heap_end) {
            return false;
        }

        const uintptr_t old_table_size = _heap_tablesize;
        const uintptr_t data_size = _heap_end - old_table_size;
        const vhandle_t old_capacity = table_capacity();

        memmove(_heap + old_table_size + entry_size,
                _heap + old_table_size,
                data_size);

        vregion_t* table = get_table();
        for (vhandle_t i = 1; i < old_capacity; ++i) {
            if (table[i].size != 0) {
                table[i].offset += entry_size;
            }
        }

        _heap_tablesize += entry_size;
        _heap_end += entry_size;

        table[old_capacity].offset = 0;
        table[old_capacity].size = 0;
        return true;
    }

public:
    /**
     * Creates a heap with a fixed capacity.
     *
     * initialRegions includes the reserved handle-zero entry and must be
     * greater than zero. An invalid configuration or allocation failure
     * produces an invalid heap; check valid() before using it.
     */
    Heap(uintptr_t heapSize, vhandle_t initialRegions)
        : _heap(nullptr),
          _heap_size(0),
          _heap_end(0),
          _heap_tablesize(0),
          _regions_count(0),
          _allocated(false) {
        const uintptr_t entry_size = sizeof(vregion_t);

        if (heapSize == 0 || initialRegions == 0 ||
            initialRegions > heapSize / entry_size) {
            return;
        }

        _heap = static_cast<uint8_t*>(::malloc(heapSize));
        if (_heap == nullptr) {
            return;
        }

        _heap_size = heapSize;
        _heap_tablesize = initialRegions * entry_size;
        _heap_end = _heap_tablesize;
        _allocated = true;

        vregion_t* table = get_table();
        for (vhandle_t i = 0; i < initialRegions; ++i) {
            table[i].offset = 0;
            table[i].size = 0;
        }
    }

    ~Heap() {
        release();
    }

    Heap(const Heap&) = delete;
    Heap& operator=(const Heap&) = delete;

    Heap(Heap&& other) noexcept
        : _heap(other._heap),
          _heap_size(other._heap_size),
          _heap_end(other._heap_end),
          _heap_tablesize(other._heap_tablesize),
          _regions_count(other._regions_count),
          _allocated(other._allocated) {
        other._heap = nullptr;
        other._heap_size = 0;
        other._heap_end = 0;
        other._heap_tablesize = 0;
        other._regions_count = 0;
        other._allocated = false;
    }

    Heap& operator=(Heap&& other) noexcept {
        if (this != &other) {
            release();

            _heap = other._heap;
            _heap_size = other._heap_size;
            _heap_end = other._heap_end;
            _heap_tablesize = other._heap_tablesize;
            _regions_count = other._regions_count;
            _allocated = other._allocated;

            other._heap = nullptr;
            other._heap_size = 0;
            other._heap_end = 0;
            other._heap_tablesize = 0;
            other._regions_count = 0;
            other._allocated = false;
        }
        return *this;
    }

    bool valid() const {
        return _heap != nullptr;
    }

    /** Returns a pointer to a live region, or nullptr for an invalid handle. */
    uint8_t* ptr(vhandle_t h) {
        if (_heap == nullptr || h == nullhandle || h >= table_capacity()) {
            return nullptr;
        }

        vregion_t* table = get_table();
        if (table[h].size == 0) {
            return nullptr;
        }
        return _heap + table[h].offset;
    }

    /** Returns the size of a live region, or zero for an invalid handle. */
    uintptr_t size(vhandle_t h) const {
        if (_heap == nullptr || h == nullhandle || h >= table_capacity()) {
            return 0;
        }
        return get_table()[h].size;
    }

    /**
     * Allocates a region and returns its handle.
     * If doDefrag is false, allocation only uses free space at the heap end.
     */
    vhandle_t malloc(uintptr_t size, bool doDefrag = true) {
        if (_heap == nullptr || size == 0 || size > heapnonused()) {
            return nullhandle;
        }

        vregion_t* table = get_table();
        vhandle_t capacity = table_capacity();
        vhandle_t target_handle = nullhandle;

        for (vhandle_t i = 1; i < capacity; ++i) {
            if (table[i].size == 0) {
                target_handle = i;
                break;
            }
        }

        if (target_handle == nullhandle) {
            const uintptr_t entry_size = sizeof(vregion_t);
            const uintptr_t available = heapnonused();

            if (entry_size > available || size > available - entry_size) {
                return nullhandle;
            }

            if (!doDefrag &&
                (entry_size > heapfree() || size > heapfree() - entry_size)) {
                return nullhandle;
            }

            if (!expandTable()) {
                return nullhandle;
            }

            table = get_table();
            target_handle = table_capacity() - 1;
        }

        if (size > heapfree()) {
            if (!doDefrag) {
                return nullhandle;
            }
            defrag();
            table = get_table();
        }

        if (_heap_end > _heap_size || size > _heap_size - _heap_end) {
            return nullhandle;
        }

        table[target_handle].offset = _heap_end;
        table[target_handle].size = size;
        _heap_end += size;
        ++_regions_count;

        return target_handle;
    }

    /** Resizes a region. On failure, the original region remains unchanged. */
    vhandle_t realloc(vhandle_t h, uintptr_t new_size) {
        if (h == nullhandle) {
            return malloc(new_size);
        }

        if (_heap == nullptr || h >= table_capacity()) {
            return nullhandle;
        }

        vregion_t* table = get_table();
        const uintptr_t old_size = table[h].size;

        if (old_size == 0) {
            return nullhandle;
        }

        if (new_size == 0) {
            free(h);
            return nullhandle;
        }

        if (new_size <= old_size) {
            if (table[h].offset <= _heap_end &&
                old_size == _heap_end - table[h].offset) {
                _heap_end -= old_size - new_size;
            }
            table[h].size = new_size;
            return h;
        }

        if (table[h].offset <= _heap_end &&
            old_size == _heap_end - table[h].offset) {
            const uintptr_t extra = new_size - old_size;
            if (extra <= _heap_size - _heap_end) {
                table[h].size = new_size;
                _heap_end += extra;
                return h;
            }
        }

        // malloc may expand the table or move regions during defragmentation.
        // Resolve both entries again after allocation.
        const vhandle_t new_handle = malloc(new_size);
        if (new_handle == nullhandle) {
            return nullhandle;
        }

        table = get_table();
        memcpy(_heap + table[new_handle].offset,
               _heap + table[h].offset,
               old_size);
        free(h);
        return new_handle;
    }

    /** Releases a live region. Invalid and already-freed handles are ignored. */
    void free(vhandle_t h) {
        if (_heap == nullptr || h == nullhandle || h >= table_capacity()) {
            return;
        }

        vregion_t* table = get_table();
        if (table[h].size == 0) {
            return;
        }

        const uintptr_t region_end = table[h].offset + table[h].size;
        table[h].offset = 0;
        table[h].size = 0;
        --_regions_count;

        if (region_end == _heap_end) {
            uintptr_t max_end = _heap_tablesize;
            for (vhandle_t i = 1; i < table_capacity(); ++i) {
                if (table[i].size != 0) {
                    const uintptr_t end = table[i].offset + table[i].size;
                    if (end > max_end) {
                        max_end = end;
                    }
                }
            }
            _heap_end = max_end;
        }
    }

    /**
     * Compacts live regions in physical-address order.
     * Handles remain unchanged; pointers returned by ptr() may be invalidated.
     */
    void defrag() {
        if (_heap == nullptr || _regions_count == 0) {
            return;
        }

        vregion_t* table = get_table();
        uintptr_t search_from = _heap_tablesize;
        uintptr_t next_offset = _heap_tablesize;

        for (vhandle_t moved = 0; moved < _regions_count; ++moved) {
            vhandle_t selected = nullhandle;
            uintptr_t selected_offset = _heap_end;

            for (vhandle_t i = 1; i < table_capacity(); ++i) {
                if (table[i].size != 0 &&
                    table[i].offset >= search_from &&
                    table[i].offset < selected_offset) {
                    selected = i;
                    selected_offset = table[i].offset;
                }
            }

            if (selected == nullhandle) {
                break;
            }

            const uintptr_t region_size = table[selected].size;
            const uintptr_t old_end = selected_offset + region_size;

            if (selected_offset != next_offset) {
                memmove(_heap + next_offset,
                        _heap + selected_offset,
                        region_size);
                table[selected].offset = next_offset;
            }

            next_offset += region_size;
            search_from = old_end;
        }

        _heap_end = next_offset;
    }

    /** Returns the number of handle slots, including reserved handle zero. */
    vhandle_t table_capacity() const {
        return _heap_tablesize / sizeof(vregion_t);
    }

    vhandle_t regions_count() const {
        return _regions_count;
    }

    uintptr_t tablesize() const {
        return _heap_tablesize;
    }

    uintptr_t heapsize() const {
        return _heap_size;
    }

    uintptr_t heapused() const {
        if (_heap == nullptr) {
            return 0;
        }

        uintptr_t total = 0;
        const vregion_t* table = get_table();
        for (vhandle_t i = 1; i < table_capacity(); ++i) {
            total += table[i].size;
        }
        return total;
    }

    /** Returns contiguous free bytes at the end of the heap. */
    uintptr_t heapfree() const {
        return _heap != nullptr && _heap_end <= _heap_size
            ? _heap_size - _heap_end
            : 0;
    }

    /** Returns all free data bytes, including holes between live regions. */
    uintptr_t heapnonused() const {
        if (_heap == nullptr || _heap_tablesize > _heap_size) {
            return 0;
        }

        const uintptr_t used = heapused();
        const uintptr_t available = _heap_size - _heap_tablesize;
        return used <= available ? available - used : 0;
    }
};

} // namespace pheap

#endif
