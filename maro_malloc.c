#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#include "./maro_malloc.h"
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#define ALIGNMENT 8

block_header_t *free_list_head = NULL;

static void reset_free_list(void) {
  printf("------ RESETTING FREE LIST ----\n\n Existing Free List Head ===> %p\n\n", free_list_head);
  free_list_head = NULL;
}

pthread_mutex_t heap_lock = PTHREAD_MUTEX_INITIALIZER;

int are_blocks_adjacent(block_header_t *p, void *q) {
  if (p == NULL || q == NULL) {
    return 0;
  }
  char *prev_block_end = (char *)p + p->size;
  if (prev_block_end == (char *)q) {
    return 1;
  }
  return 0;
}

size_t get_aligned_memory_block(size_t block_size) {
  if (block_size % ALIGNMENT != 0) {
    block_size += ALIGNMENT - (block_size % ALIGNMENT);
  }
  return block_size;
}

void split_block_by_required_size(block_header_t *free_block, block_header_t **remaining_block,
                                             size_t required_size) {

  size_t available_size = free_block->size;
  free_block->size = required_size;
  *remaining_block = (block_header_t *)((char *)free_block + required_size);
  (*remaining_block)->size = available_size - required_size;
}

block_header_t *add_to_sorted_free_list(block_header_t *free_block) {
  if (free_block == NULL) {
    return NULL;
  }
  free_block->is_free = 1;
  printf("\n\n free_block is free ?? ans: %zu\n\n", free_block->is_free);
  if (free_list_head == NULL) {
    printf("  -> Empty list, setting as head\n");
    free_list_head = free_block;
    free_list_head->next_free = NULL;
  } else {
    printf("  -> Finding insertion point...\n");
    block_header_t *prev = NULL;
    block_header_t *curr = free_list_head;
    while (curr != NULL && curr < free_block) {
      prev = curr;
      curr = curr->next_free;
    }
    if (are_blocks_adjacent(prev, free_block) == 1 &&
        are_blocks_adjacent(free_block, curr) == 1) {
      printf("  -> Case 1: Both adjacent\n");
      prev->size = prev->size + free_block->size + curr->size;
      prev->next_free = curr->next_free;
      return free_list_head;
    } else if (are_blocks_adjacent(prev, free_block) == 0 &&
               are_blocks_adjacent(free_block, curr) == 1) {
      printf("  -> Case 2: curr is adjacent\n");

      free_block->size = free_block->size + curr->size;
      free_block->next_free = curr->next_free;
      if (prev == NULL) {
        free_list_head = free_block;
      } else {
        prev->next_free = free_block;
      }
    } else if (are_blocks_adjacent(prev, free_block) == 1 &&
               are_blocks_adjacent(free_block, curr) == 0) {

      printf("  -> Case 3: prev adjacent\n");
      prev->size = prev->size + free_block->size;
    } else {
      printf("  -> Case 4: None adjacent\n");
      if (prev == NULL) {
        free_list_head = free_block;
      } else {
        prev->next_free = free_block;
      }
      free_block->next_free = curr;
    }
  }
  return free_list_head;
}

block_header_t *get_prev_element_in_free_list(block_header_t *free_block) {
  if (free_block == NULL) return NULL;

  block_header_t *curr = free_list_head;
  if (curr == NULL) return NULL;
  while (curr != NULL && curr->next_free != free_block) {
    curr = curr->next_free;
  }

  return curr;
}

void prevent_block_from_allocation(block_header_t *block_to_remove) {
  block_header_t *prev = get_prev_element_in_free_list(block_to_remove);
  if (prev != NULL) prev->next_free = block_to_remove->next_free;
  block_to_remove->is_free = 0;
  block_to_remove->next_free = NULL;
}

block_header_t *find_free_memory(size_t size) {
  if (free_list_head == NULL) {
    return NULL;
  }
  block_header_t *prev = NULL;
  block_header_t *curr = free_list_head;
  while (curr != NULL) {
    if (curr->size >= size) {
      if (prev == NULL) {
        free_list_head = free_list_head->next_free;
      } else {
        prev->next_free = curr->next_free;
      }
      if (curr->size > size && (curr->size - size) > sizeof(block_header_t)) {
        block_header_t *remaining = NULL;
        split_block_by_required_size(curr, &remaining, size);
        printf("\n\nremaining block after split %p\n\n", remaining);
        if (remaining != NULL) add_to_sorted_free_list(remaining);
      }
      prevent_block_from_allocation(curr);
      return curr;
    } else {
      prev = curr;
      curr = curr->next_free;
    }
  }
  return NULL;
}

