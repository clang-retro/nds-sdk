// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2026 clang-retro contributors
//
// C++26 test of the C++ library (libc++): ranges, std::format and
// std::print, coroutines, exceptions and RTTI, some C++26 language and
// library features. Each check prints a
// line; the program prints "PASS" and returns 0 if all checks are correct,
// or else prints "FAIL" and returns 1.
//
//   clang++ --config=nds-arm9.cfg -std=c++26 -Os cxx26.cpp \
//     -Wl,--wrap=_exit -o cxx26.elf
//   ndspack.py cxx26.elf -o cxx26.nds
//
// The output goes to the bottom screen and to the RAM log of ndslog.h,
// which tools/nds-run reads.

#include <algorithm>
#include <coroutine>
#include <exception>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <print>
#include <random>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <typeinfo>
#include <vector>

#include <nds.h>
#include <ndslog.h>

namespace {

int failures = 0;

/// Prints the result of one check and counts the failures.
void check(const char *name, bool ok) {
  std::println("{:<28} {}", name, ok ? "ok" : "WRONG");
  if (!ok)
    ++failures;
}

/// A minimal generator coroutine: co_yield gives the values of a range.
template <class T> class Generator {
public:
  struct promise_type {
    T value{};
    Generator get_return_object() {
      return Generator(std::coroutine_handle<promise_type>::from_promise(*this));
    }
    std::suspend_always initial_suspend() noexcept { return {}; }
    std::suspend_always final_suspend() noexcept { return {}; }
    std::suspend_always yield_value(T v) noexcept {
      value = v;
      return {};
    }
    void return_void() noexcept {}
    void unhandled_exception() { throw; }
  };

  /// Takes ownership of the coroutine frame.
  explicit Generator(std::coroutine_handle<promise_type> h) : handle(h) {}
  Generator(Generator &&o) noexcept : handle(std::exchange(o.handle, {})) {}
  /// Destroys the coroutine frame.
  ~Generator() {
    if (handle)
      handle.destroy();
  }

  /// Resumes the coroutine; returns the next value, or nothing at the end.
  std::optional<T> next() {
    handle.resume();
    if (handle.done())
      return std::nullopt;
    return handle.promise().value;
  }

private:
  std::coroutine_handle<promise_type> handle;
};

/// Yields the Fibonacci numbers below LIMIT.
Generator<long> fibonacci(long limit) {
  long a = 0, b = 1;
  while (a < limit) {
    co_yield a;
    a = std::exchange(b, a + b);
  }
}

/// Returns the first element of a pack (C++26 pack indexing).
template <class... Ts> constexpr auto first(Ts... ts) { return ts...[0]; }

struct Shape {
  virtual ~Shape() = default;
  virtual int sides() const = 0;
};
struct Square : Shape {
  int sides() const override { return 4; }
};

/// An exception type of our own, to test catch by base class.
struct RetroError : std::runtime_error {
  int code;
  RetroError(const char *what, int c) : std::runtime_error(what), code(c) {}
};

/// Throws through a frame with a destructor to run.
int thrower(int &cleaned) {
  struct Guard {
    int &c;
    ~Guard() { ++c; }
  } g{cleaned};
  throw RetroError("retro", 42);
}

// C++26: a deleted function with a reason.
void old_api() = delete("use the new API");

} // namespace

