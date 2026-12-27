# Target Sheet — `AdaptiveCpp/AdaptiveCpp`

## Integration & Policy Rules
- **Upstream repo:** `AdaptiveCpp/AdaptiveCpp`
- **PR base branch:** `develop` (per `CONTRIBUTING.md:19`: "Please files PRs against the `develop` branch.")
- **Effective license (root + target file):** `BSD-2-Clause` (`LICENSE`, `include/hipSYCL/sycl/libkernel/host/group_functions.hpp:10`)
- **Rattle proof publication:** Permissive license -> `rattle-opt` may be pushed to fork after sanitizing.
- **AI policy (`CONTRIBUTING.md:32-37`):**
  > "Using AI assistants for contributions is fine if you take responsibility for the code in question, i.e. you understand it fully, have reviewed it, and are willing to work with maintainers to address any feedback in your pull request.
  > Please do **not** include AI tools in your commit history. Every commit should be wholly owned by humans."
- **Commit rule:** NO `Co-Authored-By:` or AI tool trailers in git commits! DCO is not required.
- **PR body disclosure:** Mandatory `**AI disclosure:**` block included in PR body (not commit messages).
- **Formatter:** No `.clang-format` present in repo root; match surrounding style in `include/hipSYCL/sycl/libkernel/host/group_functions.hpp` (2-space indent).
- **Issue-first rule:** None required for bug fixes ("When in doubt about how to implement something or how to integrate with the overall project strategy, please just open an issue for discussion.").

## Open Overlapping PRs
Checked `gh pr list --repo AdaptiveCpp/AdaptiveCpp --state open --limit 30`:
- None of #2332–#2412 touch `include/hipSYCL/sycl/libkernel/host/group_functions.hpp`.

## Target & Defect Analysis
- **Target file:** `include/hipSYCL/sycl/libkernel/host/group_functions.hpp`
- **Target functions (single-topic PR):**
  - `__acpp_exclusive_scan_over_group` (lines 376-393)
  - `__acpp_inclusive_scan_over_group` (lines 430-447)
- **Shipped callers:**
  - `sycl::exclusive_scan_over_group(g, x, init, binary_op)` -> `HIPSYCL_RETURN_DISPATCH_GROUP_ALGORITHM(__acpp_exclusive_scan_over_group, ...)` (`include/hipSYCL/sycl/libkernel/group_functions.hpp:173,181`)
  - `sycl::inclusive_scan_over_group(g, x, binary_op, init)` -> `HIPSYCL_RETURN_DISPATCH_GROUP_ALGORITHM(__acpp_inclusive_scan_over_group, ...)` (`include/hipSYCL/sycl/libkernel/group_functions.hpp:189,197`)
- **Defect:**
  Both functions place the `T *scratch` output buffer immediately after `V input[local_size]` at byte offset `g.get_local_range().size() * sizeof(V)` without rounding up to `alignof(T)`. Whenever `(local_size * sizeof(V)) % alignof(T) != 0` (e.g., `V = int32_t`, `T = int64_t` or `double`, odd `local_size`; `V = uint8_t`, `T = uint32_t`/`uint64_t`; `V = int32_t`, `alignas(16)` `T`), reads and writes to `scratch` are misaligned (C++ UB, caught red under GCC and Clang UBSan).
- **Local memory base alignment:** `include/hipSYCL/glue/omp/omp_kernel_launcher.hpp:177` allocates `std::aligned_storage_t<128*1024, sizeof(double) * 16> group_shared_memory_ptr{}` (128-byte aligned).
- **Contract regime:** Regime A (exact integer byte-offset arithmetic and wrapping `u64` prefix scan).
- **Other defects spotted (kept out of this single-topic PR, noted for follow-up):**
  - `__acpp_leader_reduce` (lines 309-317) returns `binary_op(T{}, init)` instead of `init` when `first >= last`.
  - `__acpp_all_of_group` / `__acpp_none_of_group` / `__acpp_any_of_group` (lines 153-277) perform unsynchronized concurrent writes to `scratch[0]`.
  - `__acpp_shift_group_left` / `__acpp_shift_group_right` / `__acpp_permute_group_by_xor` / `__acpp_select_from_group` (lines 475, 502, 530, 561) check `target_lid > g.get_local_range().size()` instead of `>=`.

## Build & Verification Environment
- CPU: AMD Ryzen 9 7900X3D (x86-64 Linux)
- Compilers: GCC 16.2.1, Clang 23.1.5, CMake 4.5.1, Ninja, Bazel 9.4.0 (wrapper selects 8.4.2)
- CMake flags: `-DCMAKE_BUILD_TYPE=Release -DACPP_EXPERIMENTAL_LLVM=ON -DWITH_CUDA_BACKEND=OFF -DWITH_ROCM_BACKEND=OFF -DWITH_OPENCL_BACKEND=OFF -DWITH_LEVEL_ZERO_BACKEND=OFF -DWITH_SSCP_COMPILER=OFF`
- `acpp-rt` builds 42/42 cleanly in 14s (`-j3`).
- Standalone UBSan tests run under both GCC 16.2.1 and Clang 23.1.5 with `-O2 -std=c++20 -pthread -fsanitize=address,undefined -fno-omit-frame-pointer`.
- Cross-arch / GPU backends: not tested (CPU host backend only).
