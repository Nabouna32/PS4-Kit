// SPDX-License-Identifier: MIT
#ifndef PS4_THREAD_DTORS_H
#define PS4_THREAD_DTORS_H

#ifdef __cplusplus
extern "C" {
#endif

// Register a destructor for the current thread. Zero means success.
int ps4_kit_register_thread_dtor(void (*dtor)(void*), void* object);

#ifdef __cplusplus
}
#endif
#endif
