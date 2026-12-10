CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -g -pthread
LDFLAGS = -pthread

# Source files
SOURCES = maro_malloc.c
TEST_SOURCES = test_maro_malloc.c munit.c
THREAD_TEST_SOURCES = test_thread_safety.c
OBJECTS = $(SOURCES:.c=.o)
TEST_OBJECTS = $(TEST_SOURCES:.c=.o)
THREAD_OBJECTS = $(THREAD_TEST_SOURCES:.c=.o)

#Targets
TEST_EXECUTABLE = test_maro_malloc
THREAD_EXECUTABLE = test_thread_safety

.PHONY: all test test-threads clean check

all: $(TEST_EXECUTABLE) $(THREAD_EXECUTABLE)

$(TEST_EXECUTABLE): $(OBJECTS) $(TEST_OBJECTS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(THREAD_EXECUTABLE): $(OBJECTS) $(THREAD_OBJECTS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

test: $(TEST_EXECUTABLE)
	./$(TEST_EXECUTABLE)

test-threads: ${THREAD_EXECUTABLE}
	./${THREAD_EXECUTABLE} > /dev/null

clean:
	rm -f $(OBJECTS) $(TEST_OBJECTS) $(TEST_EXECUTABLE) $(THREAD_OBJECTS) $(THREAD_EXECUTABLE)

check: test test-threads
