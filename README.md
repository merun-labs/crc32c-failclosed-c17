# `crc32c-failclosed-c17` — Fail-Closed Binary Framing & Multi-TU RFC 3720 `CRC32C` (`ZND-17 v1.1`)

Reproducible, zero-dependency ISO C17 + `Z3` SMT artifact accompanying **ZND-17 (`v1.1`, ACM/IEEE/USENIX empirical standard)**:
> *Fail-Closed Compact Binary Framing and RFC 3720 CRC32C with Z3 Bounds Proofs and Multi-TU Hardware Dispatch*  
> Author: **R. Morbeck** (Merun Labs, Brasília, DF, Brazil · ORCID [`0009-0009-8291-4263`](https://orcid.org/0009-0009-8291-4263))

## Companion Preprints (CC BY 4.0)
- **English:** [`paper/ZND-17_FailClosed_Framing_CRC32C_Z3_EN.pdf`](paper/ZND-17_FailClosed_Framing_CRC32C_Z3_EN.pdf)
- **Português (PT-BR):** [`paper/ZND-17_Enquadramento_FailClosed_CRC32C_Z3_PT-BR.pdf`](paper/ZND-17_Enquadramento_FailClosed_CRC32C_Z3_PT-BR.pdf)

## Three Independent Verification Layers
1. **Formal `Z3 5.5.0` Bit-Vector Proofs (`verify_frame_z3.py`, `78.5 ms`):**
   - `PROOF_1_NAIVE_ADD_EXPLOIT`: **`SAT`** (`buf_len=14, payload_len=0xfffffff0` bypasses `12 + plen + 4 <= buf_len`)
   - `PROOF_2_SUBTRACTION_GUARD`: **`UNSAT`** (`0` overflow counterexamples across $2^{64}\times 2^{32}$ states)
   - `PROOF_3_COMPLETENESS`: **`UNSAT`** (`0` false rejects across all valid frames)
2. **Multi-TU `ISA Gate v1.1` Isolation:** `tu1_crc32c_sw` certified `0 FP/DIV/CHK/EVEX` and **`0` hardware `crc32`** on both MSVC (`6/6 PASS`) and GCC (`3/3 PASS`); `2` hardware `crc32` instructions strictly isolated to `tu2_crc32c_hw`.
3. **RFC 3720 & Adversarial Corpus:** `CRC32C("123456789") = 0xE3069283` across all 3 kernels; `5,000/5,000` valid frames accepted and `5,000/5,000` corrupted frames rejected across 5 attack classes.
4. **Dual-Silicon Throughput (ABBA `r=15`):** **`14.85 GB/s`** (`64 B`), **`11.15 GB/s`** (`4 KiB`), and **`10.02 GB/s`** (`64 KiB`) on bare-metal Intel Arrow Lake (`5/5 PASS`, `rIQR 0.37%–1.48%`); **`10.58 GB/s`** (`64 KiB`) on AMD Zen 2.

## Build & Reproduce
```bash
make all && make run && make disasm
make prove   # requires z3-solver
```
```bat
build_msvc.bat
python verify_frame_z3.py
```

## License & Methodology Note
- Source code: **MIT License** ([`LICENSE`](LICENSE)). Preprints in `paper/`: **CC BY 4.0**.
- *Methodology Note:* Drafting, scripting, and technical verification of this repository were AI-accelerated under human architectural direction and validated directly on bare-metal Windows and Linux hardware.
