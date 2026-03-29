/*
 * Copyright (c) 2026 Alex Soloviov (aka Theko)
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#ifndef PHEAP_HPP
#define PHEAP_HPP

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

namespace pheap {

/** Handle of a memory region. Equal to uintptr_t */
typedef uintptr_t vhandle_t;

/** Null handle of a memory region */
constexpr vhandle_t nullhandle = 0;

typedef struct {
    uintptr_t offset;
    uintptr_t size;
} vregion_t;

class Heap {
private:
    uint8_t* _heap;
    uintptr_t _heap_size;
    uintptr_t _heap_end; // end of data (including table and blocks)
    uintptr_t _heap_tablesize; // Current table size in bytes

    vhandle_t _regions_count; // Number of active regions
    bool _allocated;

    inline vregion_t* get_table() const {
        return reinterpret_cast<vregion_t*>(_heap);
    }

    /**
     * Expands the region table by 1 slot.
     * Shifts all data in the heap to the right.
     */
    bool expandTable() {
        uintptr_t entrySize = sizeof(vregion_t);

        // Check if there is enough physical memory to expand the table
        if (_heap_end + entrySize > _heap_size) return false;

        // Shift all data after the table
        uintptr_t dataStart = _heap_tablesize;
        uintptr_t dataSize = _heap_end - _heap_tablesize;

        if (dataSize > 0) {
            memmove(_heap + dataStart + entrySize, _heap + dataStart, dataSize);
        }

        // Update the offsets of existing regions
        vregion_t* table = get_table();
        vhandle_t cap = table_capacity();
        for (vhandle_t i = 1; i < cap; i++) {
            if (table[i].size > 0) {
                table[i].offset += entrySize;
            }
        }

        _heap_tablesize += entrySize;
        _heap_end += entrySize;

        table[cap].size = 0;
        table[cap].offset = 0;

        return true;
    }

public:
    /**
     * @param heapSize total size of the heap
     * @param initialRegions initial number of regions
     */
    Heap(uintptr_t heapSize, vhandle_t initialRegions) {
        _heap = static_cast<uint8_t*>(::malloc(heapSize));
        _heap_size = (_heap != nullptr) ? heapSize : 0;
        _allocated = (_heap != nullptr);
        _regions_count = 0;

        if (_heap) {
            // Reserve space for the initial table (including zero entry)
            _heap_tablesize = initialRegions * sizeof(vregion_t);
            _heap_end = _heap_tablesize;

            // Initialize the table
            vregion_t* table = get_table();
            for (vhandle_t i = 0; i < initialRegions; i++) {
                table[i] = {0, 0};
            }
        } else {
            _heap_tablesize = 0;
            _heap_end = 0;
        }
    }

    ~Heap() {
        if (_allocated && _heap) {
            ::free(_heap);
        }
    }

    const bool valid() const {
        return _heap != nullptr;
    }

    /* Regions operations */

    /** Returns a pointer to the region */
    uint8_t* ptr(vhandle_t h) {
        if (h == 0 || h >= table_capacity()) return nullptr;
        vregion_t* table = get_table();
        if (table[h].size == 0) return nullptr;
        return _heap + table[h].offset;
    }

    /** Returns the size of the region */
    uintptr_t size(vhandle_t h) {
        if (h == 0 || h >= table_capacity()) return 0;
        return get_table()[h].size;
    }

    /* Memory operations */

    /** Allocates memory. If there is not enough space, returns nullhandle. */
    vhandle_t malloc(uintptr_t size, bool doDefrag = true) {
        if (size == 0 || size > heapnonused()) return nullhandle;

        vregion_t* table = get_table();
        vhandle_t cap = table_capacity();
        vhandle_t targetHandle = nullhandle;

        // Try to find a free slot
        for (vhandle_t i = 1; i < cap; i++) {
            if (table[i].size == 0) {
                targetHandle = i;
                break;
            }
        }

        // If there are no free slots, expand the table
        if (targetHandle == nullhandle) {
            if (!expandTable()) return nullhandle;
            table = get_table();
            targetHandle = table_capacity() - 1;
        }

        // Defragment, if there is not enough continuous space at the end
        if (size > heapfree() && doDefrag) {
            defrag();
            table = get_table(); // After defragmentation the data moved
        }

        // Final memory check
        if (_heap_end + size > _heap_size) return nullhandle;

        table[targetHandle].offset = _heap_end;
        table[targetHandle].size = size;
        _heap_end += size;
        _regions_count++;

        return targetHandle;
    }

