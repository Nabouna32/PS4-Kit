// SPDX-License-Identifier: MIT
// Host tests use the actual registry, with fault injection only at pthread/allocator calls.
#include "../runtime/ps4_thread_dtors.h"
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

enum Fault { NONE, ONCE, KEY, ALLOC, SET, SET_CLEAR };
static enum Fault fault;
static atomic_int allocations;
static atomic_int key_calls;
static atomic_int setspecific_calls;

void* __real_malloc(size_t size);
void __real_free(void* value);
int __real_pthread_once(pthread_once_t* once, void (*init)(void));
int __real_pthread_key_create(pthread_key_t* key, void (*dtor)(void*));
int __real_pthread_setspecific(pthread_key_t key, const void* value);

void* __wrap_malloc(size_t size)
{
    if (fault == ALLOC)
        return NULL;
    void* value = __real_malloc(size);
    if (value)
        ++allocations;
    return value;
}

void __wrap_free(void* value)
{
    if (value)
        --allocations;
    __real_free(value);
}

int __wrap_pthread_once(pthread_once_t* once, void (*init)(void))
{
    return fault == ONCE ? EINVAL : __real_pthread_once(once, init);
}

int __wrap_pthread_key_create(pthread_key_t* key, void (*dtor)(void*))
{
    ++key_calls;
    return fault == KEY ? EAGAIN : __real_pthread_key_create(key, dtor);
}

int __wrap_pthread_setspecific(pthread_key_t key, const void* value)
{
    const int call = ++setspecific_calls;
    if (fault == SET || (fault == SET_CLEAR && call == 4))
        return ENOMEM;
    return __real_pthread_setspecific(key, value);
}

struct Result {
    int count;
    int order[8];
};

struct Entry {
    struct Result* result;
    int value;
    struct Entry* reentrant;
};

static void record(void* data)
{
    struct Entry* entry = data;
    assert(entry->result->count < 8);
    entry->result->order[entry->result->count++] = entry->value;
}

static void record_and_register(void* data)
{
    struct Entry* entry = data;
    record(data);
    if (entry->reentrant)
        assert(ps4_kit_register_thread_dtor(record_and_register, entry->reentrant) == 0);
}

struct Work {
    struct Result result;
    struct Entry entries[8];
};

static void init_work(struct Work* work)
{
    memset(work, 0, sizeof(*work));
    for (int i = 0; i < 8; ++i)
        work->entries[i] = (struct Entry){&work->result, i + 1, NULL};
}

static void* normal_worker(void* data)
{
    struct Work* work = data;
    assert(ps4_kit_register_thread_dtor(record, &work->entries[0]) == 0);
    assert(ps4_kit_register_thread_dtor(record, &work->entries[1]) == 0);
    return NULL;
}

static void* reentrant_worker(void* data)
{
    struct Work* work = data;
    assert(ps4_kit_register_thread_dtor(record, &work->entries[0]) == 0);
    assert(ps4_kit_register_thread_dtor(record_and_register, &work->entries[1]) == 0);
    return NULL;
}

static void* pthread_exit_worker(void* data)
{
    struct Work* work = data;
    assert(ps4_kit_register_thread_dtor(record, &work->entries[0]) == 0);
    assert(ps4_kit_register_thread_dtor(record, &work->entries[1]) == 0);
    pthread_exit(NULL);
    return NULL;
}

static void* failure_worker(void* data)
{
    struct Work* work = data;
    enum Fault selected = fault;
    if (selected == SET) {
        fault = NONE;
        assert(ps4_kit_register_thread_dtor(record, &work->entries[0]) == 0);
        fault = SET;
        assert(ps4_kit_register_thread_dtor(record, &work->entries[1]) != 0);
        assert(allocations == 1);
    } else {
        assert(ps4_kit_register_thread_dtor(record, &work->entries[0]) != 0);
        assert(allocations == 0);
        if (selected == KEY) {
            assert(ps4_kit_register_thread_dtor(record, &work->entries[1]) != 0);
            assert(key_calls == 1);
        }
    }
    fault = NONE;
    return NULL;
}

static void assert_order(const struct Work* work, const int* expected, int count)
{
    assert(work->result.count == count);
    for (int i = 0; i < count; ++i)
        assert(work->result.order[i] == expected[i]);
}

int main(int argc, char** argv)
{
    assert(argc == 2);
    struct Work first, second;
    init_work(&first);
    init_work(&second);
    pthread_t thread;

    if (strcmp(argv[1], "normal") == 0) {
        pthread_t other;
        assert(ps4_kit_register_thread_dtor(NULL, NULL) != 0);
        assert(pthread_create(&thread, NULL, normal_worker, &first) == 0);
        assert(pthread_create(&other, NULL, normal_worker, &second) == 0);
        assert(pthread_join(thread, NULL) == 0);
        assert(pthread_join(other, NULL) == 0);
        const int expected[] = {2, 1};
        assert_order(&first, expected, 2);
        assert_order(&second, expected, 2);
        assert(key_calls == 1);
    } else if (strcmp(argv[1], "reentrant") == 0) {
        for (int i = 1; i < 6; ++i)
            first.entries[i].reentrant = &first.entries[i + 1];
        assert(pthread_create(&thread, NULL, reentrant_worker, &first) == 0);
        assert(pthread_join(thread, NULL) == 0);
        const int expected[] = {2, 3, 4, 5, 6, 7, 1};
        assert_order(&first, expected, 7);
        assert(key_calls == 1);
    } else if (strcmp(argv[1], "reentrant-set-clear") == 0) {
        first.entries[1].reentrant = &first.entries[2];
        fault = SET_CLEAR;
        assert(pthread_create(&thread, NULL, reentrant_worker, &first) == 0);
        assert(pthread_join(thread, NULL) == 0);
        const int expected[] = {2, 3, 1};
        assert_order(&first, expected, 3);
        assert(setspecific_calls == 4);
        assert(key_calls == 1);
    } else if (strcmp(argv[1], "pthread-exit") == 0) {
        assert(pthread_create(&thread, NULL, pthread_exit_worker, &first) == 0);
        assert(pthread_join(thread, NULL) == 0);
        const int expected[] = {2, 1};
        assert_order(&first, expected, 2);
        assert(key_calls == 1);
    } else {
        if (strcmp(argv[1], "once") == 0) fault = ONCE;
        else if (strcmp(argv[1], "key") == 0) fault = KEY;
        else if (strcmp(argv[1], "alloc") == 0) fault = ALLOC;
        else if (strcmp(argv[1], "set") == 0) fault = SET;
        else abort();
        enum Fault selected = fault;
        assert(pthread_create(&thread, NULL, failure_worker, &first) == 0);
        assert(pthread_join(thread, NULL) == 0);
        assert(first.result.count == (selected == SET ? 1 : 0));
        if (selected == SET)
            assert(first.result.order[0] == 1);
    }
    assert(allocations == 0);
    return 0;
}
