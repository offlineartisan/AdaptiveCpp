# Flow Ledger — `AdaptiveCpp/AdaptiveCpp`

## Branch & License Summary
- **Upstream:** `AdaptiveCpp/AdaptiveCpp` (default branch `develop`, base commit `85e4aa8`)
- **Effective license:** `BSD-2-Clause` (repo root `LICENSE` + `include/hipSYCL/sycl/libkernel/host/group_functions.hpp:10`)
- **Proof publication:** Permissive -> `rattle-opt` may be pushed to fork.
- **AI policy (`CONTRIBUTING.md:32-37`):** AI assistance allowed when reviewed/owned by humans; **no AI tools in git commit history** (no `Co-Authored-By:` trailers).
- **Topic branch:** `fix/host-scan-scratch-alignment` (single-topic correctness/UB fix)
- **PR target:** `develop`
- **Open overlapping PRs:** Checked #2332–#2412; none touch `include/hipSYCL/sycl/libkernel/host/group_functions.hpp`.

## Defect Found & Red-on-Upstream Verification
- **Location:** `include/hipSYCL/sycl/libkernel/host/group_functions.hpp`:
  - `__acpp_exclusive_scan_over_group` (line 380)
  - `__acpp_inclusive_scan_over_group` (line 434)
- **Bug:** Both compute `T *scratch` at `static_cast<char *>(g.get_local_memory_ptr()) + g.get_local_range().size() * sizeof(V)` without rounding up to `alignof(T)`. Whenever `(local_size * sizeof(V)) % alignof(T) != 0`, accesses to `scratch` are misaligned (C++ UB).
- **Red-on-upstream reproducer (`rattle_opt/harness/repro_scan_align.cpp`):**
  - `g++ -O2 -std=c++20 -pthread -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude ...`
    `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ./repro_gcc` -> **exit 1**:
    `include/hipSYCL/sycl/libkernel/host/group_functions.hpp:368:21: runtime error: store to misaligned address ... for type 'long int', which requires 8 byte alignment`
  - `clang++ -O2 -std=c++20 -pthread -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude ...`
    `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ./repro_clang` -> **exit 1**:
    `include/hipSYCL/sycl/libkernel/host/group_functions.hpp:368:9: runtime error: store to misaligned address ... for type 'long', which requires 8 byte alignment`
  - Without `halt_on_error=1`, UBSan also flagged lines 389 (`exclusive_scan` load), 420 & 423 (`inclusive_scan` store), and 443 (`inclusive_scan` load) across `i32->i64`, `i32->double`, `u8->u32`, `u8->u64`, `f32->f64`, and `i32->alignas(16)`.

## Other Defects Spotted (Out of Scope for This PR)
- `__acpp_leader_reduce` (lines 309-317): returns `binary_op(T{}, init)` instead of `init` when `first >= last`.
- `__acpp_all_of_group` / `__acpp_none_of_group` / `__acpp_any_of_group` (lines 153-277): unsynchronized concurrent writes to `scratch[0]`.
- `__acpp_shift_group_left` / `__acpp_shift_group_right` / `__acpp_permute_group_by_xor` / `__acpp_select_from_group` (lines 475, 502, 530, 561): check `target_lid > g.get_local_range().size()` instead of `>=`.

## Rattle Proofs (`rattle_opt/`)
- **Reused from `@rattle_dsp_proofs//dsp_core`:**
  - `Rattle.dsp_core.specs.Lanes.U64_MOD`
  - `Rattle.dsp_core.specs.Lemmas.Fixed24.bit_and_clear_low_bits`
- **Duplicates check (`dup_scan.py --min 2 --extra rattle_opt`):** 0 duplicates.
- **Crates (all `#![targets("x86_64-linux")]`, `#![total]`, `proved = True`, 0 axioms, 0 `unsafe` blocks):**
  - `//base:adaptivecpp_base`: `align_up_div`, `scan_scratch_offset_div`, `exclusive_scan_u64_base`, `inclusive_scan_u64_base` — PASSED in 0.0s.
  - `//opt:adaptivecpp_opt`: `align_up_mask` (proved ≡ `align_up_div_spec`, `no_overlap`, `aligned`, `minimal_pad`), `align_up_mask_idempotent`, `scan_scratch_offset_mask`, `exclusive_scan_u64_opt`, `inclusive_scan_u64_opt` — PASSED in 0.1s.
  - `//:adaptivecpp_bridge` + `//:libadaptivecpp_rattle.so`: built cleanly in 3.6s.
- **Disassembly check:** 2 `ud2` instructions total, only in `_overflow` and `_panic` runtime stubs (0 in exported kernels).
- **Rattle planted-bug check:** Replaced `(offset + align - 1u64) & mask` with `(offset + align) & mask` in `opt/src/lib.rt` -> `bazel test //opt:adaptivecpp_opt_test` FAILED (exact proof mismatch + concrete counterexample `offset=0, shift=0, result=1 >= 1`). Restored -> PASSED in 0.0s.
- **Direct C++ FFI parity (`rattle_opt/harness/test_rattle_ffi.cpp`):** PASSED (0 diff across `shift=0..7`, `offset=0..257`, `n=0..33`, `elem_size={1,2,4,8,12,16}`, and live `exclusive_scan_over_group`/`inclusive_scan_over_group` for `uint64_t` with `n={1,2,3,5,7,8,9,15,16}` and wrapping inputs).

## Native Backport Verification (to be updated after topic branch runs)
- Pending clean topic branch `fix/host-scan-scratch-alignment`.
