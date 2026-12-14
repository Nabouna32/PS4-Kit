// SPDX-License-Identifier: MIT
// Host tests use the actual registry, with fault injection only at pthread/allocator calls.
#include "../runtime/ps4_thread_dtors.h"
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

enum Fault { NONE, ONCE, KEY, ALLOC, SET };
static enum Fault fault;
static atomic_int allocations;
static atomic_int key_calls;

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
    return fault == SET ? ENOMEM : __real_pthread_setspecific(key, value);
}

struct Result {
    int count;
    int order[2];
};

struct Entry {
    struct Result* result;
    int value;
};

static void record(void* data)
{
    struct Entry* entry = data;
    assert(entry->result->count < 2);
    entry->result->order[entry->result->count++] = entry->value;
}

struct Work {
    struct Result result;
    struct Entry entries[2];
};

static void init_work(struct Work* work)
{
    memset(work, 0, sizeof(*work));
    work->entries[0] = (struct Entry){&work->result, 1};
    work->entries[1] = (struct Entry){&work->result, 2};
}

static void* normal_worker(void* data)
{
    struct Work* work = data;
    assert(ps4_kit_register_thread_dtor(record, &work->entries[0]) == 0);
    assert(ps4_kit_register_thread_dtor(record, &work->entries[1]) == 0);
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

int main(int argc, char** argv)
{
    assert(argc == 2);
    struct Work first, second;
    init_work(&first);
    init_work(&second);
    pthread_t a, b;
    if (strcmp(argv[1], "normal") == 0) {
        assert(ps4_kit_register_thread_dtor(NULL, NULL) != 0);
        assert(pthread_create(&a, NULL, normal_worker, &first) == 0);
        assert(pthread_create(&b, NULL, normal_worker, &second) == 0);
        assert(pthread_join(a, NULL) == 0);
        assert(pthread_join(b, NULL) == 0);
        assert(first.result.count == 2 && second.result.count == 2);
        assert(first.result.order[0] == 2 && first.result.order[1] == 1);
        assert(second.result.order[0] == 2 && second.result.order[1] == 1);
        assert(key_calls == 1);
    } else {
        if (strcmp(argv[1], "once") == 0) fault = ONCE;
        else if (strcmp(argv[1], "key") == 0) fault = KEY;
        else if (strcmp(argv[1], "alloc") == 0) fault = ALLOC;
        else if (strcmp(argv[1], "set") == 0) fault = SET;
        else abort();
        enum Fault selected = fault;
        assert(pthread_create(&a, NULL, failure_worker, &first) == 0);
        assert(pthread_join(a, NULL) == 0);
        assert(first.result.count == (selected == SET ? 1 : 0));
        if (selected == SET)
            assert(first.result.order[0] == 1);
    }
    assert(allocations == 0);
    return 0;
}