void *maro_malloc(size_t size) {
  if (size == 0) {
    return NULL;
  }
  size_t block_size = sizeof(block_header_t) + size;
  block_size = get_aligned_memory_block(block_size);

  void *result = NULL;

  pthread_mutex_lock(&heap_lock);

  block_header_t *free_available = find_free_memory(block_size);
  if (free_available != NULL) {
    result = free_available + 1;
    goto out;
  }
  void *heap_end = sbrk(0);
  uintptr_t addr = (uintptr_t)heap_end;
  if (addr % ALIGNMENT != 0) {
    void *padding = sbrk(ALIGNMENT - (addr % ALIGNMENT));
    if (padding == (void *)-1) {
      goto out;
    }
  }
  block_header_t *block = sbrk(block_size);
  if (block == (void *)-1) {
    goto out;
  }
  block->size = block_size;
  block->is_free = 0;
  result = block + 1;
out:
  pthread_mutex_unlock(&heap_lock);
  return result;
}

void maro_free(void *p) {
  if (p == NULL) {
    return;
  }

  // p -> [0,0,0|0,0,0,0,0]
  block_header_t *header = (block_header_t *)p - 1;

  pthread_mutex_lock(&heap_lock);

  if (header->is_free == 1) {
    goto out;
  }

  void *block_end = (char *)header + header->size;

  if (block_end == sbrk(0)) {
    printf("  -> Returning to OS\n");
    sbrk(-(header->size));
    if (sbrk(0) == block_end)
      add_to_sorted_free_list(header);
    goto out;
  }

  printf("  -> Adding to free list\n");
  add_to_sorted_free_list(header);
out:
  pthread_mutex_unlock(&heap_lock);
}

// 2->4.2->5->6

// 3->4.1

int is_adjacent_block_free(block_header_t *p, void *q) {
  printf("\n\n ADJACENT BLOCK p %p\n q %p\n %zu\n\n", p, q, p->size);
  if (p == NULL || q == NULL)
    return 0;
  int is_adjacent = are_blocks_adjacent(p, q);
  if (is_adjacent == 0)
    return 0;
  printf("\n\n block_header q is free %zu\n\n", ((block_header_t *)q)->is_free);
  if (((block_header_t *)q)->is_free == 1)
    return 1;
  return 0;
}

void *maro_realloc(void *p, size_t size) {
  if (p == NULL || size < 0) {
    return NULL;
  }
  // either p is at heap's end, or it is next to another element that's either
  // occupied or free. if it's at heap's end, then we allocate the balance size,
  // which requested - existing and merge that to p. else, we check if the
  // adjacent block is free, if yes, then merge that to p, else continue the
  // exisitng way.
  block_header_t *header = (block_header_t *)p - 1;
  size_t user_data_size = header->size - sizeof(block_header_t);
  if (user_data_size >= size) {
    printf("\nINVALID: existing is >= to required size\n");
    return NULL;
  }
  size_t required_aligned_block =
      get_aligned_memory_block(size - user_data_size);
  char *adjacent_addr = (char *)header + header->size;

  if (adjacent_addr == sbrk(0)) {
    void *block = sbrk((int)required_aligned_block);
    if (block == (void *)-1) {
      return NULL;
    }
    header->size = header->size + required_aligned_block;
    return p;

  } else if (is_adjacent_block_free(
                 header, (block_header_t *)adjacent_addr) ==
             1) {
    block_header_t *remaining = NULL;
    split_block_by_required_size(
        (block_header_t*)adjacent_addr,
        &remaining,
        required_aligned_block);
    header->size = header->size + required_aligned_block;
    if (remaining != NULL) add_to_sorted_free_list(remaining);
    prevent_block_from_allocation((block_header_t*)adjacent_addr);
    return p;
  } else {
    block_header_t *new_ptr = (block_header_t *)maro_malloc(size);
    if (new_ptr == NULL)
      return NULL;
    memcpy(new_ptr, p, user_data_size);
    maro_free(p);
    return new_ptr;
  }
}
