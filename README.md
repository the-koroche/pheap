# pheap

`pheap.hpp` - single-header, cross-platform library for safe heap management on microcontrollers and small systems.

It implements a **lightweight heap** using handles and regions inside a single memory array, with optional defragmentation.

---

## Features

* Safe memory allocation using **handles** instead of raw pointers.
* Tracks memory in a **regions table**.
* Supports **defragmentation** to reduce memory fragmentation.
* Lightweight, portable, works on **AVR, Arduino, and small embedded platforms**.

---

## Installation

Simply include the header in your project:

```cpp
#include "pheap.hpp"
```

No additional dependencies.

---

## Usage Example

```cpp
#include <Arduino.h>
#include "pheap.hpp"

using namespace pheap;

Heap v(1024, 10); // 1 KB heap, 10 initial regions

void setup() {
    Serial.begin(115200);

    // Allocate a block of 100 bytes
    vhandle_t h1 = v.malloc(100);
    if (h1 != nullhandle) {
        Serial.println("Allocated 100 bytes");
    }

    // Use the pointer
    uint8_t* ptr = v.ptr(h1);
    for (int i = 0; i < 100; i++) ptr[i] = i;

    // Allocate another block
    vhandle_t h2 = v.malloc(50);

    Serial.print("Allocated 50 bytes, total used: ");
    Serial.println(v.heapused());

    // Free the first block
    v.free(h1);
    Serial.println("Freed first block");

    Serial.print("Free memory: ");
    Serial.println(v.heapfree());

    // Optional: defragment the heap
    v.defrag();
    Serial.println("Heap defragmented");

    Serial.print("Free memory: ");
    Serial.println(v.heapfree());
}

void loop() {
    // put your main code here
}
```

---

## API Overview

| Function                      | Description                                 |
| ----------------------------- | ------------------------------------------- |
| `v.malloc(size)`              | Allocate memory, returns handle.            |
| `v.realloc(handle, new_size)` | Resize a block, returns new handle.         |
| `v.free(handle)`              | Free a block.                               |
| `v.ptr(handle)`               | Get pointer to allocated block.             |
| `v.defrag()`                  | Compact all blocks to reduce fragmentation. |
| `v.heapfree()`                | Returns bytes free at the end of the heap.  |
| `v.heapnonused()`             | Returns total free bytes including holes.   |
| `v.tablesize()`               | Returns size of the regions table.          |

---

## License

This project is licensed under the **MIT License** - see [LICENSE](LICENSE) for details.
