// SPDX-License-Identifier: MIT
#include <event2/event.h>
#include <event2/buffer.h>
#include <event2/bufferevent.h>
#include <event2/thread.h>
#include <event2/http.h>
#include <event2/dns.h>
#include <event2/util.h>
#include <event2/event-config.h>

#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <netinet/in.h>
#include <sys/socket.h>

static const char payload[] = "kit-event-loop\n";

struct State {
    struct event_base *base;
    unsigned calls;
    int success;
};

static void timeout_cb(evutil_socket_t fd, short what, void *data)
{
    (void)fd; (void)what;
    struct State *state = (struct State *)data;
    state->success = 0;
    event_base_loopbreak(state->base);
}

static struct event *guard(struct State *state)
{
    struct timeval limit = {2, 0};
    struct event *timer = evtimer_new(state->base, timeout_cb, state);
    assert(timer && evtimer_add(timer, &limit) == 0);
    return timer;
}

static void timer_cb(evutil_socket_t fd, short what, void *data)
{
    (void)fd;
    assert(what & EV_TIMEOUT);
    struct State *state = (struct State *)data;
    ++state->calls;
    state->success = 1;
    event_base_loopbreak(state->base);
}

static struct event_base *backend(const char *method)
{
    struct event_config *config = event_config_new();
    assert(config);
    const char **supported = event_get_supported_methods();
    int found = 0;
    for (; *supported; ++supported) {
        if (!strcmp(*supported, method)) found = 1;
        else assert(event_config_avoid_method(config, *supported) == 0);
    }
    assert(found);
    struct event_base *base = event_base_new_with_config(config);
    event_config_free(config);
    assert(base && strcmp(event_base_get_method(base), method) == 0);
    return base;
}

static void test_timer(const char *method)
{
    struct State state = {backend(method), 0, 0};
    assert(evthread_make_base_notifiable(state.base) == 0);
    struct timeval immediate = {0, 0};
    struct event *watchdog = guard(&state);
    struct event *timer = evtimer_new(state.base, timer_cb, &state);
    assert(timer);
    assert(evtimer_add(timer, &immediate) == 0);
    assert(event_del(timer) == 0); // cancellation must not deliver
    assert(evtimer_add(timer, &immediate) == 0);
    assert(event_base_dispatch(state.base) == 0);
    assert(state.success && state.calls == 1 && !event_pending(timer, EV_TIMEOUT, NULL));
    event_free(timer); event_free(watchdog); event_base_free(state.base);
}

static void test_buffer(void)
{
    struct evbuffer *buffer = evbuffer_new();
    assert(buffer);
    assert(evbuffer_add(buffer, "cd", 2) == 0);
    assert(evbuffer_prepend(buffer, "ab", 2) == 0);
    char out[5] = {0};
    assert(evbuffer_get_length(buffer) == 4);
    assert(evbuffer_copyout(buffer, out, 4) == 4 && !strcmp(out, "abcd"));
    assert(evbuffer_drain(buffer, 2) == 0);
    assert(evbuffer_remove(buffer, out, 2) == 2 && !memcmp(out, "cd", 2));
    assert(evbuffer_get_length(buffer) == 0);
    evbuffer_free(buffer);
}

static void pair_reader(struct bufferevent *bev, void *data)
{
    struct State *state = (struct State *)data;
    char out[sizeof(payload)] = {0};
    const size_t size = bufferevent_read(bev, out, sizeof(out));
    if (size == sizeof(payload) - 1 && !memcmp(out, payload, size)) {
        ++state->calls;
        state->success = 1;
    }
    event_base_loopbreak(state->base);
}

