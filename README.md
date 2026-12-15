# maro_malloc

I have recently dived into the world of systems programming. I've always been quite facinated with memory, and wanted to understand the innerworkings of assigning memory.

So started this project. This maintains a sorted linked list of free memory, splits memory blocks, if the required memory is less than the size of a selected block. Upon freeing up a block, it sets in the free list, and coalesces it with adjacent blocks in the free list.


**maro_malloc** to allocate n amount of memory. It allocates sizeof(block_header_t) + n amount of memory and returns void pointer to the block_header_t + 1

**maro_free** frees up the pointer. takes care of double free. 

**maro_realloc** either grows the existing block in space, or allocates a new block copies over the existing content.

## Testing

run `make`
run `make test`

## Next Goals

- calloc
