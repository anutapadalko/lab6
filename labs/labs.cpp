// build: g++ -std=c++20 -O2 -pthread scheme7_coroutine.cpp -o scheme7_coroutine
// run:   ./scheme7_coroutine

#include <iostream>
#include <coroutine>
#include <utility>
#include <syncstream>
#include <string>
#include <random>
#include <cmath>
#include <limits>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

using namespace std;

template <typename T>
struct RandomGeneratorTask;

struct RNGCheckAwaitable;
template <typename T>
struct RNGPromise;

struct RNGCheckAwaitable {
    int prev_val;
    int current_val;

    RNGCheckAwaitable(int prev, int current)
        : prev_val(prev), current_val(current) {
    }

    bool await_ready() const noexcept {
        if (prev_val == numeric_limits<int>::max()) {
            return true;
        }

        int difference = abs(current_val - prev_val);
        osyncstream(cout)
            << "  [Awaitable] Перевірка: |" << current_val << " - " << prev_val
            << "| = " << difference << ".\n";

        if (difference < 16) {
            osyncstream(cout) << "  [Awaitable] Різниця < 16. Завдання має зупинитися.\n";
            return false;
        }

        return true;
    }

    void await_suspend(std::coroutine_handle<> generic_handle) const noexcept;

    void await_resume() const noexcept {
        osyncstream(cout) << "  [Awaitable] await_resume: Продовжуємо генерацію.\n";
    }
};

template <typename T>
struct RNGPromise {
    T value;
    bool is_stopped = false;
    std::coroutine_handle<> continuation;

    RandomGeneratorTask<T> get_return_object();

    std::suspend_always initial_suspend() noexcept { return {}; }
    std::suspend_always final_suspend() noexcept { return {}; }
    void return_void() {}
    void unhandled_exception() { throw; }

    std::suspend_always yield_value(T v) {
        value = v;
        return {};
    }

    template <typename PrevType, typename CurrentType>
    RNGCheckAwaitable await_transform(pair<PrevType, CurrentType>&& check_data);
};

void RNGCheckAwaitable::await_suspend(std::coroutine_handle<> generic_handle) const noexcept {
    osyncstream(cout) << "  [Awaitable] await_suspend: Сопрограма зупинена через умову.\n";

    using PromiseHandle = std::coroutine_handle<RNGPromise<int>>;
    PromiseHandle promise_handle = PromiseHandle::from_address(generic_handle.address());

    promise_handle.promise().is_stopped = true;
}

template <typename T>
template <typename PrevType, typename CurrentType>
RNGCheckAwaitable RNGPromise<T>::await_transform(pair<PrevType, CurrentType>&& check_data) {
    osyncstream(cout) << "  [Promise] await_transform: Підстановка RNGCheckAwaitable.\n";
    return RNGCheckAwaitable(check_data.first, check_data.second);
}

template <typename T>
RandomGeneratorTask<T> RNGPromise<T>::get_return_object() {
    return RandomGeneratorTask<T>{std::coroutine_handle<RNGPromise<T>>::from_promise(*this)};
}

template <typename T>
struct RandomGeneratorTask {
    using promise_type = RNGPromise<T>;
    std::coroutine_handle<promise_type> handle_;

    RandomGeneratorTask(std::coroutine_handle<promise_type> h) : handle_(h) {}
    RandomGeneratorTask(const RandomGeneratorTask&) = delete;
    RandomGeneratorTask(RandomGeneratorTask&& other) noexcept : handle_(std::exchange(other.handle_, {})) {}
    ~RandomGeneratorTask() { if (handle_) handle_.destroy(); }

    T next() {
        if (!handle_ || handle_.done() || handle_.promise().is_stopped) return -1;

        handle_.resume();

        if (handle_.done() || handle_.promise().is_stopped) {
            return -1;
        }
        return handle_.promise().value;
    }

    bool done() const { return !handle_ || handle_.done() || handle_.promise().is_stopped; }
};

RandomGeneratorTask<int> random_sequence_generator() {
    osyncstream(cout) << "-> Генератор розпочав роботу.\n";

    random_device rd;
    mt19937 gen(rd());
    uniform_int_distribution<> distrib(1, 256);

    int prev_val = numeric_limits<int>::max();
    int current_val;

    while (true) {
        current_val = distrib(gen);

        osyncstream(cout) << "  [Coroutine] Перехід до перевірки.\n";
        co_await make_pair(prev_val, current_val);

        co_yield current_val;

        prev_val = current_val;
    }
}

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(65001);
#endif
    osyncstream(cout) << "--- Запуск Генератора Випадкових Чисел ---\n";
    osyncstream(cout) << "Умова зупинки: |Поточне - Попереднє| < 16.\n";

    auto generator = random_sequence_generator();
    int generated_val;

    while (!generator.done()) {
        generated_val = generator.next();

        if (generated_val != -1) {
            osyncstream(cout) << "   [MAIN] Згенеровано: " << generated_val << "\n";
        }
        else {
            break;
        }
    }

    osyncstream(cout) << "--- Генерація завершена. ---\n";
    return 0;
}