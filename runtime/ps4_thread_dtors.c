// SPDX-License-Identifier: MIT
// Extracted from the kit's pthread-based destructor registry.
#include "ps4_thread_dtors.h"

#include <pthread.h>
#include <stdlib.h>

struct ThreadDtor {
    void (*dtor)(void*);
    void* object;
    struct ThreadDtor* next;
};

static pthread_key_t thread_dtor_key;
static pthread_once_t thread_dtor_once = PTHREAD_ONCE_INIT;
static int thread_dtor_key_error;

static void run_thread_dtors(void* value)
{
    struct ThreadDtor* head = value;
    while (head) {
        struct ThreadDtor* next = head->next;
        head->dtor(head->object);
        free(head);
        head = next;
    }
}

static void create_thread_dtor_key(void)
{
    thread_dtor_key_error = pthread_key_create(&thread_dtor_key, run_thread_dtors);
}

int ps4_kit_register_thread_dtor(void (*dtor)(void*), void* object)
{
    if (!dtor || pthread_once(&thread_dtor_once, create_thread_dtor_key) != 0 ||
        thread_dtor_key_error != 0)
        return -1;

    struct ThreadDtor* entry = malloc(sizeof(*entry));
    if (!entry)
        return -1;
    entry->dtor = dtor;
    entry->object = object;
    entry->next = pthread_getspecific(thread_dtor_key);
    if (pthread_setspecific(thread_dtor_key, entry) != 0) {
        free(entry);
        return -1;
    }
    return 0;
}
