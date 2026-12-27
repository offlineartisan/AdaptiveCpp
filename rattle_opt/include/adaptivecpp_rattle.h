#ifndef ADAPTIVECPP_RATTLE_H
#define ADAPTIVECPP_RATTLE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Preconditions: shift <= 7, offset + (1ULL << shift) < UINT64_MAX. */
uint64_t acpp_rattle_align_up_div(uint64_t offset, uint32_t shift);
uint64_t acpp_rattle_align_up_mask(uint64_t offset, uint32_t shift);

/* Preconditions: shift <= 7, local_size * elem_size + (1ULL << shift) does not overflow u64. */
uint64_t acpp_rattle_scan_scratch_offset_div(uint64_t local_size, uint64_t elem_size, uint32_t shift);
uint64_t acpp_rattle_scan_scratch_offset_mask(uint64_t local_size, uint64_t elem_size, uint32_t shift);

/* Preconditions: inp_len == out_len, non-overlapping buffers. */
uint64_t acpp_rattle_exclusive_scan_u64_base(const uint64_t *inp, size_t inp_len,
                                             uint64_t *out, size_t out_len,
                                             uint64_t init);
uint64_t acpp_rattle_exclusive_scan_u64_opt(const uint64_t *inp, size_t inp_len,
                                            uint64_t *out, size_t out_len,
                                            uint64_t init);
uint64_t acpp_rattle_inclusive_scan_u64_base(const uint64_t *inp, size_t inp_len,
                                             uint64_t *out, size_t out_len,
                                             uint64_t init);
uint64_t acpp_rattle_inclusive_scan_u64_opt(const uint64_t *inp, size_t inp_len,
                                            uint64_t *out, size_t out_len,
                                            uint64_t init);

#ifdef __cplusplus
}
#endif

#endif