    /** Reallocates a memory region */
    vhandle_t realloc(vhandle_t h, uintptr_t size) {
        if (h == 0) return malloc(size);

        vhandle_t cap = table_capacity();
        if (h >= cap) return nullhandle;

        vregion_t* table = get_table();
        uintptr_t old_size = table[h].size;

        // If regions is not used, error
        if (old_size == 0) return nullhandle;

        // If new size is 0, free region
        if (size == 0) {
            free(h);
            return nullhandle;
        }

        // If new size is less or equal to the old one, just cuts the region
        if (size <= old_size) {
            // If this was the last region, pull heap_end
            if (table[h].offset + old_size == _heap_end) {
                _heap_end -= (old_size - size);
            }
            table[h].size = size;
            return h;
        }

        // Try to expand to the right, if there is free space after the region
        // and this is the last region
        if (table[h].offset + old_size == _heap_end) {
            uintptr_t diff = size - old_size;
            if (_heap_end + diff <= _heap_size) {
                table[h].size = size;
                _heap_end += diff;
                return h;
            }
        }

        // Data transfer
        // First check if there is enough space (even if fragmented)
        if (size > heapnonused() + old_size) return nullhandle;

        // Important! malloc can call expandTable() or defrag(),
        // which may change the offset of the current region h.
        // So we can't remember the pointer ptr(h) before the call to malloc.

        vhandle_t new_h = malloc(size);
        if (new_h == nullhandle) return nullhandle;

        // After malloc, read the table again in case it moved
        table = get_table();

        // Copy data from old to new
        // Use the old handle h, since its offset was updated in malloc->defrag
        memcpy(_heap + table[new_h].offset, _heap + table[h].offset, old_size);

        free(h); // Free old region
        return new_h;
    }

    /** Frees a memory region */
    void free(vhandle_t h) {
        if (h == 0 || h >= table_capacity()) return;
        vregion_t* table = get_table();
        if (table[h].size == 0) return;

        uintptr_t r_end = table[h].offset + table[h].size;
        table[h].size = 0;
        table[h].offset = 0;
        _regions_count--;

        // If this was the last region, pull heap_end
        if (r_end == _heap_end) {
            uintptr_t max_end = _heap_tablesize;
            for (vhandle_t i = 1; i < table_capacity(); i++) {
                if (table[i].size > 0) {
                    uintptr_t end = table[i].offset + table[i].size;
                    if (end > max_end) max_end = end;
                }
            }
            _heap_end = max_end;
        }
    }

    /** Defragments the heap by moving all used regions to the front of the heap and adjusting their offsets */
    void defrag() {
        vregion_t* table = get_table();
        vhandle_t cap = table_capacity();
        uintptr_t next_offset = _heap_tablesize;

        // Iterate through the table
        for (vhandle_t i = 1; i < cap; i++) {
            if (table[i].size > 0) {
                if (table[i].offset != next_offset) {
                    memmove(_heap + next_offset, _heap + table[i].offset, table[i].size);
                    table[i].offset = next_offset;
                }
                next_offset += table[i].size;
            }
        }
        _heap_end = next_offset;
    }

    /* Memory info */

    /** Returns the number of regions in the heap */
    vhandle_t table_capacity() const {
        return static_cast<vhandle_t>(_heap_tablesize / sizeof(vregion_t));
    }

    /** Returns the number of regions used in the heap */
    vhandle_t regions_count() const { return _regions_count; }

    /** Returns the total size of the heap table */
    uintptr_t tablesize() const { return _heap_tablesize; }

    /** Returns the total size of the heap */
    uintptr_t heapsize() const { return _heap_size; }

    /** Returns the total number of bytes used in the heap */
    uintptr_t heapused() const {
        uintptr_t total = 0;
        vregion_t* table = get_table();
        for (vhandle_t i = 1; i < table_capacity(); i++) {
            total += table[i].size;
        }
        return total;
    }

    /** Returns the total number of bytes available for allocation in the heap */
    uintptr_t heapfree() const { return _heap_size - _heap_end; }

    /** Returns the total number of bytes not used in the heap */
    uintptr_t heapnonused() const {
        // Available space = total size - (table size + data size)
        // But when expanding the table, heapnonused will decrease by sizeof(vregion_t)
        return _heap_size - _heap_tablesize - heapused();
    }
};

} // namespace pheap

#endif