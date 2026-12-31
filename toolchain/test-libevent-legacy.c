// SPDX-License-Identifier: MIT
#include <event2/event.h>
#include <event2/buffer.h>
#include <event2/http.h>
#include <assert.h>

int main(void)
{
    struct event_base *base = event_base_new();
    assert(base);
    struct evbuffer *buffer = evbuffer_new();
    assert(buffer && evbuffer_add(buffer, "kit", 3) == 0);
    assert(evbuffer_get_length(buffer) == 3);
    struct evhttp *http = evhttp_new(base);
    assert(http);
    evhttp_free(http);
    evbuffer_free(buffer);
    event_base_free(base);
    libevent_global_shutdown();
    return 0;
}