int main() {
  consoleDemoInit();
  ndslog_init();

  // Ranges: views, ranges::to (C++23), views::concat and views::indices
  // (C++26).
  auto squares = std::views::iota(1, 11) |
                 std::views::filter([](int i) { return i % 2 == 0; }) |
                 std::views::transform([](int i) { return i * i; }) |
                 std::ranges::to<std::vector>();
  check("ranges pipeline", squares == std::vector{4, 16, 36, 64, 100});
  std::vector<int> a{1, 2}, b{3, 4};
  auto joined = std::views::concat(a, b) | std::ranges::to<std::vector>();
  check("views::concat", joined == std::vector{1, 2, 3, 4});
  int sum = 0;
  for (auto i : std::views::indices(5))
    sum += i;
  check("views::indices", sum == 10);
  std::vector<std::string> words{"NDS", "NTR", "TWL"};
  std::string zipped;
  for (auto [i, w] : std::views::enumerate(words))
    zipped += std::format("{}{}", i, w);
  check("views::enumerate", zipped == "0NDS1NTR2TWL");

  // std::format.
  check("format", std::format("{:>6}|{:#x}|{:.3f}", "arm7", 68000, 3.14159) ==
                      "  arm7|0x109a0|3.142");
  check("format ranges", std::format("{}", std::vector{1, 2, 3}) == "[1, 2, 3]");
  std::map<std::string, int> m{{"nds", 2004}, {"ntr", 2003}};
  check("format map", std::format("{}", m) == R"({"nds": 2004, "ntr": 2003})");

  // Coroutines.
  Generator<long> fib = fibonacci(100);
  std::vector<long> f;
  while (auto v = fib.next())
    f.push_back(*v);
  check("coroutine generator", f.size() == 12 && f.back() == 89);

  // Exceptions: unwinding with destructors, catch by base class, rethrow,
  // exception_ptr and the library's own exceptions.
  int cleaned = 0;
  int code = 0;
  try {
    thrower(cleaned);
  } catch (const std::exception &e) {
    if (auto *r = dynamic_cast<const RetroError *>(&e))
      code = r->code;
  }
  check("throw and catch", code == 42 && cleaned == 1);
  std::exception_ptr ep;
  try {
    try {
      (void)std::vector<int>{}.at(3);
    } catch (...) {
      ep = std::current_exception();
      throw;
    }
  } catch (const std::out_of_range &) {
    code = 7;
  }
  bool rethrown = false;
  try {
    std::rethrow_exception(ep);
  } catch (const std::out_of_range &) {
    rethrown = true;
  }
  check("rethrow and exception_ptr", code == 7 && rethrown);
  bool bad = false;
  try {
    (void)std::stoi("not a number");
  } catch (const std::invalid_argument &) {
    bad = true;
  }
  check("library exception", bad);

  // RTTI.
  std::unique_ptr<Shape> s = std::make_unique<Square>();
  Shape &shape = *s;
  check("typeid and dynamic_cast",
        typeid(shape) == typeid(Square) && dynamic_cast<Square *>(&shape) &&
            shape.sides() == 4);

  // C++26 library: span::at, saturation arithmetic, function_ref.
  int arr[] = {10, 20, 30};
  std::span<int> sp(arr);
  bool caught = false;
  try {
    (void)sp.at(3);
  } catch (const std::out_of_range &) {
    caught = true;
  }
  check("span::at", sp.at(1) == 20 && caught);
  check("saturation arithmetic",
        std::saturating_add<short>(32000, 1000) == 32767 &&
            std::saturating_sub<unsigned char>(3, 5) == 0);
  auto twice = [](int x) { return 2 * x; };
  std::function_ref<int(int)> fr = twice;
  check("function_ref", fr(21) == 42);

  // C++26 language: pack indexing, the _ placeholder, constexpr placement
  // new, structured binding declaration as a condition.
  check("pack indexing", first(68000, 'x', 1.0) == 68000);
  auto _ = 1;
  auto _ = 2; // A second _ is allowed in C++26.
  constexpr int cpn = [] {
    std::allocator<int> al;
    int *p = al.allocate(1);
    ::new (static_cast<void *>(p)) int(26);
    int v = *p;
    al.deallocate(p, 1);
    return v;
  }();
  check("constexpr placement new", cpn == 26);
  struct Pair {
    int x, y;
    explicit operator bool() const { return x != y; }
  };
  bool cond = false;
  if (auto [x, y] = Pair{1, 2})
    cond = x + y == 3;
  check("structured binding cond", cond);

  std::mt19937 gen(2001);
  std::uniform_int_distribution<int> die(1, 6);
  int roll = die(gen);
  check("random distribution", roll >= 1 && roll <= 6);

  std::println("{}", failures ? "FAIL" : "PASS");
  return failures ? 1 : 0;
}
