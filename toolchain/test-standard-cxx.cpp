// SPDX-License-Identifier: MIT
// Vérifier les API standard qui remplacent les extensions C++ historiques.
#include <limits.h>
#include <locale.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>

#include <algorithm>
#include <array>
#include <deque>
#include <filesystem>
#include <forward_list>
#include <functional>
#include <list>
#include <map>
#include <memory_resource>
#include <regex>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#if __cplusplus >= 202002L
#include <coroutine>
#include <exception>

struct Completion {
    struct promise_type {
        Completion get_return_object() noexcept { return {}; }
        std::suspend_never initial_suspend() noexcept { return {}; }
        std::suspend_never final_suspend() noexcept { return {}; }
        void return_void() noexcept {}
        void unhandled_exception() noexcept { std::terminate(); }
    };
};

static Completion complete(bool& done)
{
    done = true;
    co_return;
}
#endif

int main(int argc, char** argv)
{
    static_assert(CHAR_BIT == 8 && sizeof(uint64_t) == 8);
#ifdef __ORBIS__
    static_assert(sizeof(wchar_t) == 2);
#endif
    std::array<unsigned char, 16384> storage{};
    std::pmr::monotonic_buffer_resource pool(storage.data(), storage.size(),
                                              std::pmr::null_memory_resource());
    auto* previous = std::pmr::set_default_resource(&pool);
    const bool selected = std::pmr::get_default_resource() == &pool;
    if (std::pmr::set_default_resource(previous) != &pool || !selected) return 1;
    auto* heap = std::pmr::new_delete_resource();
    void* memory = heap->allocate(32);
    heap->deallocate(memory, 32);
    std::pmr::vector<int> values({1, 2, 3}, &pool);
    std::pmr::string text("media/video.mp4", &pool);
    std::pmr::map<int, int> counts(&pool);
    std::pmr::set<int> keys(&pool);
    std::pmr::unordered_map<int, int> lookup(&pool);
    std::pmr::unordered_set<int> unique(&pool);
    std::pmr::forward_list<int> forward(&pool);
    std::pmr::list<int> ordered(&pool);
    std::pmr::deque<int> queue(&pool);
    std::pmr::cmatch matches(&pool);
    for (int value : values) {
        counts[value]++;
        keys.insert(value);
        lookup[value] = value;
        unique.insert(value);
        forward.push_front(value);
        ordered.push_back(value);
        queue.push_back(value);
    }
    if (counts.size() != 3 || keys.size() != 3 || lookup.at(3) != 3 ||
        unique.size() != 3 || forward.front() != 3 || ordered.front() != 1 ||
        queue.back() != 3 || matches.get_allocator().resource() != &pool) return 2;
    constexpr char needle[] = "video";
    auto searcher = std::default_searcher(needle, needle + sizeof(needle) - 1);
    if (std::search(text.begin(), text.end(), searcher) != text.begin() + 6) return 3;
    auto bm = std::boyer_moore_searcher(needle, needle + sizeof(needle) - 1);
    auto bmh = std::boyer_moore_horspool_searcher(needle, needle + sizeof(needle) - 1);
    if (std::search(text.begin(), text.end(), bm) != text.begin() + 6 ||
        std::search(text.begin(), text.end(), bmh) != text.begin() + 6) return 3;
    std::function<int(int)> increment = [](int x) { return x + 1; };
    if (increment(1) != 2) return 4;
    std::filesystem::path path(text.c_str());
    if (path.extension() != ".mp4") return 5;
    if (argc != 2) return 6;
    std::error_code error;
    auto size = std::filesystem::file_size(argv[1], error);
    if (error || size != 5) return 7;
#if __cplusplus >= 202002L
    bool done = false;
    complete(done);
    if (!done) return 8;
#endif
    return 0;
}
