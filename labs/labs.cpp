#include <coroutine>
#include <iostream>
#include <random>
#include <syncstream>

using namespace std;

struct RandomAwaiter {
    int value;

    bool await_ready() const noexcept { return false; }

    void await_suspend(std::coroutine_handle<> h) {
        static random_device rd;
        static mt19937 gen(rd());
        static uniform_int_distribution<int> dist(1, 256);
        value = dist(gen);
    }

    int await_resume() const noexcept {
        return value;
    }
};

struct Generator {
    struct promise_type {
        int prev = -1;
        int current = -1;

        Generator get_return_object() {
            return Generator{
                std::coroutine_handle<promise_type>::from_promise(*this)};
        }

        std::suspend_always initial_suspend() noexcept { return {}; }
        std::suspend_always final_suspend() noexcept { return {}; }
        void return_void() {}
        void unhandled_exception() { std::terminate(); }

        std::suspend_always yield_value(int v) noexcept {
            current = v;
            return {};
        }
    };

    std::coroutine_handle<promise_type> h;

    ~Generator() {
        if (h) h.destroy();
    }

    bool next() {
        auto& p = h.promise();

        if (p.prev != -1 && abs(p.current - p.prev) < 16)
            return false;

        h.resume();

        if (p.prev != -1 && abs(p.current - p.prev) < 16)
            return false;

        p.prev = p.current;
        return true;
    }

    int value() const { return h.promise().current; }
};

Generator random_sequence() {
    while (true) {
        RandomAwaiter aw;
        int v = co_await aw;
        co_yield v;
    }
}

int main() {
    osyncstream(cout) << "Sequence generation started.\n";

    Generator g = random_sequence();

    while (g.next()) {
        osyncstream(cout) << "Generated: " << g.value() << "\n";
    }

    osyncstream(cout) << "Stopping condition reached. Goodbye!\n";
}