static void test_pair(const char *method)
{
    struct State state = {backend(method), 0, 0};
    struct event *watchdog = guard(&state);
    struct bufferevent *pair[2] = {NULL, NULL};
    assert(bufferevent_pair_new(state.base, BEV_OPT_DEFER_CALLBACKS, pair) == 0);
    bufferevent_setcb(pair[1], pair_reader, NULL, NULL, &state);
    assert(bufferevent_enable(pair[0], EV_WRITE) == 0);
    assert(bufferevent_enable(pair[1], EV_READ) == 0);
    assert(bufferevent_write(pair[0], payload, sizeof(payload) - 1) == 0);
    assert(event_base_dispatch(state.base) == 0);
    assert(state.success && state.calls == 1);
    bufferevent_free(pair[0]); bufferevent_free(pair[1]);
    event_free(watchdog); event_base_free(state.base);
}

static void http_server(struct evhttp_request *request, void *data)
{
    struct State *state = (struct State *)data;
    ++state->calls;
    assert(evhttp_request_get_command(request) == EVHTTP_REQ_GET);
    assert(!strcmp(evhttp_request_get_uri(request), "/kit"));
    struct evbuffer *body = evbuffer_new();
    assert(body && evbuffer_add(body, payload, sizeof(payload) - 1) == 0);
    evhttp_send_reply(request, 200, "OK", body);
    evbuffer_free(body);
}

static void http_client(struct evhttp_request *request, void *data)
{
    struct State *state = (struct State *)data;
    char out[sizeof(payload)] = {0};
    if (request && evhttp_request_get_response_code(request) == 200) {
        struct evbuffer *body = evhttp_request_get_input_buffer(request);
        if (evbuffer_remove(body, out, sizeof(out)) == (int)sizeof(payload) - 1 &&
            !memcmp(out, payload, sizeof(payload) - 1) && evbuffer_get_length(body) == 0) {
            state->success = 1;
            ++state->calls;
        }
    }
    event_base_loopbreak(state->base);
}

static void test_http(const char *method)
{
    struct State state = {backend(method), 0, 0};
    struct event *watchdog = guard(&state);
    struct evhttp *server = evhttp_new(state.base);
    assert(server && evhttp_set_cb(server, "/kit", http_server, &state) == 0);
    // Loopback only, ephemeral port; no LAN connection.
    struct evhttp_bound_socket *bound = evhttp_bind_socket_with_handle(server, "127.0.0.1", 0);
    assert(bound);
    struct sockaddr_in local;
    memset(&local, 0, sizeof(local));
    socklen_t len = sizeof(local);
    assert(getsockname(evhttp_bound_socket_get_fd(bound), (struct sockaddr *)&local, &len) == 0);
    assert(local.sin_port && local.sin_addr.s_addr == htonl(INADDR_LOOPBACK));
    struct evhttp_connection *connection = evhttp_connection_base_new(
        state.base, NULL, "127.0.0.1", ntohs(local.sin_port));
    assert(connection);
    struct evhttp_request *request = evhttp_request_new(http_client, &state);
    assert(request && evhttp_make_request(connection, request, EVHTTP_REQ_GET, "/kit") == 0);
    assert(event_base_dispatch(state.base) == 0);
    assert(state.success && state.calls == 2);
    evhttp_connection_free(connection);
    evhttp_free(server);
    event_free(watchdog);
    // No implicit resolver config or nameserver: allocate/free the actual DNS API.
    struct evdns_base *dns = evdns_base_new(state.base, 0);
    assert(dns);
    evdns_base_free(dns, 0);
    event_base_free(state.base);
}

int main(void)
{
    assert(event_get_version_number() == 0x02010d00);
    assert(evthread_use_pthreads() == 0);
    assert(evutil_secure_rng_init() == 0);
    uint8_t bytes[32];
    evutil_secure_rng_get_bytes(bytes, sizeof(bytes));
    assert(evutil_make_socket_nonblocking(-1) < 0);
    assert(evutil_make_socket_closeonexec(-1) < 0);
    test_buffer();
#if defined(EVENT__HAVE_POLL)
    test_timer("poll"); test_pair("poll"); test_http("poll");
#endif
#if defined(EVENT__HAVE_SELECT)
    test_timer("select"); test_pair("select"); test_http("select");
#endif
    libevent_global_shutdown();
    return 0;
}
