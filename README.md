# pheap

`pheap.hpp` is a single-header C++ library for managing a fixed-size heap through handles. It is designed for small systems where predictable capacity and explicit memory accounting are useful.

The heap stores a region table and all allocated regions inside one contiguous allocation. Handles remain stable when regions move during defragmentation.

## Features

- Handle-based access to allocated regions.
- A fixed maximum heap size.
- Automatic growth of the region table when another handle slot is needed.
- Optional defragmentation during allocation.
- Explicit allocation, reallocation, and usage statistics.
- No third-party dependencies.

## Requirements

- C++11 or newer.
- A platform providing the standard C allocation functions (`malloc`, `free`, `memmove`, and `memcpy`).

The heap's backing storage is obtained with `malloc`. This library therefore does not provide a caller-supplied static buffer or guarantee that the platform's general-purpose allocator is suitable for every embedded target.

## Installation

Copy `src/pheap.hpp` into your project and include it:

```cpp
#include "pheap.hpp"
```

## Usage

```cpp
#include <stdint.h>
#include "pheap.hpp"

int main() {
    pheap::Heap heap(1024, 10);
    if (!heap.valid()) {
        return 1;
    }

    const pheap::vhandle_t handle = heap.malloc(100);
    if (handle == pheap::nullhandle) {
        return 1;
    }

    uint8_t* data = heap.ptr(handle);
    for (uintptr_t i = 0; i < heap.size(handle); ++i) {
        data[i] = static_cast<uint8_t>(i);
    }

    heap.defrag();
    data = heap.ptr(handle); // Resolve the pointer again after defragmentation.

    heap.free(handle);
    return 0;
}
```

## API

| Function | Description |
| --- | --- |
| `Heap(size, initialRegions)` | Creates a heap. The initial region count includes reserved handle zero. |
| `valid()` | Reports whether heap storage was allocated successfully. |
| `malloc(size, doDefrag)` | Allocates a region and returns its handle. |
| `realloc(handle, size)` | Resizes a region. A failed resize leaves the original region intact. |
| `free(handle)` | Releases a region. |
| `ptr(handle)` | Returns the current pointer to a live region. |
| `size(handle)` | Returns the size of a live region. |
| `defrag()` | Compacts regions without changing their handles. |
| `table_capacity()` | Returns the number of handle slots, including handle zero. |
| `regions_count()` | Returns the number of live regions. |
| `tablesize()` | Returns the region table size in bytes. |
| `heapsize()` | Returns the total heap size in bytes. |
| `heapused()` | Returns bytes occupied by live regions. |
| `heapfree()` | Returns contiguous free bytes at the end of the heap. |
| `heapnonused()` | Returns all free data bytes, including holes. |

## Important behavior

- Handle zero is reserved and is never returned by allocation.
- A freed handle slot may be reused. Do not retain handles after freeing their regions.
- A pointer returned by `ptr()` may become invalid after `defrag()` or a successful `realloc()` that moves the region. Resolve it again with `ptr(handle)`.
- Regions provide byte alignment only. Do not assume that `ptr()` is suitably aligned for arbitrary C++ object types.
- Defragmentation preserves handles, but moves region contents.
- The class is not thread-safe. Synchronize access when sharing a heap between threads or interrupt contexts.
- Copying a `Heap` is disabled. Moving a `Heap` transfers ownership of its storage.
- The heap has a fixed total capacity. The region table consumes part of that capacity and grows by one entry when no free handle slot remains.

## Build and tests

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## License

MIT. See [LICENSE](LICENSE).
