#include "maro_malloc.h"
#include <pthread.h>
#include <stdio.h>
#include <string.h>

// (i * 37 + id * 13) % 500 + 1

#define NUM_THREADS 8
#define ITERATIONS 1000

int does_byte_match(unsigned char *ptr, int size, char id) {
  for (int i = 0; i < size; i++) {
    if (ptr[i] != id)
      return -1;
  }
  return 0;
}

void *worker(void *arg) {
  int id = *(int *)arg;
  long failures = 0;
  for (int i = 0; i < ITERATIONS; i++) {
    int size = (i * 7 + id * 13) % 500 + 1;
    void *ptr = maro_malloc(size);
    if (ptr == NULL) {
      return (void *)NULL;
    }
    memset(ptr, (unsigned char)id, size);
    int res = does_byte_match((unsigned char *)ptr, size, id);
    if (res == -1)
      failures++;
    maro_free(ptr);
  }
  return (void *)failures;
}

int main(void) {
  pthread_t threads[NUM_THREADS];
  int ids[NUM_THREADS];
  for (int i = 0; i < NUM_THREADS; i++) {
    ids[i] = i;
    pthread_create(&threads[i], NULL, worker, &ids[i]);
  }
  long total_failures = 0;
  for (int i = 0; i < NUM_THREADS; i++) {
    void *ret;
    pthread_join(threads[i], &ret);
    total_failures += (long)ret;
  }
  printf("total failures are %ld\n", total_failures);
  return total_failures == 0 ? 0 : 1;
}
