#include <array>
#include <barrier>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <thread>
#include <vector>

#define HIPSYCL_LIBKERNEL_COMPILER_SUPPORTS_HOST 1
#define ACPP_LIBKERNEL_COMPILER_SUPPORTS_HOST 1
#define ACPP_LIBKERNEL_IS_DEVICE_PASS_HOST 1
#define __ACPP__ 1

#include "hipSYCL/sycl/libkernel/host/group_functions.hpp"

namespace hb = hipsycl::sycl::detail::host_builtins;
namespace sy = hipsycl::sycl;

struct alignas(16) Aligned16 {
  int64_t lo;
  int64_t hi;
  bool operator==(const Aligned16& o) const { return lo == o.lo && hi == o.hi; }
};

template <typename V, typename T, typename BinOp>
static void run_scan_case(size_t local_size, const std::vector<V>& inputs, T init,
                          BinOp op, bool exclusive, const char* name) {
  alignas(128) unsigned char local_mem[128 * 1024]{};
  std::vector<T> outputs(local_size);
  std::barrier sync_point(static_cast<std::ptrdiff_t>(local_size));
  std::function<void()> barrier_fn = [&]() { sync_point.arrive_and_wait(); };

  std::vector<std::thread> threads;
  threads.reserve(local_size);
  for (size_t lid = 0; lid < local_size; ++lid) {
    threads.emplace_back([&, lid]() {
      sy::group<1> g{sy::id<1>{0}, sy::range<1>{local_size}, sy::range<1>{1},
                     &barrier_fn, sy::id<1>{lid}, local_mem};
      if (exclusive) {
        outputs[lid] = hb::__acpp_exclusive_scan_over_group(g, inputs[lid], init, op);
      } else {
        outputs[lid] = hb::__acpp_inclusive_scan_over_group(g, inputs[lid], op, init);
      }
    });
  }
  for (auto& t : threads) {
    t.join();
  }

  T acc = init;
  for (size_t i = 0; i < local_size; ++i) {
    T expected;
    if (exclusive) {
      expected = acc;
      acc = op(acc, inputs[i]);
    } else {
      acc = op(acc, inputs[i]);
      expected = acc;
    }
    if (!(outputs[i] == expected)) {
      std::cerr << "FAIL " << name << " (local_size=" << local_size
                << ", i=" << i << ")\n";
      std::exit(1);
    }
  }
}

int main() {
  for (size_t n : {1u, 2u, 3u, 5u, 7u, 8u, 9u}) {
    std::vector<int32_t> vi(n);
    std::vector<uint8_t> vb(n);
    std::vector<float> vf(n);
    for (size_t i = 0; i < n; ++i) {
      vi[i] = static_cast<int32_t>(i + 1);
      vb[i] = static_cast<uint8_t>(i + 1);
      vf[i] = static_cast<float>(i + 1);
    }

    run_scan_case<int32_t, int64_t>(
        n, vi, int64_t{10},
        [](int64_t a, int32_t b) { return a + static_cast<int64_t>(b); }, true,
        "excl_i32_i64");
    run_scan_case<int32_t, int64_t>(
        n, vi, int64_t{10},
        [](int64_t a, int32_t b) { return a + static_cast<int64_t>(b); }, false,
        "incl_i32_i64");

    run_scan_case<int32_t, double>(
        n, vi, 0.5,
        [](double a, int32_t b) { return a + static_cast<double>(b); }, true,
        "excl_i32_double");
    run_scan_case<int32_t, double>(
        n, vi, 0.5,
        [](double a, int32_t b) { return a + static_cast<double>(b); }, false,
        "incl_i32_double");

    run_scan_case<uint8_t, uint32_t>(
        n, vb, uint32_t{3},
        [](uint32_t a, uint8_t b) { return a + static_cast<uint32_t>(b); }, true,
        "excl_u8_u32");
    run_scan_case<uint8_t, uint32_t>(
        n, vb, uint32_t{3},
        [](uint32_t a, uint8_t b) { return a + static_cast<uint32_t>(b); }, false,
        "incl_u8_u32");

    run_scan_case<uint8_t, uint64_t>(
        n, vb, uint64_t{7},
        [](uint64_t a, uint8_t b) { return a + static_cast<uint64_t>(b); }, true,
        "excl_u8_u64");
    run_scan_case<uint8_t, uint64_t>(
        n, vb, uint64_t{7},
        [](uint64_t a, uint8_t b) { return a + static_cast<uint64_t>(b); }, false,
        "incl_u8_u64");

    run_scan_case<float, double>(
        n, vf, 1.0,
        [](double a, float b) { return a + static_cast<double>(b); }, true,
        "excl_f32_f64");
    run_scan_case<float, double>(
        n, vf, 1.0,
        [](double a, float b) { return a + static_cast<double>(b); }, false,
        "incl_f32_f64");

    run_scan_case<int32_t, Aligned16>(
        n, vi, Aligned16{1, 2},
        [](Aligned16 a, int32_t b) {
          return Aligned16{a.lo + b, a.hi + b * 2};
        },
        true, "excl_i32_align16");
    run_scan_case<int32_t, Aligned16>(
        n, vi, Aligned16{1, 2},
        [](Aligned16 a, int32_t b) {
          return Aligned16{a.lo + b, a.hi + b * 2};
        },
        false, "incl_i32_align16");

    run_scan_case<int32_t, int32_t>(
        n, vi, int32_t{0}, std::plus<int32_t>{}, true, "excl_i32_i32");
    run_scan_case<int32_t, int32_t>(
        n, vi, int32_t{0}, std::plus<int32_t>{}, false, "incl_i32_i32");
  }
  std::cout << "ALL HOST SCAN ALIGNMENT CHECKS PASSED\n";
  return 0;
}
