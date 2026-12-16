#!/usr/bin/env python3
"""
verify_frame_z3.py — Formal Z3 SMT Proof for Fail-Closed Binary Framing (ZND-17)
Proves over all 2^64 unsigned 64-bit buffer sizes and 2^32 payload lengths:
  1. Naive addition check `hdr + plen + crc <= buf_len` has concrete wrap-around SAT exploits.
  2. Subtraction-form fail-closed guard is UNSAT for any overflow, underflow, or out-of-bounds read.
Author: R. Morbeck (Merun Labs, Brasilia, DF, Brazil) · ORCID: 0009-0009-8291-4263 · License: MIT
"""
import time
import z3

t0 = time.perf_counter()
HDR = 12
CRC = 4

# --- Proof 1: Concrete SAT counterexample against naive 32-bit unsigned addition guard ---
s_bug = z3.Solver()
buf_len32 = z3.BitVec("buf_len32", 32)
plen32    = z3.BitVec("plen32", 32)
# Naive check: buf_len >= 12 AND (12 + plen + 4) <= buf_len in 32-bit unsigned arithmetic
naive_ok = z3.And(z3.UGE(buf_len32, HDR), z3.ULE(z3.BitVecVal(HDR, 32) + plen32 + z3.BitVecVal(CRC, 32), buf_len32))
# Real mathematical safety requires exact (non-wrapping) 64-bit sum <= buf_len
real_safe32 = z3.ULE(z3.ZeroExt(32, plen32) + HDR + CRC, z3.ZeroExt(32, buf_len32))
s_bug.add(naive_ok, z3.Not(real_safe32))
res_bug = s_bug.check()
assert res_bug == z3.sat, "Expected SAT counterexample for naive addition!"
m = s_bug.model()
print(f"PROOF_1_NAIVE_ADD_EXPLOIT : {res_bug} (buf_len={m[buf_len32].as_long()}, payload_len=0x{m[plen32].as_long():08x} wraps to <= buf_len!)")

# --- Proof 2: UNSAT proof for subtraction-form fail-closed guard (64-bit size_t + 32-bit payload_len) ---
s_safe = z3.Solver()
buf_len = z3.BitVec("buf_len", 64)
plen    = z3.BitVec("plen", 32)
plen64  = z3.ZeroExt(32, plen)

guard_ok = z3.And(
    z3.UGE(buf_len, HDR),
    z3.UGE(buf_len - HDR, CRC),
    z3.ULE(plen64, (buf_len - HDR) - CRC),
)
# Exact mathematical specification in 128-bit infinite-like space (no wrap possible):
# 1) crc_off = HDR + plen64 does not wrap 64-bit
# 2) crc_off + CRC <= buf_len (every byte of header, payload, and 4-byte CRC lies strictly inside [0, buf_len))
exact_spec = z3.And(
    z3.ULE(z3.ZeroExt(64, plen64) + HDR + CRC, z3.ZeroExt(64, buf_len)),
    z3.UGE(z3.BitVecVal(HDR, 64) + plen64, HDR),
)
s_safe.add(guard_ok, z3.Not(exact_spec))
res_safe = s_safe.check()
assert res_safe == z3.unsat, "Fail-closed guard failed formal verification!"
print(f"PROOF_2_SUBTRACTION_GUARD : {res_safe} (0 counterexamples across all 2^64 x 2^32 states)")

# --- Proof 3: Completeness — UNSAT that a mathematically valid frame is ever falsely rejected ---
s_comp = z3.Solver()
s_comp.add(exact_spec, z3.Not(guard_ok))
res_comp = s_comp.check()
assert res_comp == z3.unsat, "Guard rejected a valid frame!"
print(f"PROOF_3_COMPLETENESS      : {res_comp} (0 false rejects across all valid frames)")

elapsed_ms = (time.perf_counter() - t0) * 1000.0
print(f"Z3_SUMMARY version={z3.get_version_string()} sat_exploits=1 unsat_proofs=2 elapsed_ms={elapsed_ms:.1f} ALL_VERIFIED")
