#include <algorithm>
#include <barrier>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <thread>
#include <vector>

#define ACPP_LIBKERNEL_COMPILER_SUPPORTS_HOST 1
#define ACPP_LIBKERNEL_IS_DEVICE_PASS_HOST 1
#define __ACPP__ 1

#include "adaptivecpp_rattle.h"
#include "hipSYCL/sycl/libkernel/host/group_functions.hpp"

namespace hb = hipsycl::sycl::detail::host_builtins;
namespace sy = hipsycl::sycl;

static uint64_t cpp_align_up_mask(uint64_t offset, uint32_t shift) {
  const uint64_t align = uint64_t{1} << shift;
  return (offset + align - 1) & ~(align - 1);
}

static void check_ffi_parity() {
  for (uint32_t shift = 0; shift <= 7; ++shift) {
    for (uint64_t offset = 0; offset <= 257; ++offset) {
      const uint64_t d = acpp_rattle_align_up_div(offset, shift);
      const uint64_t m = acpp_rattle_align_up_mask(offset, shift);
      const uint64_t c = cpp_align_up_mask(offset, shift);
      assert(d == m && m == c);
      assert(m >= offset);
      assert(m % (uint64_t{1} << shift) == 0);
      assert(m < offset + (uint64_t{1} << shift));
    }
  }

  for (uint64_t n = 0; n <= 33; ++n) {
    for (uint64_t sz : {1ULL, 2ULL, 4ULL, 8ULL, 12ULL, 16ULL}) {
      for (uint32_t shift = 0; shift <= 7; ++shift) {
        const uint64_t d = acpp_rattle_scan_scratch_offset_div(n, sz, shift);
        const uint64_t m = acpp_rattle_scan_scratch_offset_mask(n, sz, shift);
        const uint64_t c = cpp_align_up_mask(n * sz, shift);
        assert(d == m && m == c);
      }
    }
  }

  // Direct parity between Rattle leader scan and AdaptiveCpp host group scan
  for (size_t n : {1u, 2u, 3u, 5u, 7u, 8u, 9u, 15u, 16u}) {
    std::vector<uint64_t> inp(n);
    std::vector<uint64_t> r_ex_b(n), r_ex_o(n), r_in_b(n), r_in_o(n);
    std::vector<uint64_t> cpp_ex(n), cpp_in(n);
    for (size_t i = 0; i < n; ++i) {
      inp[i] = (i == 0) ? UINT64_MAX - 5ULL : static_cast<uint64_t>(i * 3 + 7);
    }
    const uint64_t init = 11ULL;
    const uint64_t tb_ex = acpp_rattle_exclusive_scan_u64_base(
        inp.data(), n, r_ex_b.data(), n, init);
    const uint64_t to_ex = acpp_rattle_exclusive_scan_u64_opt(
        inp.data(), n, r_ex_o.data(), n, init);
    const uint64_t tb_in = acpp_rattle_inclusive_scan_u64_base(
        inp.data(), n, r_in_b.data(), n, init);
    const uint64_t to_in = acpp_rattle_inclusive_scan_u64_opt(
        inp.data(), n, r_in_o.data(), n, init);
    assert(tb_ex == to_ex && tb_in == to_in && tb_ex == tb_in);

    alignas(128) unsigned char local_mem[128 * 1024]{};
    std::barrier sync_point(static_cast<std::ptrdiff_t>(n));
    std::function<void()> barrier_fn = [&]() { sync_point.arrive_and_wait(); };
    std::vector<std::thread> threads;
    for (size_t lid = 0; lid < n; ++lid) {
      threads.emplace_back([&, lid]() {
        sy::group<1> g{sy::id<1>{0}, sy::range<1>{n}, sy::range<1>{1},
                       &barrier_fn, sy::id<1>{lid}, local_mem};
        cpp_ex[lid] = hb::__acpp_exclusive_scan_over_group(
            g, inp[lid], init, std::plus<uint64_t>{});
        cpp_in[lid] = hb::__acpp_inclusive_scan_over_group(
            g, inp[lid], std::plus<uint64_t>{}, init);
      });
    }
    for (auto& t : threads) {
      t.join();
    }

    for (size_t i = 0; i < n; ++i) {
      assert(r_ex_b[i] == r_ex_o[i]);
      assert(r_in_b[i] == r_in_o[i]);
      assert(cpp_ex[i] == r_ex_o[i]);
      assert(cpp_in[i] == r_in_o[i]);
    }
  }
}

int main() {
  check_ffi_parity();
  std::cout << "FFI PARITY PASSED (0 diff across all align_up and scan cases)\n";
  return 0;
}
