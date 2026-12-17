# `crc32c-failclosed-c17` — Fail-Closed Binary Framing & Multi-TU RFC 7143 `CRC32C` (`ZND-17 v1.2`)

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![DOI](https://zenodo.org/badge/DOI/10.5281/zenodo.25341299.svg)](https://doi.org/10.5281/zenodo.25341299)
[![Standard: ISO C17](https://img.shields.io/badge/Standard-ISO%20C17-00599C.svg)]()
[![ORCID](https://img.shields.io/badge/ORCID-0009--0009--8291--4263-A6CE39.svg)](https://orcid.org/0009-0009-8291-4263)

Reproducible, zero-dependency ISO C17 + `Z3` SMT artifact accompanying **ZND-17 (`v1.2`)**:
> *Fail-Closed Compact Binary Framing and RFC 7143 CRC32C with Z3 Bounds Proofs and Multi-TU Hardware Dispatch*  
> Author: **R. Morbeck** (Merun Labs, Brasília, DF, Brazil · ORCID [`0009-0009-8291-4263`](https://orcid.org/0009-0009-8291-4263))

## Companion Preprints (CC BY 4.0)
- **English:** [`paper/ZND-17_FailClosed_Framing_CRC32C_Z3_EN.pdf`](paper/ZND-17_FailClosed_Framing_CRC32C_Z3_EN.pdf)
- **Português (PT-BR):** [`paper/ZND-17_Enquadramento_FailClosed_CRC32C_Z3_PT-BR.pdf`](paper/ZND-17_Enquadramento_FailClosed_CRC32C_Z3_PT-BR.pdf)

## Three Independent Verification Layers
1. **Formal `Z3 5.5.0` Bit-Vector Proofs (`verify_frame_z3.py`, `78.5 ms`):**
   - `PROOF_1_NAIVE_ADD_EXPLOIT`: **`SAT`** (`buf_len=14, payload_len=0xfffffff0` bypasses `12 + plen + 4 <= buf_len`)
   - `PROOF_2_SUBTRACTION_GUARD`: **`UNSAT`** (`0` overflow counterexamples across $2^{64}\times 2^{32}$ states)
   - `PROOF_3_COMPLETENESS`: **`UNSAT`** (`0` false rejects across all valid frames)
2. **Multi-TU `ISA Gate v1.2` Isolation:** `tu1_crc32c_sw` certified `0 FP/DIV/CHK/EVEX` and **`0` hardware `crc32`** on both MSVC (`6/6 PASS`) and GCC (`3/3 PASS`, `0.50 ms`); `2` hardware `crc32` instructions strictly isolated to `tu2_crc32c_hw`.
3. **RFC 7143 Appendix A.4 & Deterministic Mutation Corpus:** standard CRC-32/ISCSI check value `CRC32C("123456789") = 0xE3069283` plus all 4 official 32-byte RFC 7143 Appendix A.4 vectors (`4/4 PASS`) across all 3 kernels; `5,000/5,000` valid frames accepted and `5,000/5,000` mutated frames rejected across 5 bug classes.
4. **Dual-Host Framed Throughput (ABBA `r=15`, `(payload+16)/t`):** **`14.85–15.47 GB/s`** (`64 B`, `4.07x` over S8 / `88.8x` over bitwise), **`11.11–11.15 GB/s`** (`4 KiB`), and **`10.02–10.20 GB/s`** (`64 KiB`) on bare-metal Intel Arrow Lake (`5/5 PASS`, v1.2 `rIQR 0.16%–0.93%` in [`results/linux_arrow_lake_v12.txt`](results/linux_arrow_lake_v12.txt)); Windows Zen 2 reference run (`5/5 NOISY` under concurrent GPU load) reported separately as indicative telemetry.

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
